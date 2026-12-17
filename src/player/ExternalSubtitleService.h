// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/SubtitleRepository.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <expected>
#include <optional>

class Clock;
class Database;
struct OpenSubtitlesResult;

// The subtitles a user added to a video (US-015): UTF-8 copies in <subtitlesDir>/<file_id>/ plus their
// external_subtitles rows; for files that are not in the library <subtitlesDir>/external-<id>/ and
// external_playback_subtitles (US-032). `fileId` is the player's number (ExternalPlaybackRepository), never 0. The
// source files and the archive are only read (NFR-08); a copy belongs to the file's id, so it is found again when the
// source is gone or the disk is mounted elsewhere. Main thread only.
class ExternalSubtitleService
{
public:
    // `subtitlesDir`: AppPaths::subtitlesDir().
    ExternalSubtitleService(Database &database, const Clock &clock, QString subtitlesDir);

    // Copies a subtitle file for `fileId` and returns the copy's absolute path. The same content added twice keeps the
    // first copy; another file of the same name gets "-1", "-2", ... InvalidArgument: not a subtitle; IoError.
    [[nodiscard]] std::expected<QString, Error> import(qint64 fileId, const QString &sourcePath);
    // The same for a file downloaded from OpenSubtitles (US-027). The name comes from the service: only its last part
    // is used, and the language goes into it ("Film.tr.srt") where the player looks for it.
    [[nodiscard]] std::expected<QString, Error> importDownload(qint64 fileId, const OpenSubtitlesResult &result,
                                                               const QByteArray &data);
    // The copy of an OpenSubtitles file that was downloaded for `fileId` before; empty if there is none.
    [[nodiscard]] QString downloadedCopy(qint64 fileId, qint64 providerFileId) const;
    // Whether the copy at this path came from OpenSubtitles.
    [[nodiscard]] bool isDownloaded(qint64 fileId, const QString &copyPath) const;
    // Absolute paths of the copies that exist, oldest first.
    [[nodiscard]] QStringList pathsFor(qint64 fileId) const;
    // The row of a copy (external_subtitles.id), and back: the path is empty if the row or its file is gone.
    [[nodiscard]] std::optional<qint64> idOf(qint64 fileId, const QString &copyPath) const;
    [[nodiscard]] QString pathOf(qint64 fileId, qint64 id) const;
    // Removes a copy made by import() and its row (the player could not read it).
    void discard(qint64 fileId, const QString &copyPath);

private:
    [[nodiscard]] std::expected<QString, Error> add(NewSubtitle subtitle, const QString &fileName,
                                                    const QByteArray &data);
    [[nodiscard]] QList<ExternalSubtitle> rowsOf(qint64 fileId) const;
    [[nodiscard]] QString absolutePath(const ExternalSubtitle &subtitle) const;

    [[nodiscard]] const SubtitleRepository &rows(qint64 fileId) const;
    [[nodiscard]] SubtitleRepository &rows(qint64 fileId);

    SubtitleRepository m_library;
    SubtitleRepository m_external;
    QString m_dir;
};
