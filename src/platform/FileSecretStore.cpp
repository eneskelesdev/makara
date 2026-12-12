// SPDX-License-Identifier: GPL-3.0-or-later
#include "FileSecretStore.h"

#include "SecretLog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QMap>
#include <QMetaObject>
#include <QSaveFile>

#include <functional>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr QFileDevice::Permissions kOwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
// QFileDevice::ReadUser / WriteUser mirror the owner bits for the file's owner (the current user).
constexpr QFileDevice::Permissions kAllowed =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser | QFileDevice::WriteUser;

QString octal(QFileDevice::Permissions permissions)
{
    int mode = 0;
    const std::pair<QFileDevice::Permission, int> bits[] = {
        {QFileDevice::ReadOwner, 0400}, {QFileDevice::WriteOwner, 0200}, {QFileDevice::ExeOwner, 0100},
        {QFileDevice::ReadGroup, 040},  {QFileDevice::WriteGroup, 020},  {QFileDevice::ExeGroup, 010},
        {QFileDevice::ReadOther, 04},   {QFileDevice::WriteOther, 02},   {QFileDevice::ExeOther, 01},
    };
    for (const auto &[flag, value] : bits) {
        if (permissions.testFlag(flag)) {
            mode |= value;
        }
    }
    return u"0%1"_s.arg(mode, 3, 8, QLatin1Char('0'));
}

Error ioError(QString detail)
{
    return Error{.code = ErrorCode::IoError, .detail = std::move(detail)};
}

// The file's contents: "group/name" -> value. Written as INI: "[group]" headers, "name=value" lines.
using Entries = QMap<QString, QString>;

constexpr int kLockTimeoutMs = 5000;

// "group/name": both parts non-empty, no characters that would break a line or a header.
bool isValidKey(const QString &key)
{
    const qsizetype slash = key.indexOf(u'/');
    if (slash <= 0 || slash == key.size() - 1) {
        return false;
    }
    for (const QChar c : key) {
        if (c == u'=' || c == u'[' || c == u']' || c == u'\n' || c == u'\r' || c.isSpace()) {
            return false;
        }
    }
    return true;
}

QString escapeValue(const QString &value)
{
    QString escaped;
    escaped.reserve(value.size());
    for (const QChar c : value) {
        if (c == u'\\') {
            escaped += u"\\\\"_s;
        } else if (c == u'\n') {
            escaped += u"\\n"_s;
        } else if (c == u'\r') {
            escaped += u"\\r"_s;
        } else {
            escaped += c;
        }
    }
    return escaped;
}

QString unescapeValue(QStringView value)
{
    QString plain;
    plain.reserve(value.size());
    for (qsizetype i = 0; i < value.size(); ++i) {
        const QChar c = value[i];
        if (c != u'\\' || i + 1 == value.size()) {
            plain += c;
            continue;
        }
        const QChar next = value[++i];
        plain += next == u'n' ? QChar(u'\n') : next == u'r' ? QChar(u'\r') : next;
    }
    return plain;
}

// Lines that are not "[group]" or "name=value" (comments, garbage) are ignored.
Entries parse(const QByteArray &contents)
{
    Entries entries;
    QString group;
    for (const QByteArray &rawLine : contents.split('\n')) {
        QString line = QString::fromUtf8(rawLine);
        if (line.endsWith(u'\r')) {
            line.chop(1);
        }
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(u';') || trimmed.startsWith(u'#')) {
            continue;
        }
        if (trimmed.startsWith(u'[') && trimmed.endsWith(u']')) {
            group = trimmed.sliced(1, trimmed.size() - 2).trimmed();
            continue;
        }
        const qsizetype equals = line.indexOf(u'=');
        if (equals <= 0 || group.isEmpty()) {
            continue;
        }
        const QString key = group + u'/' + line.first(equals).trimmed();
        if (isValidKey(key)) {
            entries.insert(key, unescapeValue(QStringView(line).sliced(equals + 1)));
        }
    }
    return entries;
}

QByteArray serialize(const Entries &entries)
{
    QString text;
    QString group;
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        const qsizetype slash = it.key().indexOf(u'/');
        const QString entryGroup = it.key().first(slash);
        if (entryGroup != group) {
            if (!text.isEmpty()) {
                text += u'\n';
            }
            text += u'[' + entryGroup + u"]\n"_s;
            group = entryGroup;
        }
        text += it.key().sliced(slash + 1) + u'=' + escapeValue(it.value()) + u'\n';
    }
    return text.toUtf8();
}

std::expected<Entries, Error> readEntries(const QString &path)
{
    QFile file(path);
    if (!file.exists()) {
        return Entries();
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected(ioError(u"cannot read %1: %2"_s.arg(path, file.errorString())));
    }
    return parse(file.readAll());
}

