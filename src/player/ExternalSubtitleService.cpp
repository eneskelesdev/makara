// SPDX-License-Identifier: GPL-3.0-or-later
#include "ExternalSubtitleService.h"

#include "PlayerLog.h"
#include "SubtitleEncoding.h"
#include "TrackNames.h"
#include "net/OpenSubtitlesClient.h"
#include "repositories/ExternalPlaybackRepository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <algorithm>
#include <cstdlib>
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

// "Film.srt" in Turkish -> "Film.tr.srt". A name the service left out becomes the file's number.
QString downloadName(const OpenSubtitlesResult &result, const QString &language)
{
    constexpr qsizetype kMaxBytesOfName = 200; // a file system takes 255, the endings included
    QString name = result.fileName.isEmpty() ? result.release : result.fileName;
    name.replace(QLatin1Char('\\'), QLatin1Char('/'));
    name = name.sliced(name.lastIndexOf(QLatin1Char('/')) + 1);
    name.removeIf([](QChar c) { return !c.isPrint(); });
    QString suffix = QStringLiteral("srt");
    if (SubtitleEncoding::hasSubtitleSuffix(name)) {
        const QFileInfo info(name);
        suffix = info.suffix().toLower();
        name = info.completeBaseName();
    }
    const QString tail = QLatin1Char('.') + language;
    if (!language.isEmpty() && name.endsWith(tail, Qt::CaseInsensitive)) {
        name.chop(tail.size());
    }
    name = name.trimmed();
    while (name.toUtf8().size() > kMaxBytesOfName) {
        name.chop(1);
    }
    while (name.startsWith(QLatin1Char('.'))) {
        name.remove(0, 1);
    }
    if (name.isEmpty()) {
        name = QString::number(result.fileId);
    }
    return name + (language.isEmpty() ? QString() : tail) + QLatin1Char('.') + suffix;
}

// Id of the file's row in its own table.
qint64 rowId(qint64 fileId)
{
    return std::abs(fileId);
}

QByteArray contentOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

ExternalSubtitleService::ExternalSubtitleService(Database &database, const Clock &clock, QString subtitlesDir)
    : m_library(database, clock)
    , m_external(database, clock, SubtitleRepository::Files::External)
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
    return add({.fileId = fileId,
                .storedPath = {},
                .displayName = source.fileName(),
                .language = SubtitleEncoding::languageFromFileName(source.fileName()),
                .source = SubtitleSource::File,
                .providerFileId = {}},
               source.fileName(), in.readAll());
}

std::expected<QString, Error> ExternalSubtitleService::importDownload(qint64 fileId, const OpenSubtitlesResult &result,
                                                                      const QByteArray &data)
{
    const QString language = TrackNames::languageCode(result.language);
    const QString name = downloadName(result, language);
    return add({.fileId = fileId,
                .storedPath = {},
                .displayName = name,
                .language = language,
                .source = SubtitleSource::OpenSubtitles,
                .providerFileId = QString::number(result.fileId)},
               name, data);
}

std::expected<QString, Error> ExternalSubtitleService::add(NewSubtitle subtitle, const QString &fileName,
                                                           const QByteArray &data)
{
    const qint64 fileId = subtitle.fileId;
    const QByteArray text = SubtitleEncoding::toUtf8(data);
    if (data.size() > kMaxBytes || !SubtitleEncoding::looksLikeSubtitle(text)) {
        return std::unexpected(Error{ErrorCode::InvalidArgument, QStringLiteral("no subtitle text")});
    }
    for (const QString &existing : pathsFor(fileId)) {
        if (contentOf(existing) == text) {
            return existing;
        }
    }

    const QString id = ExternalPlaybackRepository::isExternal(fileId)
                           ? QStringLiteral("external-") + QString::number(rowId(fileId))
                           : QString::number(fileId);
    const QDir dir(QDir(m_dir).filePath(id));
    if (!dir.mkpath(QStringLiteral("."))) {
        return std::unexpected(Error{ErrorCode::IoError, QStringLiteral("cannot create ") + dir.path()});
    }
    QString name = fileName;
    for (int number = 1; dir.exists(name); ++number) {
        name = numbered(fileName, number);
    }
    const QString copy = dir.absoluteFilePath(name);
    QSaveFile out(copy);
    if (!out.open(QIODevice::WriteOnly) || out.write(text) != text.size() || !out.commit()) {
        return std::unexpected(Error{ErrorCode::IoError, out.errorString()});
    }
    subtitle.storedPath = kStoredPrefix + id + QLatin1Char('/') + name;
    subtitle.fileId = rowId(fileId);
    if (const auto row = rows(fileId).add(subtitle); !row) {
        QFile::remove(copy);
        return std::unexpected(row.error());
    }
    qCInfo(lcPlayer) << "subtitle added to file" << fileId << ":" << name;
    return copy;
}

