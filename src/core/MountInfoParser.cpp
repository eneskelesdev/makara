// SPDX-License-Identifier: GPL-3.0-or-later
#include "MountInfoParser.h"

#include <QByteArray>
#include <QSet>
#include <QStringList>

namespace {

// Fields before the optional fields: id, parent, major:minor, root, mount point, mount options.
constexpr qsizetype kFixedFields = 6;
// After the "-" separator: fs type, source, super options.
constexpr qsizetype kTailFields = 3;

const QSet<QString> &systemFsTypes()
{
    static const QSet<QString> types{
        QStringLiteral("proc"),     QStringLiteral("sysfs"),       QStringLiteral("tmpfs"),
        QStringLiteral("devtmpfs"), QStringLiteral("devpts"),      QStringLiteral("overlay"),
        QStringLiteral("squashfs"), QStringLiteral("cgroup"),      QStringLiteral("cgroup2"),
        QStringLiteral("autofs"),   QStringLiteral("securityfs"),  QStringLiteral("pstore"),
        QStringLiteral("bpf"),      QStringLiteral("tracefs"),     QStringLiteral("debugfs"),
        QStringLiteral("mqueue"),   QStringLiteral("hugetlbfs"),   QStringLiteral("configfs"),
        QStringLiteral("fusectl"),  QStringLiteral("fuse.portal"), QStringLiteral("fuse.gvfsd-fuse"),
        QStringLiteral("efivarfs"), QStringLiteral("binfmt_misc"), QStringLiteral("ramfs"),
        QStringLiteral("nsfs"),
    };
    return types;
}

const QSet<QString> &networkFsTypes()
{
    static const QSet<QString> types{
        QStringLiteral("nfs"),  QStringLiteral("nfs4"),       QStringLiteral("cifs"),
        QStringLiteral("smb3"), QStringLiteral("fuse.sshfs"),
    };
    return types;
}

// Whole path components: "/tmp2" is not within "/tmp".
bool isWithinMount(const QString &path, const QString &mountPoint)
{
    return mountPoint == QLatin1String("/") || path == mountPoint || path.startsWith(mountPoint + QLatin1Char('/'));
}

bool isOctalDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('7');
}

} // namespace

QString MountInfoParser::unescape(QStringView field)
{
    if (!field.contains(QLatin1Char('\\'))) {
        return field.toString();
    }
    QByteArray bytes;
    bytes.reserve(field.size());
    qsizetype runStart = 0; // start of the text not yet copied to `bytes`
    qsizetype i = 0;
    while (i < field.size()) {
        if (field[i] == QLatin1Char('\\') && i + 3 < field.size() && isOctalDigit(field[i + 1]) &&
            isOctalDigit(field[i + 2]) && isOctalDigit(field[i + 3])) {
            bytes.append(field.sliced(runStart, i - runStart).toUtf8());
            const int value = ((field[i + 1].unicode() - '0') * 64) + ((field[i + 2].unicode() - '0') * 8) +
                              (field[i + 3].unicode() - '0');
            bytes.append(static_cast<char>(value & 0xff));
            i += 4;
            runStart = i;
            continue;
        }
        ++i;
    }
    bytes.append(field.sliced(runStart).toUtf8());
    return QString::fromUtf8(bytes);
}

QList<MountInfoEntry> MountInfoParser::parse(const QString &text)
{
    QList<MountInfoEntry> entries;
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList fields = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const qsizetype separator = fields.indexOf(QStringLiteral("-"), kFixedFields);
        if (separator < kFixedFields || fields.size() < separator + kTailFields) {
            continue;
        }
        bool idOk = false;
        bool parentOk = false;
        MountInfoEntry entry;
        entry.mountId = fields[0].toInt(&idOk);
        entry.parentId = fields[1].toInt(&parentOk);
        const QStringList devNumbers = fields[2].split(QLatin1Char(':'));
        if (!idOk || !parentOk || devNumbers.size() != 2) {
            continue;
        }
        bool majorOk = false;
        bool minorOk = false;
        entry.major = devNumbers[0].toUInt(&majorOk);
        entry.minor = devNumbers[1].toUInt(&minorOk);
        if (!majorOk || !minorOk) {
            continue;
        }
        entry.root = unescape(fields[3]);
        entry.mountPoint = unescape(fields[4]);
        entry.fsType = unescape(fields[separator + 1]);
        entry.source = unescape(fields[separator + 2]);
        entries.append(entry);
    }
    return entries;
}

bool MountInfoParser::isSystemFsType(const QString &fsType)
{
    return systemFsTypes().contains(fsType);
}

bool MountInfoParser::isNetworkFsType(const QString &fsType)
{
    return networkFsTypes().contains(fsType);
}

bool MountInfoParser::isTemporaryFsType(const QString &fsType)
{
    return fsType == QLatin1String("tmpfs") || fsType == QLatin1String("ramfs") ||
           fsType == QLatin1String("fuse.gvfsd-fuse");
}

bool MountInfoParser::isTemporaryLocation(const QString &path, const QList<MountInfoEntry> &entries)
{
    const MountInfoEntry *holder = nullptr;
    for (const MountInfoEntry &entry : entries) {
        if (isWithinMount(path, entry.mountPoint) &&
            (holder == nullptr || entry.mountPoint.size() >= holder->mountPoint.size())) {
            holder = &entry;
        }
    }
    return holder != nullptr && isTemporaryFsType(holder->fsType);
}

QList<MountInfoEntry> MountInfoParser::userMounts(const QList<MountInfoEntry> &entries)
{
    QList<MountInfoEntry> result;
    for (const MountInfoEntry &entry : entries) {
        if (!isSystemFsType(entry.fsType)) {
            result.append(entry);
        }
    }
    return result;
}
