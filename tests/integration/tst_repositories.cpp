// SPDX-License-Identifier: GPL-3.0-or-later
// Repositories on a temporary database: CRUD of every repository, folder removal cascade and orphan pruning.
#include "Clock.h"
#include "Database.h"
#include "FolderRepository.h"
#include "MediaFileRepository.h"
#include "MetadataRepository.h"
#include "PlaybackStateRepository.h"
#include "SubtitleRepository.h"

#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

#define REQUIRE_OK(expr)                                                                                               \
    do {                                                                                                               \
        const auto &result_ = (expr);                                                                                  \
        QVERIFY2(result_.has_value(), result_ ? "" : qPrintable(describe(result_.error())));                           \
    } while (false)

ScannedFile movieFile(const QString &relPath, const QString &title, int year)
{
    return ScannedFile{.relPath = relPath,
                       .sizeBytes = 1000,
                       .mtime = 10,
                       .parsedKind = ParsedKind::Movie,
                       .parsedTitle = title,
                       .parsedYear = year,
                       .parsedSeason = std::nullopt,
                       .parsedEpisode = std::nullopt,
                       .seriesGroupKey = {}};
}

ScannedFile episodeFile(const QString &relPath, int season, int episode)
{
    return ScannedFile{.relPath = relPath,
                       .sizeBytes = 500,
                       .mtime = 20,
                       .parsedKind = ParsedKind::Episode,
                       .parsedTitle = u"Dizi"_s,
                       .parsedYear = std::nullopt,
                       .parsedSeason = season,
                       .parsedEpisode = episode,
                       .seriesGroupKey = u"dizi|/Diziler/Dizi"_s};
}

NewFolder pathFolder(const QString &path)
{
    return NewFolder{.identityMode = FolderIdentityMode::Path, .volumeUuid = {}, .relPath = path, .absPath = path};
}

} // namespace

