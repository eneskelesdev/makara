// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"

#include <QList>
#include <QString>

#include <expected>
#include <optional>

class Clock;
class Database;

enum class SubtitleSource { File, OpenSubtitles };

struct ExternalSubtitle
{
    qint64 id = 0;
    qint64 fileId = 0;
    QString storedPath; // subtitles/<file_id>/<name>, relative to the data directory (UTF-8 copy)
    QString displayName;
    QString language;
    SubtitleSource source = SubtitleSource::File;
    QString providerFileId; // OpenSubtitles file id
    qint64 addedAt = 0;
};

struct NewSubtitle
{
    qint64 fileId = 0;
    QString storedPath;
    QString displayName;
    QString language;
    SubtitleSource source = SubtitleSource::File;
    QString providerFileId;
};

// external_subtitles (rows only; the copied files are managed by the subtitle service). Main thread only.
class SubtitleRepository
{
public:
    SubtitleRepository(Database &database, const Clock &clock);

    // added_at = now. ConstraintViolation if the media file does not exist.
    [[nodiscard]] std::expected<ExternalSubtitle, Error> add(const NewSubtitle &subtitle);
    [[nodiscard]] std::expected<QList<ExternalSubtitle>, Error> listForFile(qint64 fileId) const; // by added_at, id
    [[nodiscard]] std::expected<std::optional<ExternalSubtitle>, Error> find(qint64 id) const;
    // NotFound if there is no such row.
    [[nodiscard]] std::expected<void, Error> remove(qint64 id);

private:
    Database &m_database;
    const Clock &m_clock;
};
