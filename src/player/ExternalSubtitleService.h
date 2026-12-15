// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "repositories/SubtitleRepository.h"

#include <QString>
#include <QStringList>

#include <expected>
#include <optional>

class Clock;
class Database;

// The subtitles a user added to library files (US-015): UTF-8 copies in <subtitlesDir>/<file_id>/ plus their
// external_subtitles rows. The source files and the archive are only read (NFR-08); a copy belongs to the file's id, so
// it is found again when the source is gone or the disk is mounted elsewhere. Main thread only.
class ExternalSubtitleService
{
public:
    // `subtitlesDir`: AppPaths::subtitlesDir().
    ExternalSubtitleService(Database &database, const Clock &clock, QString subtitlesDir);

    // Copies a subtitle file for `fileId` and returns the copy's absolute path. The same content added twice keeps the
    // first copy; another file of the same name gets "-1", "-2", ... InvalidArgument: not a subtitle; IoError.
    [[nodiscard]] std::expected<QString, Error> import(qint64 fileId, const QString &sourcePath);
    // Absolute paths of the copies that exist, oldest first.
    [[nodiscard]] QStringList pathsFor(qint64 fileId) const;
    // The row of a copy (external_subtitles.id), and back: the path is empty if the row or its file is gone.
    [[nodiscard]] std::optional<qint64> idOf(qint64 fileId, const QString &copyPath) const;
    [[nodiscard]] QString pathOf(qint64 fileId, qint64 id) const;
    // Removes a copy made by import() and its row (the player could not read it).
    void discard(qint64 fileId, const QString &copyPath);

private:
    [[nodiscard]] QString absolutePath(const ExternalSubtitle &subtitle) const;

    SubtitleRepository m_repository;
    QString m_dir;
};
