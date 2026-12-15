// SPDX-License-Identifier: GPL-3.0-or-later
#include "ExternalSubtitleService.h"

#include "PlayerLog.h"
#include "SubtitleEncoding.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <utility>

namespace {

constexpr qint64 kMaxBytes = 20LL * 1024 * 1024; // far above any text subtitle

const QString kStoredPrefix = QStringLiteral("subtitles/");

// "Film.tr.srt" -> "Film-1.tr.srt": the language stays readable before the suffix.
QString numbered(const QString &fileName, int number)
{
    if (number == 0) {
        return fileName;
    }
    const QFileInfo info(fileName);
    const QString language = SubtitleEncoding::languageFromFileName(fileName);
    QString base = info.completeBaseName();
    QString tail = QLatin1Char('.') + info.suffix();
    if (!language.isEmpty()) {
        tail = base.right(language.size() + 1) + tail;
        base.chop(language.size() + 1);
    }
    return QStringLiteral("%1-%2%3").arg(base, QString::number(number), tail);
}

QByteArray contentOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

ExternalSubtitleService::ExternalSubtitleService(Database &database, const Clock &clock, QString subtitlesDir)
    : m_repository(database, clock)
    , m_dir(std::move(subtitlesDir))
{}

std::expected<QString, Error> ExternalSubtitleService::import(qint64 fileId, const QString &sourcePath)
{
    const QFileInfo source(sourcePath);
    if (!SubtitleEncoding::hasSubtitleSuffix(source.fileName()) || source.size() > kMaxBytes) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, QStringLiteral("not a subtitle file")});
    }
    QFile in(sourcePath);
    if (!in.open(QIODevice::ReadOnly)) {
        return std::unexpected(Error{ErrorCode::IoError, in.errorString()});
    }
    const QByteArray text = SubtitleEncoding::toUtf8(in.readAll());
    if (!SubtitleEncoding::looksLikeSubtitle(text)) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, QStringLiteral("no subtitle text")});
    }
    for (const QString &existing : pathsFor(fileId)) {
        if (contentOf(existing) == text) {
            return existing;
        }
    }

    const QString id = QString::number(fileId);
    const QDir dir(QDir(m_dir).filePath(id));
    if (!dir.mkpath(QStringLiteral("."))) {
        return std::unexpected(Error{ErrorCode::IoError, QStringLiteral("cannot create ") + dir.path()});
    }
    QString name = source.fileName();
    for (int number = 1; dir.exists(name); ++number) {
        name = numbered(source.fileName(), number);
    }
    const QString copy = dir.absoluteFilePath(name);
    QSaveFile out(copy);
    if (!out.open(QIODevice::WriteOnly) || out.write(text) != text.size() || !out.commit()) {
        return std::unexpected(Error{ErrorCode::IoError, out.errorString()});
    }
    const auto row = m_repository.add({.fileId = fileId,
                                       .storedPath = kStoredPrefix + id + QLatin1Char('/') + name,
                                       .displayName = source.fileName(),
                                       .language = SubtitleEncoding::languageFromFileName(source.fileName()),
                                       .source = SubtitleSource::File,
                                       .providerFileId = {}});
    if (!row) {
        QFile::remove(copy);
        return std::unexpected(row.error());
    }
    qCInfo(lcPlayer) << "subtitle added to file" << fileId << ":" << name;
    return copy;
}

QStringList ExternalSubtitleService::pathsFor(qint64 fileId) const
{
    QStringList paths;
    const auto rows = m_repository.listForFile(fileId);
    if (!rows) {
        qCWarning(lcPlayer) << "cannot list the subtitles of file" << fileId << ":" << rows.error().detail;
        return paths;
    }
    for (const ExternalSubtitle &row : *rows) {
        const QString path = absolutePath(row);
        if (QFileInfo::exists(path)) {
            paths.append(path);
        }
    }
    return paths;
}

std::optional<qint64> ExternalSubtitleService::idOf(qint64 fileId, const QString &copyPath) const
{
    if (const auto rows = m_repository.listForFile(fileId)) {
        for (const ExternalSubtitle &row : *rows) {
            if (absolutePath(row) == copyPath) {
                return row.id;
            }
        }
    }
    return std::nullopt;
}

QString ExternalSubtitleService::pathOf(qint64 fileId, qint64 id) const
{
    const auto row = m_repository.find(id);
    if (!row || !*row || (*row)->fileId != fileId) {
        return {};
    }
    const QString path = absolutePath(**row);
    return QFileInfo::exists(path) ? path : QString();
}

void ExternalSubtitleService::discard(qint64 fileId, const QString &copyPath)
{
    const auto rows = m_repository.listForFile(fileId);
    if (!rows) {
        return;
    }
    for (const ExternalSubtitle &row : *rows) {
        if (absolutePath(row) == copyPath && m_repository.remove(row.id)) {
            QFile::remove(copyPath);
        }
    }
}

QString ExternalSubtitleService::absolutePath(const ExternalSubtitle &subtitle) const
{
    return QDir::cleanPath(QDir(m_dir).absoluteFilePath(subtitle.storedPath.mid(kStoredPrefix.size())));
}