// Applies `change` to the file's entries and rewrites the file if it returns true.
SecretStore::WriteResult updateFile(const QString &path, const std::function<bool(Entries &)> &change)
{
    // Other processes (a second instance) may rewrite the file too: read-modify-write under a lock file next to it.
    QLockFile lock(path + u".lock"_s);
    if (!lock.tryLock(kLockTimeoutMs)) {
        return std::unexpected(ioError(u"cannot lock %1"_s.arg(path)));
    }
    auto entries = readEntries(path);
    if (!entries) {
        return std::unexpected(std::move(entries.error()));
    }
    if (!change(*entries)) {
        return {};
    }
    // QSaveFile writes a temporary file and renames it over the old one only when everything was written, so a failed
    // write leaves the previous contents (and nothing is cached in the process). It keeps the existing file's mode
    // (0600) and writes through a symlink to its target.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return std::unexpected(ioError(u"cannot write %1: %2"_s.arg(path, file.errorString())));
    }
    file.write(serialize(*entries));
    if (!file.commit()) {
        return std::unexpected(ioError(u"cannot write %1: %2"_s.arg(path, file.errorString())));
    }
    return {};
}

} // namespace

FileSecretStore::FileSecretStore(QString filePath, QObject *parent)
    : SecretStore(parent)
    , m_filePath(std::move(filePath))
{}

void FileSecretStore::read(const QString &key, ReadCallback done)
{
    QMetaObject::invokeMethod(this, [this, key, done = std::move(done)] { done(readNow(key)); }, Qt::QueuedConnection);
}

void FileSecretStore::write(const QString &key, const QString &value, WriteCallback done)
{
    QMetaObject::invokeMethod(
        this, [this, key, value, done = std::move(done)] { done(writeNow(key, value)); }, Qt::QueuedConnection);
}

void FileSecretStore::remove(const QString &key, WriteCallback done)
{
    QMetaObject::invokeMethod(
        this, [this, key, done = std::move(done)] { done(removeNow(key)); }, Qt::QueuedConnection);
}

SecretStore::ReadResult FileSecretStore::readNow(const QString &key) const
{
    if (!QFileInfo::exists(m_filePath)) {
        return std::optional<QString>();
    }
    ensureOwnerOnly();
    auto entries = readEntries(m_filePath);
    if (!entries) {
        return std::unexpected(std::move(entries.error()));
    }
    const QString value = entries->value(key);
    if (value.isEmpty()) {
        return std::optional<QString>();
    }
    return std::optional<QString>(value);
}

SecretStore::WriteResult FileSecretStore::writeNow(const QString &key, const QString &value) const
{
    if (!isValidKey(key)) {
        return std::unexpected(ioError(u"invalid secret name %1"_s.arg(key)));
    }
    if (auto created = createIfMissing(); !created) {
        qCWarning(lcSecrets).noquote() << created.error().detail;
        return created;
    }
    if (!ensureOwnerOnly()) {
        // Never put a secret into a file others can read.
        Error error = ioError(u"%1 cannot be restricted to its owner; %2 not stored"_s.arg(m_filePath, key));
        qCWarning(lcSecrets).noquote() << error.detail;
        return std::unexpected(std::move(error));
    }
    auto changed = updateFile(m_filePath, [&key, &value](Entries &entries) {
        entries.insert(key, value);
        return true;
    });
    if (!changed) {
        Error error = ioError(u"%1 (%2 not stored)"_s.arg(changed.error().detail, key));
        qCWarning(lcSecrets).noquote() << error.detail;
        return std::unexpected(std::move(error));
    }
    ensureOwnerOnly();
    qCInfo(lcSecrets).noquote() << "stored" << key << "in" << m_filePath;
    return {};
}

SecretStore::WriteResult FileSecretStore::removeNow(const QString &key) const
{
    if (!QFileInfo::exists(m_filePath)) {
        return {};
    }
    ensureOwnerOnly();
    auto changed = updateFile(m_filePath, [&key](Entries &entries) { return entries.remove(key) > 0; });
    if (!changed) {
        Error error = ioError(u"%1 (%2 not removed)"_s.arg(changed.error().detail, key));
        qCWarning(lcSecrets).noquote() << error.detail;
        return std::unexpected(std::move(error));
    }
    return {};
}

bool FileSecretStore::ensureOwnerOnly() const
{
    const QFileDevice::Permissions current = QFile::permissions(m_filePath);
    if ((current & ~kAllowed) == QFileDevice::Permissions()) {
        return true;
    }
    if (!QFile::setPermissions(m_filePath, kOwnerOnly)) {
        qCWarning(lcSecrets).noquote() << u"%1 has mode %2 and cannot be narrowed to 0600"_s.arg(m_filePath,
                                                                                                 octal(current));
        return false;
    }
    qCWarning(lcSecrets).noquote() << u"%1 had mode %2; narrowed to 0600"_s.arg(m_filePath, octal(current));
    return true;
}

SecretStore::WriteResult FileSecretStore::createIfMissing() const
{
    if (QFileInfo::exists(m_filePath)) {
        return {};
    }
    const QString dir = QFileInfo(m_filePath).absolutePath();
    if (!QDir().mkpath(dir, kOwnerOnly | QFileDevice::ExeOwner)) {
        return std::unexpected(ioError(u"cannot create %1"_s.arg(dir)));
    }
    QFile file(m_filePath);
    // Created with 0600 from the start: the file is never readable by others, not even for a moment.
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly, kOwnerOnly)) {
        if (QFileInfo::exists(m_filePath)) {
            // Another process created it in the meantime (EEXIST): it is there, which is all we need.
            return {};
        }
        return std::unexpected(ioError(u"cannot create %1: %2"_s.arg(m_filePath, file.errorString())));
    }
    return {};
}