const SubtitleRepository &ExternalSubtitleService::rows(qint64 fileId) const
{
    return ExternalPlaybackRepository::isExternal(fileId) ? m_external : m_library;
}

SubtitleRepository &ExternalSubtitleService::rows(qint64 fileId)
{
    return ExternalPlaybackRepository::isExternal(fileId) ? m_external : m_library;
}

QList<ExternalSubtitle> ExternalSubtitleService::rowsOf(qint64 fileId) const
{
    const auto list = rows(fileId).listForFile(rowId(fileId));
    if (!list) {
        qCWarning(lcPlayer) << "cannot list the subtitles of file" << fileId << ":" << list.error().detail;
        return {};
    }
    return *list;
}

QString ExternalSubtitleService::downloadedCopy(qint64 fileId, qint64 providerFileId) const
{
    const QString provider = QString::number(providerFileId);
    for (const ExternalSubtitle &row : rowsOf(fileId)) {
        if (row.source == SubtitleSource::OpenSubtitles && row.providerFileId == provider) {
            if (const QString path = absolutePath(row); QFileInfo::exists(path)) {
                return path;
            }
        }
    }
    return {};
}

bool ExternalSubtitleService::isDownloaded(qint64 fileId, const QString &copyPath) const
{
    const QList<ExternalSubtitle> list = rowsOf(fileId);
    return std::ranges::any_of(list, [&](const ExternalSubtitle &row) {
        return row.source == SubtitleSource::OpenSubtitles && absolutePath(row) == copyPath;
    });
}

QStringList ExternalSubtitleService::pathsFor(qint64 fileId) const
{
    QStringList paths;
    for (const ExternalSubtitle &row : rowsOf(fileId)) {
        const QString path = absolutePath(row);
        if (QFileInfo::exists(path)) {
            paths.append(path);
        }
    }
    return paths;
}

std::optional<qint64> ExternalSubtitleService::idOf(qint64 fileId, const QString &copyPath) const
{
    if (const auto list = rows(fileId).listForFile(rowId(fileId))) {
        for (const ExternalSubtitle &row : *list) {
            if (absolutePath(row) == copyPath) {
                return row.id;
            }
        }
    }
    return std::nullopt;
}

QString ExternalSubtitleService::pathOf(qint64 fileId, qint64 id) const
{
    const auto row = rows(fileId).find(id);
    if (!row || !*row || (*row)->fileId != rowId(fileId)) {
        return {};
    }
    const QString path = absolutePath(**row);
    return QFileInfo::exists(path) ? path : QString();
}

void ExternalSubtitleService::discard(qint64 fileId, const QString &copyPath)
{
    const auto list = rows(fileId).listForFile(rowId(fileId));
    if (!list) {
        return;
    }
    for (const ExternalSubtitle &row : *list) {
        if (absolutePath(row) == copyPath && rows(fileId).remove(row.id)) {
            QFile::remove(copyPath);
        }
    }
}

QString ExternalSubtitleService::absolutePath(const ExternalSubtitle &subtitle) const
{
    return QDir::cleanPath(QDir(m_dir).absoluteFilePath(subtitle.storedPath.mid(kStoredPrefix.size())));
}