class TestRepositories : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    int m_counter = 0;
    std::unique_ptr<Database> m_db;
    ManualClock m_clock{1'700'000'000};
    std::unique_ptr<FolderRepository> m_folders;
    std::unique_ptr<MediaFileRepository> m_files;
    std::unique_ptr<MetadataRepository> m_metadata;
    std::unique_ptr<PlaybackStateRepository> m_playback;
    std::unique_ptr<SubtitleRepository> m_subtitles;

    qint64 addFolder(const QString &path)
    {
        auto folder = m_folders->add(pathFolder(path));
        return folder ? folder->id : -1;
    }

    qint64 count(const QString &table)
    {
        // Table names come from the test itself, never from input.
        auto query = m_db->execute(u"SELECT count(*) FROM "_s + table);
        return query && query->next() ? query->value(0).toLongLong() : -1;
    }

private slots:
    void initTestCase() { QVERIFY(m_dir.isValid()); }

    // A fresh database file per test function.
    void init()
    {
        auto db = Database::open(m_dir.filePath(QStringLiteral("repo-%1.sqlite").arg(++m_counter)));
        REQUIRE_OK(db);
        m_db = std::move(*db);
        m_clock.set(1'700'000'000);
        m_folders = std::make_unique<FolderRepository>(*m_db, m_clock);
        m_files = std::make_unique<MediaFileRepository>(*m_db, m_clock);
        m_metadata = std::make_unique<MetadataRepository>(*m_db, m_clock);
        m_playback = std::make_unique<PlaybackStateRepository>(*m_db, m_clock);
        m_subtitles = std::make_unique<SubtitleRepository>(*m_db, m_clock);
    }

    void cleanup()
    {
        m_subtitles.reset();
        m_playback.reset();
        m_metadata.reset();
        m_files.reset();
        m_folders.reset();
        m_db.reset();
    }

    // ------------------------------------------------------------------------------------------------ folders
    void folderAddListFind()
    {
        auto uuidFolder = m_folders->add(NewFolder{.identityMode = FolderIdentityMode::Uuid,
                                                   .volumeUuid = u"1234-ABCD"_s,
                                                   .relPath = u"/Filmler"_s,
                                                   .absPath = u"/media/enes/Arsiv/Filmler"_s});
        REQUIRE_OK(uuidFolder);
        QVERIFY(uuidFolder->id > 0);
        QCOMPARE(uuidFolder->addedAt, 1'700'000'000);
        m_clock.advance(5);
        auto plain = m_folders->add(pathFolder(u"/home/enes/Videolar"_s));
        REQUIRE_OK(plain);

        auto listed = m_folders->list();
        REQUIRE_OK(listed);
        QCOMPARE(listed->size(), 2);
        const FolderRecord &first = listed->at(0);
        QCOMPARE(first.id, uuidFolder->id);
        QCOMPARE(first.identityMode, FolderIdentityMode::Uuid);
        QCOMPARE(first.volumeUuid, u"1234-ABCD"_s);
        QCOMPARE(first.relPath, u"/Filmler"_s);
        QCOMPARE(first.lastAbsPath, u"/media/enes/Arsiv/Filmler"_s);
        QVERIFY(first.previousAbsPath.isNull());
        QCOMPARE(first.lastScanAt, std::nullopt);
        const FolderRecord &second = listed->at(1);
        QCOMPARE(second.identityMode, FolderIdentityMode::Path);
        QVERIFY(second.volumeUuid.isNull());
        QCOMPARE(second.addedAt, 1'700'000'005);

        auto found = m_folders->find(plain->id);
        REQUIRE_OK(found);
        QVERIFY(found->has_value());
        QCOMPARE((*found)->lastAbsPath, u"/home/enes/Videolar"_s);
        auto missing = m_folders->find(9999);
        REQUIRE_OK(missing);
        QVERIFY(!missing->has_value());

        auto byIdentity = m_folders->findByIdentity(FolderIdentityMode::Uuid, u"1234-ABCD"_s, u"/Filmler"_s);
        REQUIRE_OK(byIdentity);
        QCOMPARE((*byIdentity)->id, uuidFolder->id);
        auto byPath = m_folders->findByIdentity(FolderIdentityMode::Path, QString(), u"/home/enes/Videolar"_s);
        REQUIRE_OK(byPath);
        QCOMPARE((*byPath)->id, plain->id);
    }

    void folderDuplicatesAndInvalidInput()
    {
        REQUIRE_OK(m_folders->add(pathFolder(u"/a"_s)));
        auto duplicatePath = m_folders->add(pathFolder(u"/a"_s));
        QVERIFY(!duplicatePath);
        QCOMPARE(duplicatePath.error().code, ErrorCode::ConstraintViolation);

        const NewFolder uuid{.identityMode = FolderIdentityMode::Uuid,
                             .volumeUuid = u"U1"_s,
                             .relPath = u"/x"_s,
                             .absPath = u"/media/x"_s};
        REQUIRE_OK(m_folders->add(uuid));
        auto duplicateUuid = m_folders->add(uuid);
        QVERIFY(!duplicateUuid);
        QCOMPARE(duplicateUuid.error().code, ErrorCode::ConstraintViolation);
        // Same path inside another disk is a different folder.
        REQUIRE_OK(m_folders->add(NewFolder{.identityMode = FolderIdentityMode::Uuid,
                                            .volumeUuid = u"U2"_s,
                                            .relPath = u"/x"_s,
                                            .absPath = u"/media/y"_s}));

        auto noUuid = m_folders->add(NewFolder{
            .identityMode = FolderIdentityMode::Uuid, .volumeUuid = {}, .relPath = u"/z"_s, .absPath = u"/z"_s});
        QVERIFY(!noUuid);
        QCOMPARE(noUuid.error().code, ErrorCode::InvalidArgument);
        auto emptyPath = m_folders->add(pathFolder(QString()));
        QCOMPARE(emptyPath.error().code, ErrorCode::InvalidArgument);
    }

    void folderPathUpdates()
    {
        const qint64 id = addFolder(u"/media/enes/Arsiv/Filmler"_s);
        QVERIFY(id > 0);
        auto unchanged = m_folders->updatePath(id, u"/media/enes/Arsiv/Filmler"_s);
        REQUIRE_OK(unchanged);
        QVERIFY(!*unchanged);

        auto changed = m_folders->updatePath(id, u"/media/enes/Arsiv1/Filmler"_s);
        REQUIRE_OK(changed);
        QVERIFY(*changed);
        auto folder = m_folders->find(id);
        REQUIRE_OK(folder);
        QCOMPARE((*folder)->lastAbsPath, u"/media/enes/Arsiv1/Filmler"_s);
        QCOMPARE((*folder)->previousAbsPath, u"/media/enes/Arsiv/Filmler"_s);

        REQUIRE_OK(m_folders->setPreviousPath(id, QString()));
        folder = m_folders->find(id);
        QVERIFY((*folder)->previousAbsPath.isNull());

        m_clock.advance(60);
        QCOMPARE((*folder)->parserVersion, 0);
        REQUIRE_OK(m_folders->markScanned(id, 7));
        folder = m_folders->find(id);
        QCOMPARE((*folder)->lastScanAt, std::optional<qint64>(1'700'000'060));
        QCOMPARE((*folder)->parserVersion, 7);

        QCOMPARE(m_folders->updatePath(4242, u"/x"_s).error().code, ErrorCode::NotFound);
        QCOMPARE(m_folders->setPreviousPath(4242, u"/x"_s).error().code, ErrorCode::NotFound);
        QCOMPARE(m_folders->markScanned(4242, 1).error().code, ErrorCode::NotFound);
        QCOMPARE(m_folders->updatePath(id, QString()).error().code, ErrorCode::InvalidArgument);
    }

    void folderRemove()
    {
        const qint64 id = addFolder(u"/a"_s);
        REQUIRE_OK(m_folders->remove(id));
        auto listed = m_folders->list();
        REQUIRE_OK(listed);
        QVERIFY(listed->isEmpty());
        auto again = m_folders->remove(id);
        QVERIFY(!again);
        QCOMPARE(again.error().code, ErrorCode::NotFound);
    }

    void volumes()
    {
        auto none = m_folders->volume(u"1234-ABCD"_s);
        REQUIRE_OK(none);
        QVERIFY(!none->has_value());
        REQUIRE_OK(m_folders->upsertVolume(u"1234-ABCD"_s, u"Arşiv"_s, u"/media/enes/Arsiv"_s));
        m_clock.advance(10);
        REQUIRE_OK(m_folders->upsertVolume(u"1234-ABCD"_s, u"Arşiv"_s, u"/media/enes/Arsiv1"_s));
        auto volume = m_folders->volume(u"1234-ABCD"_s);
        REQUIRE_OK(volume);
        QVERIFY(volume->has_value());
        QCOMPARE((*volume)->label, u"Arşiv"_s);
        QCOMPARE((*volume)->lastMountPoint, u"/media/enes/Arsiv1"_s);
        QCOMPARE((*volume)->lastSeenAt, std::optional<qint64>(1'700'000'010));
        QCOMPARE(count(u"volumes"_s), 1);
        QCOMPARE(m_folders->upsertVolume(QString(), {}, {}).error().code, ErrorCode::InvalidArgument);
    }

    // ------------------------------------------------------------------------------------------------ media files
    void mediaFileUpsertInsertsAndUpdates()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        auto ids = m_files->upsertBatch(
            folder, {movieFile(u"B/Film.2019.mkv"_s, u"Film"_s, 2019), episodeFile(u"A/Dizi.S01E02.mkv"_s, 1, 2)});
        REQUIRE_OK(ids);
        QCOMPARE(ids->size(), 2);

        auto listed = m_files->listByFolder(folder);
        REQUIRE_OK(listed);
        QCOMPARE(listed->size(), 2);
        // Ordered by rel_path.
        const MediaFileRecord &episode = listed->at(0);
        QCOMPARE(episode.id, ids->at(1));
        QCOMPARE(episode.relPath, u"A/Dizi.S01E02.mkv"_s);
        QCOMPARE(episode.parsedKind, ParsedKind::Episode);
        QCOMPARE(episode.parsedSeason, std::optional<int>(1));
        QCOMPARE(episode.parsedEpisode, std::optional<int>(2));
        QCOMPARE(episode.seriesGroupKey, u"dizi|/Diziler/Dizi"_s);
        QCOMPARE(episode.presence, FilePresence::Present);
        QCOMPARE(episode.matchState, MatchState::Pending);
        QCOMPARE(episode.addedAt, 1'700'000'000);
        const MediaFileRecord &movie = listed->at(1);
        QCOMPARE(movie.parsedTitle, u"Film"_s);
        QCOMPARE(movie.parsedYear, std::optional<int>(2019));
        QCOMPARE(movie.parsedSeason, std::nullopt);
        QCOMPARE(movie.sizeBytes, std::optional<qint64>(1000));

        // Second scan: same key -> same id, added_at kept, size updated, presence back to present.
        REQUIRE_OK(m_files->setPresence({ids->at(0)}, FilePresence::Missing));
        m_clock.advance(3600);
        ScannedFile changed = movieFile(u"B/Film.2019.mkv"_s, u"Film"_s, 2019);
        changed.sizeBytes = 2000;
        auto again = m_files->upsertBatch(folder, {changed});
        REQUIRE_OK(again);
        QCOMPARE(again->first(), ids->at(0));
        auto file = m_files->find(ids->at(0));
        REQUIRE_OK(file);
        QCOMPARE((*file)->sizeBytes, std::optional<qint64>(2000));
        QCOMPARE((*file)->addedAt, 1'700'000'000);
        QCOMPARE((*file)->presence, FilePresence::Present);
        QCOMPARE(count(u"media_files"_s), 2);

        // Same relative path in another folder is another file.
        const qint64 other = addFolder(u"/diger"_s);
        auto otherIds = m_files->upsertBatch(other, {movieFile(u"B/Film.2019.mkv"_s, u"Film"_s, 2019)});
        REQUIRE_OK(otherIds);
        QVERIFY(otherIds->first() != ids->at(0));

        auto byPath = m_files->findByPath(folder, u"A/Dizi.S01E02.mkv"_s);
        REQUIRE_OK(byPath);
        QCOMPARE((*byPath)->id, ids->at(1));
        auto none = m_files->findByPath(folder, u"nope.mkv"_s);
        REQUIRE_OK(none);
        QVERIFY(!none->has_value());
    }

    void mediaFileMatchIsKeptOrReset()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        auto movieId =
            m_metadata->upsertMovie(MovieRecord{.tmdbId = 603, .title = u"Matrix"_s, .metaLanguage = u"tr-TR"_s});
        REQUIRE_OK(movieId);
        auto ids = m_files->upsertBatch(
            folder, {movieFile(u"auto.mkv"_s, u"Matrix"_s, 1999), movieFile(u"manual.mkv"_s, u"Matrix"_s, 1999)});
        REQUIRE_OK(ids);
        REQUIRE_OK(m_files->setMatch(ids->at(0), MatchUpdate{.state = MatchState::Matched, .movieId = *movieId}));
        REQUIRE_OK(m_files->setMatch(ids->at(1),
                                     MatchUpdate{.state = MatchState::Matched, .movieId = *movieId, .manual = true}));

        // Re-scan with identical parse: both matches stay.
        REQUIRE_OK(m_files->upsertBatch(
            folder, {movieFile(u"auto.mkv"_s, u"Matrix"_s, 1999), movieFile(u"manual.mkv"_s, u"Matrix"_s, 1999)}));
        QCOMPARE((*m_files->find(ids->at(0)))->movieId, std::optional<qint64>(*movieId));

        // Parse changed: the automatic match is reset, the manual one is kept (US-027: scans never touch it).
        REQUIRE_OK(m_files->upsertBatch(folder, {movieFile(u"auto.mkv"_s, u"Matrix Reloaded"_s, 2003),
                                                 movieFile(u"manual.mkv"_s, u"Matrix Reloaded"_s, 2003)}));
        auto automatic = m_files->find(ids->at(0));
        REQUIRE_OK(automatic);
        QCOMPARE((*automatic)->matchState, MatchState::Pending);
        QCOMPARE((*automatic)->movieId, std::nullopt);
        QCOMPARE((*automatic)->parsedTitle, u"Matrix Reloaded"_s);
        auto manual = m_files->find(ids->at(1));
        REQUIRE_OK(manual);
        QCOMPARE((*manual)->matchState, MatchState::Matched);
        QVERIFY((*manual)->manualMatch);
        QCOMPARE((*manual)->movieId, std::optional<qint64>(*movieId));
        QCOMPARE((*manual)->parsedYear, std::optional<int>(2003));

        // Unmatched with a reason; the reason is dropped for other states.
        REQUIRE_OK(m_files->setMatch(
            ids->at(0), MatchUpdate{.state = MatchState::Unmatched, .reason = UnmatchedReason::Ambiguous}));
        QCOMPARE((*m_files->find(ids->at(0)))->unmatchedReason, UnmatchedReason::Ambiguous);
        REQUIRE_OK(m_files->setMatch(ids->at(0),
                                     MatchUpdate{.state = MatchState::Pending, .reason = UnmatchedReason::NoResult}));
        QCOMPARE((*m_files->find(ids->at(0)))->unmatchedReason, UnmatchedReason::None);

        QCOMPARE(m_files->setMatch(4242, MatchUpdate{}).error().code, ErrorCode::NotFound);
        auto badMovie = m_files->setMatch(ids->at(0), MatchUpdate{.state = MatchState::Matched, .movieId = 4242});
        QCOMPARE(badMovie.error().code, ErrorCode::ConstraintViolation);
    }

    // T-012 (review T-006): the initial state follows the parse; schema v2 columns; which changes reset a match.
    void mediaFileInitialStateAndScanColumns()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        ScannedFile unknown{.relPath = u"rastgele_video_final2.mp4"_s, .sizeBytes = 10, .mtime = 1};
        ScannedFile extra{.relPath = u"Inception (2010)/Trailers/Teaser.mkv"_s, .sizeBytes = 10, .mtime = 1};
        extra.isExtra = true;
        ScannedFile assumed = episodeFile(u"Ezel/Ezel 45. Bölüm.mkv"_s, 1, 45);
        assumed.parsedSeasonAssumed = true;
        auto ids =
            m_files->upsertBatch(folder, {unknown, extra, assumed, movieFile(u"Film.2019.mkv"_s, u"Film"_s, 2019)});
        REQUIRE_OK(ids);

        auto row = m_files->find(ids->at(0));
        QCOMPARE((*row)->matchState, MatchState::Unmatched);
        QCOMPARE((*row)->unmatchedReason, UnmatchedReason::ParseFailed);
        QVERIFY(!(*row)->isExtra);
        row = m_files->find(ids->at(1));
        QCOMPARE((*row)->matchState, MatchState::Unmatched);
        QCOMPARE((*row)->unmatchedReason, UnmatchedReason::ParseFailed);
        QVERIFY((*row)->isExtra);
        row = m_files->find(ids->at(2));
        QCOMPARE((*row)->matchState, MatchState::Pending);
        QCOMPARE((*row)->unmatchedReason, UnmatchedReason::None);
        QVERIFY((*row)->parsedSeasonAssumed);
        row = m_files->find(ids->at(3));
        QCOMPARE((*row)->matchState, MatchState::Pending);
        QVERIFY(!(*row)->parsedSeasonAssumed);

        // A matched episode whose series group key changes (another series root) is matched again.
        auto seriesId =
            m_metadata->upsertSeries(SeriesRecord{.tmdbId = 1, .title = u"Ezel"_s, .metaLanguage = u"tr"_s});
        REQUIRE_OK(seriesId);
        auto episodeId = m_metadata->upsertEpisode(EpisodeRecord{.seriesId = *seriesId, .season = 1, .episode = 45});
        REQUIRE_OK(episodeId);
        REQUIRE_OK(m_files->setMatch(ids->at(2), MatchUpdate{.state = MatchState::Matched, .episodeId = *episodeId}));
        REQUIRE_OK(m_files->upsertBatch(folder, {assumed}));
        QCOMPARE((*m_files->find(ids->at(2)))->matchState, MatchState::Matched); // nothing changed
        ScannedFile regrouped = assumed;
        regrouped.seriesGroupKey = u"dizi|/Diziler/Baska"_s;
        REQUIRE_OK(m_files->upsertBatch(folder, {regrouped}));
        row = m_files->find(ids->at(2));
        QCOMPARE((*row)->matchState, MatchState::Pending);
        QCOMPARE((*row)->episodeId, std::nullopt);
        QCOMPARE((*row)->seriesGroupKey, u"dizi|/Diziler/Baska"_s);

        // Season-assumed flips: reset as well.
        REQUIRE_OK(m_files->setMatch(ids->at(2), MatchUpdate{.state = MatchState::Matched, .episodeId = *episodeId}));
        regrouped.parsedSeasonAssumed = false;
        REQUIRE_OK(m_files->upsertBatch(folder, {regrouped}));
        QCOMPARE((*m_files->find(ids->at(2)))->matchState, MatchState::Pending);

        // A matched movie that now parses as Unknown goes to Unmatched / parse_failed, not to pending.
        auto movieId = m_metadata->upsertMovie(MovieRecord{.tmdbId = 7, .title = u"Film"_s, .metaLanguage = u"tr"_s});
        REQUIRE_OK(movieId);
        REQUIRE_OK(m_files->setMatch(ids->at(3), MatchUpdate{.state = MatchState::Matched, .movieId = *movieId}));
        ScannedFile unparsed{.relPath = u"Film.2019.mkv"_s, .sizeBytes = 1000, .mtime = 10};
        REQUIRE_OK(m_files->upsertBatch(folder, {unparsed}));
        row = m_files->find(ids->at(3));
        QCOMPARE((*row)->matchState, MatchState::Unmatched);
        QCOMPARE((*row)->unmatchedReason, UnmatchedReason::ParseFailed);
        QCOMPARE((*row)->movieId, std::nullopt);
    }

    void mediaFilePresence()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        auto ids =
            m_files->upsertBatch(folder, {movieFile(u"a.mkv"_s, u"A"_s, 2000), movieFile(u"b.mkv"_s, u"B"_s, 2001),
                                          movieFile(u"c.mkv"_s, u"C"_s, 2002)});
        REQUIRE_OK(ids);
        REQUIRE_OK(m_files->setPresence({ids->at(0), ids->at(2)}, FilePresence::Missing));
        auto listed = m_files->listByFolder(folder);
        REQUIRE_OK(listed);
        QCOMPARE(listed->at(0).presence, FilePresence::Missing);
        QCOMPARE(listed->at(1).presence, FilePresence::Present);
        QCOMPARE(listed->at(2).presence, FilePresence::Missing);
        REQUIRE_OK(m_files->setPresence({ids->at(0)}, FilePresence::Present));
        QCOMPARE((*m_files->find(ids->at(0)))->presence, FilePresence::Present);
    }

    void mediaFileBatchIsAllOrNothing()
    {
        auto ids = m_files->upsertBatch(4242, {movieFile(u"a.mkv"_s, u"A"_s, 2000)});
        QVERIFY(!ids);
        QCOMPARE(ids.error().code, ErrorCode::ConstraintViolation);

        const qint64 folder = addFolder(u"/arsiv"_s);
        // The second row is invalid: the first one must not stay behind.
        auto partial =
            m_files->upsertBatch(folder, {movieFile(u"ok.mkv"_s, u"A"_s, 2000), movieFile(QString(), u"B"_s, 2001)});
        QVERIFY(!partial);
        QCOMPARE(partial.error().code, ErrorCode::InvalidArgument);
        QCOMPARE(count(u"media_files"_s), 0);
    }

    // ------------------------------------------------------------------------------------------------ metadata
    void metadataMoviesAndGenres()
    {
        REQUIRE_OK(m_metadata->upsertGenres({{.tmdbId = 28, .name = u"Aksiyon"_s},
                                             {.tmdbId = 18, .name = u"Dram"_s},
                                             {.tmdbId = 878, .name = u"Bilim Kurgu"_s}}));
        REQUIRE_OK(m_metadata->upsertGenres({{.tmdbId = 28, .name = u"Action"_s}})); // renamed (language change)
        auto genres = m_metadata->genres();
        REQUIRE_OK(genres);
        QCOMPARE(genres->size(), 3);
        QCOMPARE(genres->at(0).name, u"Action"_s);

        MovieRecord movie{.tmdbId = 603,
                          .title = u"Matrix"_s,
                          .originalTitle = u"The Matrix"_s,
                          .year = 1999,
                          .overview = u"Neo..."_s,
                          .runtimeMin = 136,
                          .rating = 8.2,
                          .posterFile = u"posters/603.jpg"_s,
                          .backdropFile = u"backdrops/603.jpg"_s,
                          .metaLanguage = u"tr-TR"_s,
                          .genreIds = {28, 878}};
        auto id = m_metadata->upsertMovie(movie);
        REQUIRE_OK(id);
        auto stored = m_metadata->movie(*id);
        REQUIRE_OK(stored);
        QVERIFY(stored->has_value());
        QCOMPARE((*stored)->tmdbId, 603);
        QCOMPARE((*stored)->originalTitle, u"The Matrix"_s);
        QCOMPARE((*stored)->year, std::optional<int>(1999));
        QCOMPARE((*stored)->runtimeMin, std::optional<int>(136));
        QCOMPARE((*stored)->rating, std::optional<double>(8.2));
        QCOMPARE((*stored)->posterFile, u"posters/603.jpg"_s);
        QCOMPARE((*stored)->updatedAt, 1'700'000'000);
        QCOMPARE((*stored)->genreIds, QList<int>({28, 878}));

        // Update by tmdb id: same row, genres replaced, updated_at moves.
        m_clock.advance(100);
        movie.title = u"The Matrix"_s;
        movie.metaLanguage = u"en-US"_s;
        movie.genreIds = {18, 18};
        movie.rating = std::nullopt;
        auto again = m_metadata->upsertMovie(movie);
        REQUIRE_OK(again);
        QCOMPARE(*again, *id);
        auto byTmdb = m_metadata->movieByTmdbId(603);
        REQUIRE_OK(byTmdb);
        QCOMPARE((*byTmdb)->id, *id);
        QCOMPARE((*byTmdb)->title, u"The Matrix"_s);
        QCOMPARE((*byTmdb)->metaLanguage, u"en-US"_s);
        QCOMPARE((*byTmdb)->rating, std::nullopt);
        QCOMPARE((*byTmdb)->genreIds, QList<int>({18}));
        QCOMPARE((*byTmdb)->updatedAt, 1'700'000'100);
        QCOMPARE(count(u"movies"_s), 1);

        // Unknown genre id: foreign key, and the whole upsert is rolled back.
        movie.genreIds = {9999};
        movie.title = u"Should not be stored"_s;
        auto badGenre = m_metadata->upsertMovie(movie);
        QVERIFY(!badGenre);
        QCOMPARE(badGenre.error().code, ErrorCode::ConstraintViolation);
        QCOMPARE((*m_metadata->movie(*id))->title, u"The Matrix"_s);

        auto none = m_metadata->movieByTmdbId(1);
        REQUIRE_OK(none);
        QVERIFY(!none->has_value());
        QCOMPARE(m_metadata->upsertMovie(MovieRecord{.tmdbId = 0, .metaLanguage = u"tr-TR"_s}).error().code,
                 ErrorCode::InvalidArgument);
    }

    void metadataSeriesAndEpisodes()
    {
        REQUIRE_OK(m_metadata->upsertGenres({{.tmdbId = 18, .name = u"Dram"_s}}));
        auto seriesId = m_metadata->upsertSeries(SeriesRecord{.tmdbId = 1396,
                                                              .title = u"Breaking Bad"_s,
                                                              .firstAirYear = 2008,
                                                              .lastAirYear = 2013,
                                                              .metaLanguage = u"tr-TR"_s,
                                                              .genreIds = {18}});
        REQUIRE_OK(seriesId);
        auto series = m_metadata->series(*seriesId);
        REQUIRE_OK(series);
        QCOMPARE((*series)->firstAirYear, std::optional<int>(2008));
        QCOMPARE((*series)->lastAirYear, std::optional<int>(2013));
        QCOMPARE((*series)->genreIds, QList<int>({18}));
        auto byTmdb = m_metadata->seriesByTmdbId(1396);
        REQUIRE_OK(byTmdb);
        QCOMPARE((*byTmdb)->id, *seriesId);

        auto e2 = m_metadata->upsertEpisode(
            EpisodeRecord{.seriesId = *seriesId, .season = 1, .episode = 2, .title = u"Kedi Çantada"_s});
        auto e1 = m_metadata->upsertEpisode(EpisodeRecord{.seriesId = *seriesId,
                                                          .season = 1,
                                                          .episode = 1,
                                                          .title = u"Pilot"_s,
                                                          .runtimeMin = 58,
                                                          .stillFile = u"s.jpg"_s});
        REQUIRE_OK(e1);
        REQUIRE_OK(e2);
        auto updated = m_metadata->upsertEpisode(
            EpisodeRecord{.seriesId = *seriesId, .season = 1, .episode = 2, .title = u"Cat's in the Bag"_s});
        REQUIRE_OK(updated);
        QCOMPARE(*updated, *e2);
        auto episodes = m_metadata->episodes(*seriesId);
        REQUIRE_OK(episodes);
        QCOMPARE(episodes->size(), 2);
        QCOMPARE(episodes->at(0).episode, 1);
        QCOMPARE(episodes->at(0).runtimeMin, std::optional<int>(58));
        QCOMPARE(episodes->at(0).stillFile, u"s.jpg"_s);
        QCOMPARE(episodes->at(1).title, u"Cat's in the Bag"_s);

        auto orphanEpisode = m_metadata->upsertEpisode(EpisodeRecord{.seriesId = 4242, .season = 1, .episode = 1});
        QCOMPARE(orphanEpisode.error().code, ErrorCode::ConstraintViolation);
    }

    // ------------------------------------------------------------------------------------------------ playback
    void playbackState()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        auto ids = m_files->upsertBatch(folder, {movieFile(u"a.mkv"_s, u"A"_s, 2000)});
        REQUIRE_OK(ids);
        const qint64 file = ids->first();

        auto none = m_playback->get(file);
        REQUIRE_OK(none);
        QVERIFY(!none->has_value());

        REQUIRE_OK(m_playback->savePosition(file, 125.5, 5400.0));
        auto state = m_playback->get(file);
        REQUIRE_OK(state);
        QCOMPARE((*state)->positionS, std::optional<double>(125.5));
        QCOMPARE((*state)->durationS, std::optional<double>(5400.0));
        QCOMPARE((*state)->lastPlayedAt, std::optional<qint64>(1'700'000'000));
        QVERIFY(!(*state)->watched);
        QCOMPARE((*state)->subDelayMs, 0);

        REQUIRE_OK(m_playback->setTracks(file, u"aid:2"_s, u"ext:7"_s));
        REQUIRE_OK(m_playback->setSubDelay(file, -250));
        REQUIRE_OK(m_playback->setHiddenFromContinue(file, true));
        m_clock.advance(10);
        REQUIRE_OK(m_playback->setWatched(file, true));
        state = m_playback->get(file);
        QCOMPARE((*state)->audioTrack, u"aid:2"_s);
        QCOMPARE((*state)->subtitleTrack, u"ext:7"_s);
        QCOMPARE((*state)->subDelayMs, -250);
        QVERIFY((*state)->hiddenFromContinue);
        QVERIFY((*state)->watched);
        QCOMPARE((*state)->watchedAt, std::optional<qint64>(1'700'000'010));
        // Setters do not touch other columns.
        QCOMPARE((*state)->positionS, std::optional<double>(125.5));

        m_clock.advance(10);
        REQUIRE_OK(m_playback->setWatched(file, false));
        REQUIRE_OK(m_playback->finish(file, 5400.0));
        state = m_playback->get(file);
        QCOMPARE((*state)->positionS, std::nullopt);
        QVERIFY((*state)->watched);
        QCOMPARE((*state)->watchedAt, std::optional<qint64>(1'700'000'020));
        QCOMPARE((*state)->lastPlayedAt, std::optional<qint64>(1'700'000'020));
        QCOMPARE((*state)->audioTrack, u"aid:2"_s);

        REQUIRE_OK(m_playback->clearPosition(file));
        REQUIRE_OK(m_playback->setWatched(file, false));
        REQUIRE_OK(m_playback->setHiddenFromContinue(file, false));
        REQUIRE_OK(m_playback->setTracks(file, QString(), u"off"_s));
        state = m_playback->get(file);
        QCOMPARE((*state)->positionS, std::nullopt);
        QVERIFY(!(*state)->watched);
        QCOMPARE((*state)->watchedAt, std::nullopt);
        QVERIFY(!(*state)->hiddenFromContinue);
        QVERIFY((*state)->audioTrack.isNull());
        QCOMPARE((*state)->subtitleTrack, u"off"_s);
        QCOMPARE((*state)->subDelayMs, -250);

        // A setter creates the row on its own.
        auto more = m_files->upsertBatch(folder, {movieFile(u"b.mkv"_s, u"B"_s, 2001)});
        REQUIRE_OK(m_playback->setSubDelay(more->first(), 100));
        auto created = m_playback->get(more->first());
        QCOMPARE((*created)->subDelayMs, 100);
        QCOMPARE((*created)->positionS, std::nullopt);

        auto unknown = m_playback->savePosition(4242, 1.0, std::nullopt);
        QVERIFY(!unknown);
        QCOMPARE(unknown.error().code, ErrorCode::ConstraintViolation);
    }

    void seriesHiddenFromContinue()
    {
        auto seriesId = m_metadata->upsertSeries(SeriesRecord{.tmdbId = 1, .metaLanguage = u"tr-TR"_s});
        REQUIRE_OK(seriesId);
        QCOMPARE(m_playback->isSeriesHiddenFromContinue(*seriesId).value_or(true), false);
        REQUIRE_OK(m_playback->setSeriesHiddenFromContinue(*seriesId, true));
        REQUIRE_OK(m_playback->setSeriesHiddenFromContinue(*seriesId, true)); // idempotent
        QCOMPARE(m_playback->isSeriesHiddenFromContinue(*seriesId).value_or(false), true);
        REQUIRE_OK(m_playback->setSeriesHiddenFromContinue(*seriesId, false));
        QCOMPARE(m_playback->isSeriesHiddenFromContinue(*seriesId).value_or(true), false);
        QCOMPARE(m_playback->setSeriesHiddenFromContinue(4242, true).error().code, ErrorCode::ConstraintViolation);
    }

    // ------------------------------------------------------------------------------------------------ subtitles
    void subtitles()
    {
        const qint64 folder = addFolder(u"/arsiv"_s);
        auto ids = m_files->upsertBatch(folder, {movieFile(u"a.mkv"_s, u"A"_s, 2000)});
        REQUIRE_OK(ids);
        const qint64 file = ids->first();

        auto first = m_subtitles->add(NewSubtitle{.fileId = file,
                                                  .storedPath = u"subtitles/1/Film.tr.srt"_s,
                                                  .displayName = u"Film.tr.srt"_s,
                                                  .language = u"tr"_s,
                                                  .source = SubtitleSource::File});
        REQUIRE_OK(first);
        m_clock.advance(1);
        auto second = m_subtitles->add(NewSubtitle{.fileId = file,
                                                   .storedPath = u"subtitles/1/os-123.srt"_s,
                                                   .displayName = u"OpenSubtitles"_s,
                                                   .language = u"en"_s,
                                                   .source = SubtitleSource::OpenSubtitles,
                                                   .providerFileId = u"123"_s});
        REQUIRE_OK(second);

        auto listed = m_subtitles->listForFile(file);
        REQUIRE_OK(listed);
        QCOMPARE(listed->size(), 2);
        QCOMPARE(listed->at(0).id, first->id);
        QCOMPARE(listed->at(0).source, SubtitleSource::File);
        QCOMPARE(listed->at(0).addedAt, 1'700'000'000);
        QCOMPARE(listed->at(1).source, SubtitleSource::OpenSubtitles);
        QCOMPARE(listed->at(1).providerFileId, u"123"_s);
        QCOMPARE(listed->at(1).language, u"en"_s);

        auto found = m_subtitles->find(second->id);
        REQUIRE_OK(found);
        QCOMPARE((*found)->storedPath, u"subtitles/1/os-123.srt"_s);

        REQUIRE_OK(m_subtitles->remove(first->id));
        QCOMPARE(m_subtitles->listForFile(file)->size(), 1);
        QCOMPARE(m_subtitles->remove(first->id).error().code, ErrorCode::NotFound);
        auto gone = m_subtitles->find(first->id);
        REQUIRE_OK(gone);
        QVERIFY(!gone->has_value());

        auto orphan = m_subtitles->add(NewSubtitle{.fileId = 4242, .storedPath = u"x.srt"_s});
        QCOMPARE(orphan.error().code, ErrorCode::ConstraintViolation);
        QCOMPARE(m_subtitles->add(NewSubtitle{.fileId = file}).error().code, ErrorCode::InvalidArgument);
    }

    // ------------------------------------------------------------------------------------------------ removal
    // Removing a folder cascades to its files, playback state and subtitle rows; other folders are untouched;
    // movies / series left without files are removed by pruneOrphans().
    void folderRemovalCascadesAndPrunesOrphans()
    {
        REQUIRE_OK(m_metadata->upsertGenres({{.tmdbId = 18, .name = u"Dram"_s}}));
        auto onlyHere = m_metadata->upsertMovie(MovieRecord{.tmdbId = 1, .metaLanguage = u"tr-TR"_s, .genreIds = {18}});
        auto shared = m_metadata->upsertMovie(MovieRecord{.tmdbId = 2, .metaLanguage = u"tr-TR"_s});
        auto unrelated = m_metadata->upsertMovie(MovieRecord{.tmdbId = 3, .metaLanguage = u"tr-TR"_s});
        auto seriesHere =
            m_metadata->upsertSeries(SeriesRecord{.tmdbId = 10, .metaLanguage = u"tr-TR"_s, .genreIds = {18}});
        auto seriesKept = m_metadata->upsertSeries(SeriesRecord{.tmdbId = 11, .metaLanguage = u"tr-TR"_s});
        REQUIRE_OK(onlyHere);
        REQUIRE_OK(shared);
        REQUIRE_OK(unrelated);
        REQUIRE_OK(seriesHere);
        REQUIRE_OK(seriesKept);
        auto episodeHere = m_metadata->upsertEpisode(EpisodeRecord{.seriesId = *seriesHere, .season = 1, .episode = 1});
        auto episodeKept = m_metadata->upsertEpisode(EpisodeRecord{.seriesId = *seriesKept, .season = 1, .episode = 1});
        REQUIRE_OK(episodeHere);
        REQUIRE_OK(episodeKept);
        REQUIRE_OK(m_playback->setSeriesHiddenFromContinue(*seriesHere, true));

        const qint64 removed = addFolder(u"/silinecek"_s);
        const qint64 kept = addFolder(u"/kalacak"_s);
        auto removedFiles =
            m_files->upsertBatch(removed, {movieFile(u"a.mkv"_s, u"A"_s, 2000), movieFile(u"b.mkv"_s, u"B"_s, 2001),
                                           episodeFile(u"d.s01e01.mkv"_s, 1, 1)});
        auto keptFiles =
            m_files->upsertBatch(kept, {movieFile(u"b.mkv"_s, u"B"_s, 2001), episodeFile(u"e.s01e01.mkv"_s, 1, 1)});
        REQUIRE_OK(removedFiles);
        REQUIRE_OK(keptFiles);
        REQUIRE_OK(
            m_files->setMatch(removedFiles->at(0), MatchUpdate{.state = MatchState::Matched, .movieId = *onlyHere}));
        REQUIRE_OK(
            m_files->setMatch(removedFiles->at(1), MatchUpdate{.state = MatchState::Matched, .movieId = *shared}));
        REQUIRE_OK(m_files->setMatch(removedFiles->at(2),
                                     MatchUpdate{.state = MatchState::Matched, .episodeId = *episodeHere}));
        REQUIRE_OK(m_files->setMatch(keptFiles->at(0), MatchUpdate{.state = MatchState::Matched, .movieId = *shared}));
        REQUIRE_OK(
            m_files->setMatch(keptFiles->at(1), MatchUpdate{.state = MatchState::Matched, .episodeId = *episodeKept}));
        for (const qint64 file : {removedFiles->at(0), keptFiles->at(0)}) {
            REQUIRE_OK(m_playback->savePosition(file, 60.0, 100.0));
            REQUIRE_OK(m_subtitles->add(NewSubtitle{.fileId = file, .storedPath = u"subtitles/x.srt"_s}));
        }
        QCOMPARE(count(u"media_files"_s), 5);
        QCOMPARE(count(u"playback_state"_s), 2);
        QCOMPARE(count(u"external_subtitles"_s), 2);

        REQUIRE_OK(m_folders->remove(removed));

        QCOMPARE(m_files->listByFolder(removed)->size(), 0);
        QCOMPARE(m_files->listByFolder(kept)->size(), 2);
        QCOMPARE(count(u"media_files"_s), 2);
        QCOMPARE(count(u"playback_state"_s), 1);
        QCOMPARE(count(u"external_subtitles"_s), 1);
        QVERIFY(m_playback->get(keptFiles->at(0))->has_value());
        QCOMPARE(m_subtitles->listForFile(keptFiles->at(0))->size(), 1);
        // Metadata is not touched by the cascade itself.
        QCOMPARE(count(u"movies"_s), 3);

        auto pruned = m_metadata->pruneOrphans();
        REQUIRE_OK(pruned);
        // onlyHere + unrelated (never had a file) + seriesHere.
        QCOMPARE(*pruned, 3);
        QVERIFY(!m_metadata->movie(*onlyHere)->has_value());
        QVERIFY(!m_metadata->movie(*unrelated)->has_value());
        QVERIFY(m_metadata->movie(*shared)->has_value());
        QVERIFY(!m_metadata->series(*seriesHere)->has_value());
        QVERIFY(m_metadata->series(*seriesKept)->has_value());
        // Episodes, genre links and the "hidden" row of the pruned series cascade.
        QCOMPARE(m_metadata->episodes(*seriesHere)->size(), 0);
        QCOMPARE(m_metadata->episodes(*seriesKept)->size(), 1);
        QCOMPARE(count(u"movie_genres"_s), 0);
        QCOMPARE(count(u"series_genres"_s), 0);
        QCOMPARE(count(u"series_continue_hidden"_s), 0);
        QCOMPARE(count(u"genres"_s), 1);
        // Running it again removes nothing.
        QCOMPARE(m_metadata->pruneOrphans().value_or(-1), 0);
    }
};

QTEST_GUILESS_MAIN(TestRepositories)
#include "tst_repositories.moc"
