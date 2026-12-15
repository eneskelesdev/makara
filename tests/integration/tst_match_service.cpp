// SPDX-License-Identifier: GPL-3.0-or-later
// T-015: MatchService + ImageCache (US-004) on a temporary database, scratch library folders scanned by the real
// ScanService and the fake TMDB server (never the real TMDB): US-003 examples end to end (scan -> scanFinished ->
// match -> expected tmdb ids), movie / series / episode metadata, one series row per series, language rules (TR with
// en-US fallback, EN), poster preference and image files, pending on network errors / without a key and the retry
// triggers (key loaded at start-up, keyBecameValid, scanFinished), 429 never makes a file unmatched, offline restart
// without requests, second scan without requests, manual matches untouched, matchState progress.
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "FutureWait.h"
#include "InMemorySecretStore.h"
#include "MediaNameParser.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/ImageCache.h"
#include "net/TmdbClient.h"
#include "platform/FileSystemProbe.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTimer>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kArsiv = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;
const QString kKey = u"test-key-0000"_s;
constexpr int kWaitMs = 30'000;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

// US-003 table (the ambiguous "rastgele" row and "Dizi Adı", which has no record in the fake TMDB fixtures, are checked
// separately) -> TMDB id of the movie / series the file must be bound to.
const QList<std::pair<QString, int>> kUs003Expected = {
    {u"Filmler/Inception (2010)/Inception (2010).mkv"_s, 27205},
    {u"The.Matrix.1999.1080p.BluRay.x264.mkv"_s, 603},
    {u"Blade Runner 2049 (2017) [2160p].mkv"_s, 335984},
    {u"2001.A.Space.Odyssey.1968.mkv"_s, 62},
    {u"Breaking.Bad.S01E02.720p.mkv"_s, 1396},
    {u"Dark/Season 2/Dark - S02E05 - Lost and Found.mkv"_s, 70523},
    {u"the.office.us.2x03.mp4"_s, 2316},
    {u"Severance (2022)/S01/Severance.S01E01.mkv"_s, 95396},
};

} // namespace

