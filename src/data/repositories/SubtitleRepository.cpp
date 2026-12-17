// SPDX-License-Identifier: GPL-3.0-or-later
#include "SubtitleRepository.h"

#include "Clock.h"
#include "Database.h"
#include "SqlValues.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace {

const QString kSelectColumns = u"SELECT id, file_id, stored_path, display_name, language, source, provider_file_id, "
                               u"added_at FROM %1 "_s;

ExternalSubtitle readSubtitle(const QSqlQuery &query)
{
    return ExternalSubtitle{
        .id = query.value(0).toLongLong(),
        .fileId = query.value(1).toLongLong(),
        .storedPath = query.value(2).toString(),
        .displayName = SqlValues::text(query.value(3)),
        .language = SqlValues::text(query.value(4)),
        .source =
            query.value(5).toString() == u"opensubtitles"_s ? SubtitleSource::OpenSubtitles : SubtitleSource::File,
        .providerFileId = SqlValues::text(query.value(6)),
        .addedAt = query.value(7).toLongLong(),
    };
}

} // namespace

SubtitleRepository::SubtitleRepository(Database &database, const Clock &clock, Files files)
    : m_database(database)
    , m_clock(clock)
    , m_table(files == Files::Library ? u"external_subtitles"_s : u"external_playback_subtitles"_s)
{}

std::expected<ExternalSubtitle, Error> SubtitleRepository::add(const NewSubtitle &subtitle)
{
    if (subtitle.storedPath.isEmpty()) {
        return std::unexpected(Error{.code = ErrorCode::InvalidArgument, .detail = u"empty subtitle path"_s});
    }
    auto query = m_database.prepare(u"INSERT INTO %1 (file_id, stored_path, display_name, language, "
                                    u"source, provider_file_id, added_at) VALUES (?, ?, ?, ?, ?, ?, ?)"_s.arg(m_table));
    if (!query) {
        return std::unexpected(query.error());
    }
    const qint64 now = m_clock.nowSecs();
    query->addBindValue(subtitle.fileId);
    query->addBindValue(subtitle.storedPath);
    query->addBindValue(SqlValues::bindText(subtitle.displayName));
    query->addBindValue(SqlValues::bindText(subtitle.language));
    query->addBindValue(subtitle.source == SubtitleSource::OpenSubtitles ? u"opensubtitles"_s : u"file"_s);
    query->addBindValue(SqlValues::bindText(subtitle.providerFileId));
    query->addBindValue(now);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    return ExternalSubtitle{
        .id = query->lastInsertId().toLongLong(),
        .fileId = subtitle.fileId,
        .storedPath = subtitle.storedPath,
        .displayName = subtitle.displayName,
        .language = subtitle.language,
        .source = subtitle.source,
        .providerFileId = subtitle.providerFileId,
        .addedAt = now,
    };
}

std::expected<QList<ExternalSubtitle>, Error> SubtitleRepository::listForFile(qint64 fileId) const
{
    auto query = m_database.prepare(kSelectColumns.arg(m_table) + u"WHERE file_id = ? ORDER BY added_at, id"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(fileId);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    QList<ExternalSubtitle> result;
    while (query->next()) {
        result.append(readSubtitle(*query));
    }
    return result;
}

std::expected<std::optional<ExternalSubtitle>, Error> SubtitleRepository::find(qint64 id) const
{
    auto query = m_database.prepare(kSelectColumns.arg(m_table) + u"WHERE id = ?"_s);
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (!query->next()) {
        return std::optional<ExternalSubtitle>();
    }
    return readSubtitle(*query);
}

std::expected<void, Error> SubtitleRepository::remove(qint64 id)
{
    auto query = m_database.prepare(u"DELETE FROM %1 WHERE id = ?"_s.arg(m_table));
    if (!query) {
        return std::unexpected(query.error());
    }
    query->addBindValue(id);
    if (auto done = Database::exec(*query); !done) {
        return std::unexpected(done.error());
    }
    if (query->numRowsAffected() == 0) {
        return std::unexpected(
            Error{.code = ErrorCode::NotFound, .detail = u"no external subtitle with id "_s + QString::number(id)});
    }
    return {};
}