class TestMatchService : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FakeTmdbServer> m_server;
    quint16 m_port = 0;
    QString m_language = u"tr"_s;

    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb;
    InMemorySecretStore *m_store = nullptr;
    std::unique_ptr<SecretStore> m_storeOwner;
    std::unique_ptr<TmdbKeyProvider> m_keys;
    std::unique_ptr<ImageCache> m_images;
    std::unique_ptr<MatchService> m_matches;

    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_root + u"/"_s + relative); }
    QString imagesDir() const { return m_dir->dataFilePath(u"images"_s); }

    void touch(const QString &relative) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(5));
    }

    bool startServer(quint16 port = 0)
    {
        m_server = std::make_unique<FakeTmdbServer>();
        if (!m_server->listen(port)) {
            return false;
        }
        m_port = m_server->port();
        return true;
    }

    // The service graph of the app (AppContext's order). `storedKey` empty: no key at all.
    void build(const QString &storedKey = kKey, bool load = true)
    {
        m_folders = std::make_unique<FolderService>(*m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
                                                    FolderService::Options{});
        m_scans = std::make_unique<ScanService>(*m_database, *m_folders, m_clock, ScanService::Options{});
        m_network = std::make_unique<QNetworkAccessManager>();
        HttpClient::Options options;
        options.timeout = 3s;
        options.backoffBase = 20ms;
        options.retryAfterUnit = 20ms;
        options.maxRetryDelay = 200ms;
        m_http = std::make_unique<HttpClient>(*m_network, options);
        m_tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:%1/tmdb/3"_s.arg(m_port)),
                                           .imageBase = QUrl(u"http://127.0.0.1:%1/tmdb-img/"_s.arg(m_port))});
        auto store = std::make_unique<InMemorySecretStore>();
        if (!storedKey.isEmpty()) {
            store->setValues({{SecretStore::kTmdbApiKey.toString(), storedKey}});
        }
        m_store = store.get();
        m_storeOwner = std::move(store);
        m_keys = std::make_unique<TmdbKeyProvider>(*m_storeOwner, *m_tmdb, QString());
        m_images = std::make_unique<ImageCache>(*m_http, *m_tmdb, imagesDir());
        m_matches = std::make_unique<MatchService>(
            *m_database, *m_tmdb, *m_images, *m_keys, m_scans.get(), m_clock,
            MatchService::Options{.language = [this] { return m_language; }, .followTriggers = true});
        if (load) {
            QSignalSpy loaded(m_keys.get(), &TmdbKeyProvider::loadedChanged);
            m_keys->load();
            QVERIFY(loaded.wait(5'000));
        }
    }

    void teardownServices()
    {
        m_matches.reset();
        m_images.reset();
        m_keys.reset();
        m_storeOwner.reset();
        m_store = nullptr;
        m_tmdb.reset();
        m_http.reset();
        m_network.reset();
        m_scans.reset();
        m_folders.reset();
    }

    void mountArsiv() { m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(u"arsiv"_s), u"ARSIV"_s, u"/"_s)); }

    // Mounts the disk, adds the folder (its scan starts, scanFinished starts matching) and waits for both to end.
    qint64 addFolder(const QString &relative)
    {
        QDir().mkpath(fsPath(relative));
        const auto added = m_folders->addFolder(QFileInfo(fsPath(relative)).canonicalFilePath());
        if (!added) {
            qWarning() << "addFolder failed" << relative;
            return 0;
        }
        return settle() ? added->id : 0;
    }

    bool settle()
    {
        // A finished scan starts a run through a queued call: idle twice in a row means really idle.
        return QTest::qWaitFor(
            [this] {
                if (!m_scans->isIdle() || !m_matches->isIdle()) {
                    return false;
                }
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                return m_scans->isIdle() && m_matches->isIdle();
            },
            kWaitMs);
    }

    bool runAndWait()
    {
        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        m_matches->retryPending();
        return QTest::qWaitFor([&] { return !finished.isEmpty(); }, kWaitMs) && settle();
    }

    std::expected<qint64, Error> applyByHand(qint64 fileId, bool series, int tmdbId)
    {
        std::optional<std::expected<qint64, Error>> answer;
        if (!m_matches->applyManualMatch(fileId, series, tmdbId, [&answer](const auto &item) { answer = item; }) ||
            !QTest::qWaitFor([&answer] { return answer.has_value(); }, kWaitMs)) {
            return std::unexpected(Error{.code = ErrorCode::Unknown, .detail = u"no answer"_s});
        }
        return *answer;
    }

    std::optional<MediaFileRecord> file(qint64 folderId, const QString &relPath) const
    {
        auto found = MediaFileRepository(*m_database, m_clock).findByPath(folderId, relPath);
        return found ? *found : std::nullopt;
    }

    // TMDB id the file is bound to (movie, or the series of its episode); 0 if none.
    qint64 tmdbIdOf(qint64 folderId, const QString &relPath) const
    {
        auto query = m_database->prepare(
            u"SELECT COALESCE(m.tmdb_id, s.tmdb_id) FROM media_files f LEFT JOIN movies m ON m.id = f.movie_id "
            u"LEFT JOIN episodes e ON e.id = f.episode_id LEFT JOIN series s ON s.id = e.series_id "
            u"WHERE f.folder_id = ? AND f.rel_path = ?"_s);
        if (!query) {
            return -1;
        }
        query->addBindValue(folderId);
        query->addBindValue(relPath);
        if (!Database::exec(*query) || !query->next()) {
            return -1;
        }
        return query->value(0).toLongLong();
    }

    int count(const QString &sql) const
    {
        auto query = m_database->execute(sql);
        return query && query->next() ? query->value(0).toInt() : -1;
    }

    QStringList genreNames(const QString &ownerTable, qint64 ownerId) const
    {
        const QString link = ownerTable == u"movies"_s ? u"movie_genres"_s : u"series_genres"_s;
        const QString column = ownerTable == u"movies"_s ? u"movie_id"_s : u"series_id"_s;
        auto query = m_database->prepare(u"SELECT g.name FROM %1 l JOIN genres g ON g.tmdb_id = l.genre_id "
                                         u"WHERE l.%2 = ? ORDER BY g.name"_s.arg(link, column));
        QStringList names;
        if (!query) {
            return names;
        }
        query->addBindValue(ownerId);
        if (!Database::exec(*query)) {
            return names;
        }
        while (query->next()) {
            names.append(query->value(0).toString());
        }
        return names;
    }

    qsizetype requestsWith(const QString &pathSuffix, const QString &language) const
    {
        return std::ranges::count_if(m_server->requests(), [&](const FakeTmdbServer::RecordedRequest &r) {
            return r.path.endsWith(pathSuffix) && r.query.queryItemValue(u"language"_s) == language;
        });
    }

    qsizetype imageRequests() const
    {
        return std::ranges::count_if(m_server->requests(), [](const FakeTmdbServer::RecordedRequest &r) {
            return r.path.startsWith(u"/tmdb-img/"_s);
        });
    }

    void createUs003Files()
    {
        for (const auto &[path, id] : kUs003Expected) {
            touch(u"arsiv/Kutuphane/"_s + path);
        }
        touch(u"arsiv/Kutuphane/Dizi Adı/Sezon 1/Bölüm 04.mkv"_s);
        touch(u"arsiv/Kutuphane/rastgele_video_final2.mp4"_s);
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_clock.set(1'700'000'000);
        m_language = u"tr"_s;
        QVERIFY(startServer());
    }

    void cleanup()
    {
        teardownServices();
        m_server.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 3 (+ AC 1/2 storage, scanFinished trigger): every US-003 movie / series example is bound to the right TMDB
    // record after a scan; the unparsable file stays parse_failed, "Dizi Adı" is no_result only because the fixtures
    // have no such record (strict AC 3: tst_match_service_qa::turkishLayoutRowBindsToTmdbRecord).
    void us003ExamplesMatchTheRightRecords()
    {
        build();
        mountArsiv();
        createUs003Files();
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        QVERIFY(folder > 0);

        for (const auto &[path, id] : kUs003Expected) {
            const auto row = file(folder, path);
            QVERIFY2(row, qPrintable(path));
            QVERIFY2(row->matchState == MatchState::Matched, qPrintable(path));
            QCOMPARE(tmdbIdOf(folder, path), qint64(id));
        }
        const auto noRecordSeries = file(folder, u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s);
        QVERIFY(noRecordSeries);
        QCOMPARE(noRecordSeries->matchState, MatchState::Unmatched);
        QCOMPARE(noRecordSeries->unmatchedReason, UnmatchedReason::NoResult);
        const auto random = file(folder, u"rastgele_video_final2.mp4"_s);
        QVERIFY(random);
        QCOMPARE(random->matchState, MatchState::Unmatched);
        QCOMPARE(random->unmatchedReason, UnmatchedReason::ParseFailed);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'pending'"_s), 0);
        // Nothing was sent for the unparsable file.
        for (const auto &request : m_server->requests()) {
            QVERIFY(!request.query.queryItemValue(u"query"_s).contains(u"rastgele"_s));
        }
    }

    // AC 2: movie fields (TR interface) and the image files.
    void movieMetadataIsStored()
    {
        build();
        mountArsiv();
        touch(u"arsiv/Filmler/Inception (2010)/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/Filmler"_s);
        QVERIFY(folder > 0);

        const auto row = file(folder, u"Inception (2010)/Inception (2010).mkv"_s);
        QVERIFY(row && row->movieId);
        QCOMPARE(row->matchState, MatchState::Matched);
        QVERIFY(!row->manualMatch);
        const auto movie = MetadataRepository(*m_database, m_clock).movie(*row->movieId);
        QVERIFY(movie && *movie);
        const MovieRecord &m = **movie;
        QCOMPARE(m.tmdbId, qint64(27205));
        QCOMPARE(m.title, u"Başlangıç"_s);
        QCOMPARE(m.originalTitle, u"Inception"_s);
        QCOMPARE(m.year, std::optional<int>(2010));
        QVERIFY(m.overview.size() > 50);
        QCOMPARE(m.runtimeMin, std::optional<int>(148));
        QVERIFY(m.rating && *m.rating > 0.0);
        QCOMPARE(m.metaLanguage, u"tr-TR"_s);
        // Poster: the Turkish one first; backdrop: the textless one.
        QCOMPARE(m.posterFile, u"posters/inception_poster_tr.jpg"_s);
        QCOMPARE(m.backdropFile, u"backdrops/inception_backdrop.jpg"_s);
        QVERIFY(QFileInfo(imagesDir() + u"/posters/inception_poster_tr.jpg"_s).size() > 0);
        QVERIFY(QFileInfo(imagesDir() + u"/backdrops/inception_backdrop.jpg"_s).size() > 0);
        // Sizes requested: poster w342, backdrop w1280.
        QCOMPARE(m_server->requestCount(u"/w342/inception_poster_tr.jpg"_s), 1);
        QCOMPARE(m_server->requestCount(u"/w1280/inception_backdrop.jpg"_s), 1);
        // Genres in the interface language, from genreList.
        QCOMPARE(genreNames(u"movies"_s, m.id), (QStringList{u"Aksiyon"_s, u"Bilim-Kurgu"_s, u"Macera"_s}));
        QCOMPARE(m_server->requestCount(u"/genre/movie/list"_s), 1);
        // No library file was created or changed by matching (NFR-08).
        QStringList entries;
        QDirIterator it(fsPath(u"arsiv"_s), QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            entries.append(it.next());
        }
        QCOMPARE(entries.size(), 3); // Filmler, Inception (2010), the file
    }

    // AC 2: series and episode fields; all episodes of a series under one series row (two series groups -> one row).
    void seriesAndEpisodesAreStoredUnderOneSeries()
    {
        build();
        mountArsiv();
        touch(u"arsiv/Diziler/Breaking.Bad.S01E02.720p.mkv"_s);
        touch(u"arsiv/Diziler/Breaking Bad/Season 1/Breaking Bad - S01E01.mkv"_s);
        touch(u"arsiv/Diziler/Breaking Bad/Season 1/Breaking Bad - S01E03.mkv"_s);
        const qint64 folder = addFolder(u"arsiv/Diziler"_s);
        QVERIFY(folder > 0);

        QCOMPARE(count(u"SELECT COUNT(*) FROM series"_s), 1);
        QCOMPARE(count(u"SELECT COUNT(*) FROM episodes"_s), 3);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 3);
        // One TV search per series group, one season request per season and group (never per episode).
        QVERIFY(m_server->requestCount(u"/search/tv"_s) <= 2);
        QVERIFY(requestsWith(u"/tv/1396/season/1"_s, u"tr-TR"_s) <= 2);

        const auto series = MetadataRepository(*m_database, m_clock).seriesByTmdbId(1396);
        QVERIFY(series && *series);
        const SeriesRecord &s = **series;
        QCOMPARE(s.title, u"Breaking Bad"_s);
        QVERIFY(!s.overview.isEmpty());
        QCOMPARE(s.firstAirYear, std::optional<int>(2008));
        QCOMPARE(s.lastAirYear, std::optional<int>(2013));
        QCOMPARE(s.posterFile, u"posters/breaking_bad_poster_tr.jpg"_s);
        QCOMPARE(s.backdropFile, u"backdrops/breaking_bad_backdrop.jpg"_s);
        QCOMPARE(genreNames(u"series"_s, s.id), (QStringList{u"Dram"_s, u"Suç"_s}));
        QCOMPARE(s.metaLanguage, u"tr-TR"_s);

        const auto episodes = MetadataRepository(*m_database, m_clock).episodes(s.id);
        QVERIFY(episodes);
        QCOMPARE(episodes->size(), 3);
        const EpisodeRecord &e2 = episodes->at(1);
        QCOMPARE(e2.season, 1);
        QCOMPARE(e2.episode, 2);
        QCOMPARE(e2.title, u"Kedi Çantada..."_s);
        QVERIFY(!e2.overview.isEmpty());
        QCOMPARE(e2.runtimeMin, std::optional<int>(47));
        QCOMPARE(e2.stillFile, u"stills/breaking_bad_s1e2_still.jpg"_s);
        QVERIFY(QFileInfo(imagesDir() + u"/stills/breaking_bad_s1e2_still.jpg"_s).size() > 0);
        QCOMPARE(m_server->requestCount(u"/w300/breaking_bad_s1e2_still.jpg"_s), 1);
    }

    // T-011 note: an assumed season maps the absolute number with the season list; beyond TMDB's season data the
    // series is matched and the episode row has no metadata.
    void assumedSeasonIsMappedWithTheSeasonList()
    {
        build();
        mountArsiv();
        touch(u"arsiv/Diziler/Breaking Bad/Breaking Bad 4. Bölüm.mkv"_s);  // -> S01E04
        touch(u"arsiv/Diziler/Breaking Bad/Breaking Bad 9. Bölüm.mkv"_s);  // -> S02E02 (no season 2 fixture)
        touch(u"arsiv/Diziler/Breaking Bad/Breaking Bad 99. Bölüm.mkv"_s); // beyond the last episode
        const qint64 folder = addFolder(u"arsiv/Diziler"_s);
        QVERIFY(folder > 0);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 3);
        QCOMPARE(count(u"SELECT COUNT(*) FROM series"_s), 1);

        const auto series = MetadataRepository(*m_database, m_clock).seriesByTmdbId(1396);
        QVERIFY(series && *series);
        const auto episodes = MetadataRepository(*m_database, m_clock).episodes((*series)->id);
        QVERIFY(episodes);
        QCOMPARE(episodes->size(), 3);
        QCOMPARE(episodes->at(0).season, 1);
        QCOMPARE(episodes->at(0).episode, 4);
        QCOMPARE(episodes->at(0).title, u"Kanser Adam"_s);
        QCOMPARE(episodes->at(1).season, 1); // unmapped: parsed numbers, no metadata
        QCOMPARE(episodes->at(1).episode, 99);
        QVERIFY(episodes->at(1).title.isEmpty());
        QCOMPARE(episodes->at(2).season, 2);
        QCOMPARE(episodes->at(2).episode, 2);
        QVERIFY(episodes->at(2).title.isEmpty()); // season 2 is not on the fake server (404)
    }

    // AC 4: TR interface asks tr-TR; a blank TR field takes the en-US value (movie overview, episode overviews).
    void turkishFallsBackToEnglishPerField()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/2001.A.Space.Odyssey.1968.mkv"_s);
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/the.office.us.2x03.mp4"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);

        const auto space = MetadataRepository(*m_database, m_clock).movieByTmdbId(62);
        QVERIFY(space && *space);
        QCOMPARE((*space)->title, u"2001: Bir Uzay Destanı"_s); // TR title present
        // TR overview blank -> en-US.
        QCOMPARE((*space)->overview,
                 u"A mysterious black monolith leads humanity from its earliest days to a voyage towards Jupiter."_s);
        QCOMPARE(requestsWith(u"/movie/62"_s, u"tr-TR"_s), 1);
        QCOMPARE(requestsWith(u"/movie/62"_s, u"en-US"_s), 1);
        // Inception is complete in Turkish: no en-US request for it.
        QCOMPARE(requestsWith(u"/movie/27205"_s, u"en-US"_s), 0);

        const auto office = MetadataRepository(*m_database, m_clock).seriesByTmdbId(2316);
        QVERIFY(office && *office);
        const auto episodes = MetadataRepository(*m_database, m_clock).episodes((*office)->id);
        QVERIFY(episodes && episodes->size() == 1);
        QCOMPARE(episodes->front().title, u"3. Bölüm"_s);                       // TR name present
        QCOMPARE(episodes->front().overview, u"Events deepen in episode 3."_s); // TR overview blank -> en-US
        QCOMPARE(requestsWith(u"/tv/2316/season/2"_s, u"en-US"_s), 1);
        // Every request for these was made in tr-TR first.
        QVERIFY(requestsWith(u"/search/movie"_s, u"tr-TR"_s) >= 2);
        QCOMPARE(requestsWith(u"/search/movie"_s, u"en-US"_s), 0);
    }

    // AC 4 + 5: EN interface asks en-US only; the English poster is preferred.
    void englishInterface()
    {
        m_language = u"en"_s;
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(27205);
        QVERIFY(movie && *movie);
        QCOMPARE((*movie)->title, u"Inception"_s);
        QCOMPARE((*movie)->metaLanguage, u"en-US"_s);
        QCOMPARE((*movie)->posterFile, u"posters/inception_poster_en.jpg"_s);
        for (const auto &request : m_server->requests()) {
            if (request.path.startsWith(u"/tmdb/3/"_s)) {
                QCOMPARE(request.query.queryItemValue(u"language"_s), u"en-US"_s);
            }
        }
    }

    // AC 5: poster preference with the fixtures (TR interface): textless when there is no TR poster, English when
    // there is neither.
    void posterPreferenceOrder()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/The.Matrix.1999.mkv"_s);
        touch(u"arsiv/K/Blade Runner 2049 (2017).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        MetadataRepository metadata(*m_database, m_clock);
        QCOMPARE((*metadata.movieByTmdbId(603))->posterFile, u"posters/the_matrix_poster_null.jpg"_s);
        QCOMPARE((*metadata.movieByTmdbId(335984))->posterFile, u"posters/blade_runner_2049_poster_en.jpg"_s);
    }

    // AC 5: an image on disk is never downloaded again; concurrent fetches share one download; unsafe TMDB paths are
    // refused without a request and never leave images/.
    void imageCacheDownloadsOnce()
    {
        build();
        auto first = m_images->fetch(ImageKind::Poster, u"/abc_poster.jpg"_s);
        auto second = m_images->fetch(ImageKind::Poster, u"/abc_poster.jpg"_s);
        const auto a = awaitResult(first);
        const auto b = awaitResult(second);
        QVERIFY(a && *a && b && *b);
        QCOMPARE(**a, u"posters/abc_poster.jpg"_s);
        QCOMPARE(**b, u"posters/abc_poster.jpg"_s);
        QCOMPARE(imageRequests(), 1);
        const auto again = awaitResult(m_images->fetch(ImageKind::Poster, u"/abc_poster.jpg"_s));
        QVERIFY(again && *again);
        QCOMPARE(imageRequests(), 1);
        // Same TMDB file as another kind: its own folder, its own download.
        const auto still = awaitResult(m_images->fetch(ImageKind::Still, u"/abc_poster.jpg"_s));
        QVERIFY(still && *still);
        QCOMPARE(**still, u"stills/abc_poster.jpg"_s);
        QCOMPARE(m_server->requestCount(u"/w300/abc_poster.jpg"_s), 1);
        // Empty path: nothing to fetch.
        const auto none = awaitResult(m_images->fetch(ImageKind::Backdrop, QString()));
        QVERIFY(none && *none && (*none)->isEmpty());

        for (const QString &bad : {u"/../evil.jpg"_s, u"/a/b.jpg"_s, u"abc.jpg"_s, u"/"_s, u"/.hidden"_s,
                                   u"/x..y.jpg"_s, u"//etc/passwd"_s, u"/a\\b.jpg"_s, u"/é.jpg"_s, u"/a b.jpg"_s}) {
            const auto refused = awaitResult(m_images->fetch(ImageKind::Poster, bad));
            QVERIFY2(refused && !*refused, qPrintable(bad));
            QCOMPARE(refused->error().code, ErrorCode::InvalidArgument);
        }
        QCOMPARE(imageRequests(), 2);
        QVERIFY(!QFileInfo::exists(m_dir->dataFilePath(u"evil.jpg"_s)));
    }

    // AC 6: without a key nothing is requested and files stay pending (title from the file name); keyBecameValid
    // starts the match.
    void withoutKeyFilesStayPendingUntilKeyBecomesValid()
    {
        build(QString());
        QVERIFY(m_keys->isLoaded());
        QVERIFY(!m_keys->hasKey());
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const auto pending = file(folder, u"Inception (2010).mkv"_s);
        QCOMPARE(pending->matchState, MatchState::Pending);
        QCOMPARE(pending->parsedTitle, u"Inception"_s); // what the shelves show with a placeholder poster
        QCOMPARE(m_server->requestCount(), 0);

        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        const auto outcome = awaitResult(m_keys->saveAndTest(kKey));
        QCOMPARE(outcome, std::optional(TmdbKeyProvider::SaveOutcome::Verified));
        QVERIFY(QTest::qWaitFor([&] { return !finished.isEmpty(); }, kWaitMs));
        QVERIFY(settle());
        QCOMPARE(file(folder, u"Inception (2010).mkv"_s)->matchState, MatchState::Matched);
    }

    // AC 6: a network error leaves files pending (never unmatched); scanFinished and the start-up key load retry.
    void networkErrorKeepsPendingAndTriggersRetry()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Breaking.Bad.S01E02.mkv"_s);
        m_server.reset(); // no network: connection refused
        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QVERIFY(!finished.isEmpty());
        QCOMPARE(finished.last().at(0).toBool(), false);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'pending'"_s), 2);
        QCOMPARE(count(u"SELECT COUNT(*) FROM movies"_s), 0);

        // Network back; the next scan's scanFinished retries.
        QVERIFY(startServer(m_port));
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 2);

        // Start-up retry: rows pending again (fresh row), a new service graph with the stored key matches them once
        // the key is loaded, without any scan.
        touch(u"arsiv/K/The.Matrix.1999.mkv"_s);
        m_server.reset();
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(file(folder, u"The.Matrix.1999.mkv"_s)->matchState, MatchState::Pending);
        teardownServices();
        QVERIFY(startServer(m_port));
        build(kKey, false);
        QSignalSpy restarted(m_matches.get(), &MatchService::runFinished);
        m_keys->load(); // what main.cpp does at start-up
        QVERIFY(QTest::qWaitFor([&] { return !restarted.isEmpty(); }, kWaitMs));
        QVERIFY(settle());
        QCOMPARE(file(folder, u"The.Matrix.1999.mkv"_s)->matchState, MatchState::Matched);
    }

    // AC 6: an invalid key (401) also leaves files pending.
    void unauthorizedKeepsPending()
    {
        build();
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(file(folder, u"Inception (2010).mkv"_s)->matchState, MatchState::Pending);
    }

    // AC 7: 429 answers are waited out; no file becomes unmatched because of them.
    void rateLimitNeverMakesFilesUnmatched()
    {
        build();
        m_server->setMode(FakeTmdbServer::Mode::RateLimitTwice);
        mountArsiv();
        createUs003Files();
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        QVERIFY(folder > 0);
        const auto statuses = m_server->requests();
        QCOMPARE(std::ranges::count_if(statuses, [](const auto &r) { return r.status == 429; }), 2);
        for (const auto &[path, id] : kUs003Expected) {
            QCOMPARE(tmdbIdOf(folder, path), qint64(id));
        }
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'unmatched' "
                       u"AND unmatched_reason <> 'parse_failed' AND rel_path NOT LIKE 'Dizi Adı/%'"_s),
                 0);
    }

    // AC 8: after matching, a restarted service layer without network reads texts and images locally: 0 requests.
    void offlineRestartMakesNoRequests()
    {
        build();
        mountArsiv();
        createUs003Files();
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        QVERIFY(folder > 0);

        QStringList images;
        auto query =
            m_database->execute(u"SELECT poster_file FROM movies UNION ALL SELECT backdrop_file FROM movies UNION ALL "
                                u"SELECT poster_file FROM series UNION ALL SELECT backdrop_file FROM series UNION ALL "
                                u"SELECT still_file FROM episodes"_s);
        QVERIFY(query);
        while (query->next()) {
            if (!query->value(0).isNull()) {
                images.append(query->value(0).toString());
            }
        }
        QVERIFY(images.size() >= 15);

        // "Restart" without network: everything rebuilt, the database reopened, a fresh server that counts requests.
        teardownServices();
        m_database.reset();
        auto reopened = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(reopened);
        m_database = std::move(*reopened);
        QVERIFY(startServer());
        build(); // key loaded -> start-up run (nothing pending)
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(m_server->requestCount(), 0);

        for (const QString &image : std::as_const(images)) {
            QVERIFY2(QFileInfo(imagesDir() + u"/"_s + image).size() > 0, qPrintable(image));
        }
        const auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(27205);
        QVERIFY(movie && *movie);
        QCOMPARE((*movie)->title, u"Başlangıç"_s);
        for (const auto &[path, id] : kUs003Expected) {
            QCOMPARE(tmdbIdOf(folder, path), qint64(id));
        }
    }

    // AC 9: a second scan sends nothing for files already matched; manual matches are never touched.
    void secondScanAndManualMatches()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Breaking.Bad.S01E02.mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 2);

        // A manual unmatched decision and a manual "pending" row: automatic matching must leave both alone.
        MediaFileRepository files(*m_database, m_clock);
        const auto inception = file(folder, u"Inception (2010).mkv"_s);
        QVERIFY(files.setMatch(inception->id, MatchUpdate{.state = MatchState::Unmatched,
                                                          .reason = UnmatchedReason::Ambiguous,
                                                          .movieId = std::nullopt,
                                                          .episodeId = std::nullopt,
                                                          .manual = true}));
        touch(u"arsiv/K/The.Matrix.1999.mkv"_s);
        touch(u"arsiv/K/Dark/Season 2/Dark - S02E05.mkv"_s);
        m_scans->rescanAll();
        QVERIFY(settle());
        const auto dark = file(folder, u"Dark/Season 2/Dark - S02E05.mkv"_s);
        QVERIFY(dark);
        QCOMPARE(dark->matchState, MatchState::Matched);
        // Manual pending row: never sent.
        QVERIFY(files.setMatch(dark->id, MatchUpdate{.state = MatchState::Pending,
                                                     .reason = UnmatchedReason::None,
                                                     .movieId = std::nullopt,
                                                     .episodeId = std::nullopt,
                                                     .manual = true}));

        m_server->clearRequests();
        touch(u"arsiv/K/Severance (2022)/S01/Severance.S01E01.mkv"_s);
        m_scans->rescanAll();
        QVERIFY(settle());
        // Only the new file was looked up.
        for (const auto &request : m_server->requests()) {
            const QString query = request.query.queryItemValue(u"query"_s);
            QVERIFY2(query.isEmpty() || query == u"Severance"_s, qPrintable(query));
            QVERIFY2(!request.path.contains(u"/movie/"_s) && !request.path.contains(u"/tv/1396"_s) &&
                         !request.path.contains(u"/tv/70523"_s),
                     qPrintable(request.path));
        }
        QVERIFY(m_server->requestCount(u"/search/tv"_s) == 1);

        const auto manual = file(folder, u"Inception (2010).mkv"_s);
        QVERIFY(manual->manualMatch);
        QCOMPARE(manual->matchState, MatchState::Unmatched);
        QCOMPARE(manual->unmatchedReason, UnmatchedReason::Ambiguous);
        const auto manualPending = file(folder, u"Dark/Season 2/Dark - S02E05.mkv"_s);
        QVERIFY(manualPending->manualMatch);
        QCOMPARE(manualPending->matchState, MatchState::Pending);
        // A run with nothing to do sends nothing.
        m_server->clearRequests();
        QVERIFY(runAndWait());
        QCOMPARE(m_server->requestCount(), 0);
    }

    // T-051 end to end: the fake TMDB has a single "Ultra" (2008, id 990001). Before T-051 "Ultra 4K (2019)" parsed
    // without its year and was bound to that film; once the folder's parser_version is behind, the next scan parses the
    // unchanged file again (year 2019), the row goes back to pending and the year rule (±0) leaves it unmatched /
    // no_result: the wrong film leaves the shelf.
    void outdatedParseIsRematchedWithTheKeptYear()
    {
        build();
        mountArsiv();
        const QString relPath = u"Ultra 4K (2019)/Ultra 4K (2019).mkv"_s;
        touch(u"arsiv/K/"_s + relPath);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        auto row = file(folder, relPath);
        QVERIFY(row);
        QCOMPARE(row->parsedYear, std::optional<int>(2019));
        QCOMPARE(row->matchState, MatchState::Unmatched);
        QCOMPARE(row->unmatchedReason, UnmatchedReason::NoResult);

        // The state a schema v2 library had: parsed without the year, matched to the only "Ultra"; 0003 sets
        // parser_version 0.
        QVERIFY(m_database->execute(u"UPDATE media_files SET parsed_year = NULL, match_state = 'pending', "
                                    u"unmatched_reason = NULL WHERE id = %1"_s.arg(row->id)));
        QVERIFY(runAndWait());
        QCOMPARE(tmdbIdOf(folder, relPath), 990001);
        QVERIFY(m_database->execute(u"UPDATE library_folders SET parser_version = 0"_s));
        LibraryQueries queries(*m_database);
        auto shelf = queries.recentlyAdded(20);
        QVERIFY(shelf);
        QCOMPARE(shelf->size(), 1);
        QCOMPARE(shelf->first().title, u"Ultra"_s);
        QCOMPARE(shelf->first().year, std::optional<int>(2008));
        const qint64 addedAt = row->addedAt;

        m_server->clearRequests();
        m_clock.advance(3600);
        QSignalSpy finished(m_scans.get(), &ScanService::scanFinished);
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(1).toInt(), 0); // parsed again, not added
        row = file(folder, relPath);
        QCOMPARE(row->parsedTitle, u"Ultra"_s);
        QCOMPARE(row->parsedYear, std::optional<int>(2019));
        QCOMPARE(row->matchState, MatchState::Unmatched);
        QCOMPARE(row->unmatchedReason, UnmatchedReason::NoResult);
        QCOMPARE(row->movieId, std::nullopt);
        QCOMPARE(row->addedAt, addedAt);
        QCOMPARE(tmdbIdOf(folder, relPath), 0);
        // Searched again, with the year.
        const auto searches = m_server->requests();
        QVERIFY(std::ranges::any_of(searches, [](const FakeTmdbServer::RecordedRequest &r) {
            return r.path.endsWith(u"/search/movie"_s) && r.query.queryItemValue(u"query"_s) == u"Ultra"_s &&
                   r.query.queryItemValue(u"year"_s) == u"2019"_s;
        }));
        shelf = queries.recentlyAdded(20);
        QVERIFY(shelf);
        QVERIFY(shelf->isEmpty());
        QCOMPARE(count(u"SELECT parser_version FROM library_folders"_s), kMediaNameParserVersion);
    }

    // US-004 ambiguity: two strong candidates and no year -> unmatched / ambiguous (asked, not guessed).
    void ambiguousSeriesIsUnmatched()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/The Office/Season 2/The Office - S02E01.mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const auto row = file(folder, u"The Office/Season 2/The Office - S02E01.mkv"_s);
        QCOMPARE(row->matchState, MatchState::Unmatched);
        QCOMPARE(row->unmatchedReason, UnmatchedReason::Ambiguous);
        QCOMPARE(count(u"SELECT COUNT(*) FROM series"_s), 0);
    }

    // T-053: no result for the file's own title -> without the edition, then the folder's name.
    void otherTitlesAreTriedWithoutAResult()
    {
        build();
        mountArsiv();
        const QString edition = u"The.Matrix.Extended.1999.1080p.mkv"_s;
        const QString folderName = u"Inception (2010)/Incption.2010.mkv"_s;
        const QString nothing = u"Nothing Like It (2010)/Nothing.Extended.2010.mkv"_s;
        for (const QString &path : {edition, folderName, nothing}) {
            touch(u"arsiv/K/"_s + path);
        }
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(tmdbIdOf(folder, edition), 603);
        QCOMPARE(tmdbIdOf(folder, folderName), 27205);
        QCOMPARE(file(folder, nothing)->unmatchedReason, UnmatchedReason::NoResult);
    }

    // T-053: a series without a year joins the same-named one the library has, also when its folder comes first.
    void yearlessSeriesJoinsTheKnownOne()
    {
        build();
        mountArsiv();
        const QString yearless = u"A/The Office - Season 2/The Office - S02E03.mkv"_s;
        const QString dated = u"The Office - 2005/Season 2/The Office - S02E03.mkv"_s;
        touch(u"arsiv/K/"_s + yearless);
        touch(u"arsiv/K/"_s + dated);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(tmdbIdOf(folder, dated), 2316);
        QCOMPARE(tmdbIdOf(folder, yearless), 2316);
        QCOMPARE(file(folder, yearless)->episodeId, file(folder, dated)->episodeId);
        QCOMPARE(count(u"SELECT COUNT(*) FROM series"_s), 1);
    }

    // T-030 (US-020): a movie bound by hand keeps its playback state, survives rescans and runs, and can be changed
    // again; a movie without files leaves the library.
    void manualMovie()
    {
        build();
        mountArsiv();
        const QString path = u"Yanlis.Ad.2001.mkv"_s;
        touch(u"arsiv/K/"_s + path);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const qint64 id = file(folder, path)->id;
        QCOMPARE(file(folder, path)->matchState, MatchState::Unmatched);
        QVERIFY(m_database->execute(
            u"INSERT INTO playback_state (file_id, position_s, duration_s, watched) VALUES (%1, 754, 3000, 0)"_s.arg(
                id)));

        const auto first = applyByHand(id, false, 603);
        QVERIFY2(first.has_value(), first ? "" : qPrintable(describe(first.error())));
        auto row = file(folder, path);
        QCOMPARE(row->matchState, MatchState::Matched);
        QCOMPARE(row->manualMatch, true);
        QCOMPARE(row->movieId, std::optional<qint64>(*first));
        QCOMPARE(tmdbIdOf(folder, path), 603);
        QVERIFY(count(u"SELECT COUNT(*) FROM movies WHERE poster_file <> ''"_s) == 1);

        // Rescan of a changed file, then another run.
        QFile changed(fsPath(u"arsiv/K/"_s + path));
        QVERIFY(changed.resize(9));
        m_scans->rescanAll();
        QVERIFY(settle());
        QVERIFY(runAndWait());
        row = file(folder, path);
        QCOMPARE(row->sizeBytes, std::optional<qint64>(9));
        QCOMPARE(row->manualMatch, true);
        QCOMPARE(tmdbIdOf(folder, path), 603);

        QVERIFY(applyByHand(id, false, 27205).has_value());
        QCOMPARE(tmdbIdOf(folder, path), 27205);
        QCOMPARE(count(u"SELECT COUNT(*) FROM movies"_s), 1);
        QCOMPARE(count(u"SELECT position_s FROM playback_state WHERE file_id = %1"_s.arg(id)), 754);
    }

    // T-030: a show is applied to the whole series group and to nothing else; a new episode of the group follows it.
    void manualSeriesGroup()
    {
        build();
        mountArsiv();
        const QString one = u"Yanlis Dizi/Season 1/Yanlis Dizi - S01E01.mkv"_s;
        const QString two = u"Yanlis Dizi/Season 1/Yanlis Dizi - S01E02.mkv"_s;
        const QString later = u"Yanlis Dizi/Season 1/Yanlis Dizi - S01E03.mkv"_s;
        const QString other = u"Kopya/Yanlis Dizi/Season 1/Yanlis Dizi - S01E01.mkv"_s;
        for (const QString &path : {one, two, other}) {
            touch(u"arsiv/K/"_s + path);
        }
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const qint64 id = file(folder, two)->id;
        QCOMPARE(m_matches->filesToFix(id, true).size(), 2);

        const auto series = applyByHand(id, true, 1396);
        QVERIFY2(series.has_value(), series ? "" : qPrintable(describe(series.error())));
        for (const QString &path : {one, two}) {
            QCOMPARE(tmdbIdOf(folder, path), 1396);
            QVERIFY(file(folder, path)->manualMatch);
        }
        QVERIFY(file(folder, one)->episodeId != file(folder, two)->episodeId);
        QCOMPARE(count(u"SELECT COUNT(*) FROM episodes WHERE title <> ''"_s), 2);
        QCOMPARE(file(folder, other)->matchState, MatchState::Unmatched);
        QCOMPARE(m_matches->fileToFix(*series, true), file(folder, one)->id);

        m_server->clearRequests();
        touch(u"arsiv/K/"_s + later);
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(tmdbIdOf(folder, later), 1396);
        QCOMPARE(m_server->requestCount(u"/search/tv"_s), 0);
    }

    // T-030: an error or "Cancel" leaves the files as they are.
    void manualMatchFailsOrIsCancelled()
    {
        build();
        mountArsiv();
        const QString path = u"Yanlis Dizi/Season 1/Yanlis Dizi - S01E01.mkv"_s;
        touch(u"arsiv/K/"_s + path);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const auto before = file(folder, path);

        bool answered = false;
        QVERIFY(m_matches->applyManualMatch(before->id, true, 1396, [&answered](const auto &) { answered = true; }));
        QVERIFY(!m_matches->applyManualMatch(before->id, true, 1396, [](const auto &) {})); // one at a time
        QVERIFY(QTest::qWaitFor([this] { return m_server->requestCount(u"/tv/1396"_s) > 0; }, kWaitMs));
        m_matches->cancelManualMatch();
        QTest::qWait(500);
        QVERIFY(!answered);
        QCOMPARE(file(folder, path), before);
        QCOMPARE(count(u"SELECT COUNT(*) FROM series"_s), 0);

        m_server.reset();
        const auto offline = applyByHand(before->id, true, 1396);
        QVERIFY(!offline.has_value());
        QCOMPARE(offline.error().code, ErrorCode::Offline);
        QCOMPARE(file(folder, path), before);
    }

    // AC 10: matchState {running, done, total}; the main thread keeps running during a run.
    void progressIsPublished()
    {
        build();
        mountArsiv();
        createUs003Files();
        QList<MatchProgress> states;
        connect(m_matches.get(), &MatchService::matchStateChanged, this,
                [this, &states] { states.append(m_matches->matchState()); });
        int ticks = 0;
        QTimer ticker;
        connect(&ticker, &QTimer::timeout, this, [&ticks] { ++ticks; });
        ticker.start(5);
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        ticker.stop();
        QVERIFY(folder > 0);

        QVERIFY(states.size() >= 3);
        QCOMPARE(states.front().running, true);
        QCOMPARE(states.front().done, 0);
        QCOMPARE(states.front().total, 9); // 8 table rows + the series with no fixture record (not the unparsable file)
        int previous = 0;
        for (const MatchProgress &state : std::as_const(states)) {
            QVERIFY(state.done >= previous);
            QVERIFY(state.done <= state.total);
            previous = state.done;
        }
        QCOMPARE(states.back(), (MatchProgress{.running = false, .done = 9, .total = 9}));
        QVERIFY(ticks > 3);
    }
};

QTEST_MAIN(TestMatchService)
#include "tst_match_service.moc"
