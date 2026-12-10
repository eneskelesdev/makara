// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-015): MatchService + ImageCache acceptance checks beyond tst_match_service, against the fake TMDB server (a
// copy of its fixtures with a few extra records) and a scripted image server (never the real TMDB):
// - AC 3 strict: the US-003 "Dizi Adı/Sezon 1/Bölüm 04.mkv" row binds to a TMDB record when TMDB has one.
// - AC 4: title -> en-US -> original title chain (TR and EN interfaces), end to end.
// - AC 5: TMDB default poster when there is no image list; unsafe TMDB image paths never leave images/.
// - AC 6: ServerError / timeout / image server failures keep files pending; image 404 does not.
// - AC 8 / NFR-08: the library tree is byte-for-byte unchanged by matching; images only below <data>/images.
// - Secrets never logged; extras never sent; a trigger during a run queues one more run.
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "FutureWait.h"
#include "InMemorySecretStore.h"
#include "LogCapture.h"
#include "ScriptedHttpServer.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "net/HttpClient.h"
#include "net/ImageCache.h"
#include "net/TmdbClient.h"
#include "platform/FileSystemProbe.h"
#include "repositories/MediaFileRepository.h"
#include "repositories/MetadataRepository.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

const QString kArsiv = u"0B7E2C41-5A6D-4F18-9C3B-71D2E4A8F650"_s;
const QString kKey = u"test-key-0000"_s;
constexpr int kWaitMs = 30'000;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

bool copyTree(const QString &from, const QString &to)
{
    QDir().mkpath(to);
    QDirIterator it(from, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString source = it.next();
        const QString target = to + u'/' + QDir(from).relativeFilePath(source);
        if (it.fileInfo().isDir()) {
            QDir().mkpath(target);
        } else if (!QFile::copy(source, target)) {
            return false;
        }
    }
    return true;
}

bool writeJson(const QString &path, const QJsonObject &object)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(object).toJson()) > 0;
}

QJsonObject searchPage(const QJsonArray &results)
{
    return QJsonObject{{u"page"_s, 1},
                       {u"results"_s, results},
                       {u"total_pages"_s, 1},
                       {u"total_results"_s, static_cast<int>(results.size())}};
}

QJsonObject route(const QString &path, const QJsonObject &query, const QString &file)
{
    return QJsonObject{{u"path"_s, path}, {u"query"_s, query}, {u"file"_s, file}};
}

// Name + size + modification time + content hash of every entry below `root` (hidden ones included).
QStringList snapshot(const QString &root)
{
    QStringList entries;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QFileInfo info = it.fileInfo();
        QString line = QDir(root).relativeFilePath(path) + u'|' + QString::number(info.size()) + u'|' +
                       QString::number(info.lastModified().toMSecsSinceEpoch());
        if (info.isFile()) {
            QFile file(path);
            if (file.open(QIODevice::ReadOnly)) {
                line += u'|' + QString::fromLatin1(
                                   QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256).toHex());
            }
        }
        entries.append(line);
    }
    entries.sort();
    return entries;
}

} // namespace

class TestMatchServiceQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<QTemporaryDir> m_fixtures;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FakeTmdbServer> m_server;
    std::unique_ptr<ScriptedHttpServer> m_imageServer; // optional: replaces the fake server's image host
    QString m_language = u"tr"_s;
    std::chrono::milliseconds m_timeout = 3s;

    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb;
    std::unique_ptr<SecretStore> m_store;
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

    // The fixtures of the fake server plus QA records:
    // - TV 990001 "Dizi Adı" (season 1, 6 episodes; no image lists: TMDB's default poster).
    // - Movie 990002 "Isimsiz Film" (2011): blank TR title + overview, blank EN title, EN overview -> original title.
    // - Movie 990003 "Kacak Yol" (2012): unsafe poster / backdrop paths.
    QString makeFixtures()
    {
        m_fixtures = std::make_unique<QTemporaryDir>();
        const QString dir = m_fixtures->path();
        if (!copyTree(FakeTmdbServer::defaultFixturesDir(), dir)) {
            return {};
        }
        QFile routesFile(dir + u"/routes.json"_s);
        if (!routesFile.open(QIODevice::ReadOnly)) {
            return {};
        }
        QJsonObject routes = QJsonDocument::fromJson(routesFile.readAll()).object();
        routesFile.close();
        QJsonArray list = routes.value(u"routes"_s).toArray();

        for (const QString &tag : {u"tr-TR"_s, u"en-US"_s}) {
            const QJsonObject lang{{u"language"_s, tag}};
            // Dizi Adı
            writeJson(dir + u"/qa_search_tv_dizi_adi."_s + tag + u".json"_s,
                      searchPage({QJsonObject{{u"id"_s, 990001},
                                              {u"name"_s, u"Dizi Adı"_s},
                                              {u"original_name"_s, u"Dizi Adı"_s},
                                              {u"first_air_date"_s, u"2015-03-01"_s},
                                              {u"origin_country"_s, QJsonArray{u"TR"_s}}}}));
            list.append(route(u"/search/tv"_s, QJsonObject{{u"query"_s, u"Dizi Adı"_s}, {u"language"_s, tag}},
                              u"qa_search_tv_dizi_adi."_s + tag + u".json"_s));
            writeJson(
                dir + u"/qa_tv_990001."_s + tag + u".json"_s,
                QJsonObject{{u"id"_s, 990001},
                            {u"name"_s, u"Dizi Adı"_s},
                            {u"original_name"_s, u"Dizi Adı"_s},
                            {u"overview"_s, u"Bir QA dizisi."_s},
                            {u"first_air_date"_s, u"2015-03-01"_s},
                            {u"last_air_date"_s, u"2016-06-01"_s},
                            {u"poster_path"_s, u"/dizi_adi_poster_default.jpg"_s},
                            {u"backdrop_path"_s, u"/dizi_adi_backdrop_default.jpg"_s},
                            {u"genres"_s, QJsonArray{QJsonObject{{u"id"_s, 18}, {u"name"_s, u"Dram"_s}}}},
                            {u"seasons"_s, QJsonArray{QJsonObject{
                                               {u"id"_s, 99000101}, {u"season_number"_s, 1}, {u"episode_count"_s, 6}}}},
                            {u"images"_s, QJsonObject{{u"posters"_s, QJsonArray{}}, {u"backdrops"_s, QJsonArray{}}}}});
            list.append(route(u"/tv/990001"_s, lang, u"qa_tv_990001."_s + tag + u".json"_s));
            QJsonArray episodes;
            for (int n = 1; n <= 6; ++n) {
                episodes.append(QJsonObject{{u"id"_s, 990001000 + n},
                                            {u"season_number"_s, 1},
                                            {u"episode_number"_s, n},
                                            {u"name"_s, u"Bölüm Adı %1"_s.arg(n)},
                                            {u"overview"_s, u"Özet %1"_s.arg(n)},
                                            {u"runtime"_s, 40 + n},
                                            {u"still_path"_s, u"/dizi_adi_s1e%1_still.jpg"_s.arg(n)}});
            }
            writeJson(dir + u"/qa_tv_990001_season_1."_s + tag + u".json"_s,
                      QJsonObject{{u"id"_s, 99000101}, {u"season_number"_s, 1}, {u"episodes"_s, episodes}});
            list.append(route(u"/tv/990001/season/1"_s, lang, u"qa_tv_990001_season_1."_s + tag + u".json"_s));

            // Isimsiz Film: no title in either language; overview only in English.
            writeJson(dir + u"/qa_search_movie_isimsiz."_s + tag + u".json"_s,
                      searchPage({QJsonObject{{u"id"_s, 990002},
                                              {u"title"_s, u"Isimsiz Film"_s},
                                              {u"original_title"_s, u"Isimsiz Film"_s},
                                              {u"release_date"_s, u"2011-05-05"_s}}}));
            list.append(route(u"/search/movie"_s, QJsonObject{{u"query"_s, u"Isimsiz Film"_s}, {u"language"_s, tag}},
                              u"qa_search_movie_isimsiz."_s + tag + u".json"_s));
            writeJson(
                dir + u"/qa_movie_990002."_s + tag + u".json"_s,
                QJsonObject{{u"id"_s, 990002},
                            {u"title"_s, u""_s},
                            {u"original_title"_s, u"Orijinal Ad"_s},
                            {u"overview"_s, tag == u"en-US"_s ? u"English overview only."_s : u""_s},
                            {u"release_date"_s, u"2011-05-05"_s},
                            {u"runtime"_s, 90},
                            {u"vote_average"_s, 6.5},
                            {u"vote_count"_s, 10},
                            {u"poster_path"_s, u"/isimsiz_poster_default.jpg"_s},
                            {u"backdrop_path"_s, u""_s},
                            {u"genres"_s, QJsonArray{}},
                            {u"images"_s, QJsonObject{{u"posters"_s, QJsonArray{}}, {u"backdrops"_s, QJsonArray{}}}}});
            list.append(route(u"/movie/990002"_s, lang, u"qa_movie_990002."_s + tag + u".json"_s));

            // Kacak Yol: hostile image paths.
            writeJson(dir + u"/qa_search_movie_kacak."_s + tag + u".json"_s,
                      searchPage({QJsonObject{{u"id"_s, 990003},
                                              {u"title"_s, u"Kacak Yol"_s},
                                              {u"original_title"_s, u"Kacak Yol"_s},
                                              {u"release_date"_s, u"2012-01-01"_s}}}));
            list.append(route(u"/search/movie"_s, QJsonObject{{u"query"_s, u"Kacak Yol"_s}, {u"language"_s, tag}},
                              u"qa_search_movie_kacak."_s + tag + u".json"_s));
            writeJson(dir + u"/qa_movie_990003."_s + tag + u".json"_s,
                      QJsonObject{
                          {u"id"_s, 990003},
                          {u"title"_s, u"Kaçak Yol"_s},
                          {u"original_title"_s, u"Kacak Yol"_s},
                          {u"overview"_s, u"Özet."_s},
                          {u"release_date"_s, u"2012-01-01"_s},
                          {u"poster_path"_s, u"/../../../escape_poster.jpg"_s},
                          {u"backdrop_path"_s, u"/x/../../escape_backdrop.jpg"_s},
                          {u"genres"_s, QJsonArray{}},
                          {u"images"_s,
                           QJsonObject{{u"posters"_s,
                                        QJsonArray{QJsonObject{{u"iso_639_1"_s, u"tr"_s},
                                                               {u"file_path"_s, u"/../../../escape_poster.jpg"_s}}}},
                                       {u"backdrops"_s, QJsonArray{QJsonObject{
                                                            {u"iso_639_1"_s, QJsonValue::Null},
                                                            {u"file_path"_s, u"/x/../../escape_backdrop.jpg"_s}}}}}}});
            list.append(route(u"/movie/990003"_s, lang, u"qa_movie_990003."_s + tag + u".json"_s));
        }
        routes.insert(u"routes"_s, list);
        if (!writeJson(dir + u"/routes.json"_s, routes)) {
            return {};
        }
        return dir;
    }

    bool startServer()
    {
        const QString fixtures = makeFixtures();
        if (fixtures.isEmpty()) {
            return false;
        }
        m_server = std::make_unique<FakeTmdbServer>(fixtures);
        return m_server->listen(0);
    }

    void build(bool load = true)
    {
        m_folders = std::make_unique<FolderService>(*m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
                                                    FolderService::Options{});
        m_scans = std::make_unique<ScanService>(*m_database, *m_folders, m_clock, ScanService::Options{});
        m_network = std::make_unique<QNetworkAccessManager>();
        HttpClient::Options options;
        options.timeout = m_timeout;
        options.backoffBase = 20ms;
        options.retryAfterUnit = 20ms;
        options.maxRetryDelay = 200ms;
        m_http = std::make_unique<HttpClient>(*m_network, options);
        const QUrl imageBase = m_imageServer ? QUrl(QString::fromLatin1(m_imageServer->base()) + u"/tmdb-img/"_s)
                                             : m_server->imageBaseUrl();
        m_tmdb = std::make_unique<TmdbClient>(
            *m_http, TmdbClient::Endpoints{.apiBase = m_server->apiBaseUrl(), .imageBase = imageBase});
        auto store = std::make_unique<InMemorySecretStore>();
        store->setValues({{SecretStore::kTmdbApiKey.toString(), kKey}});
        m_store = std::move(store);
        m_keys = std::make_unique<TmdbKeyProvider>(*m_store, *m_tmdb, QString());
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
        m_store.reset();
        m_tmdb.reset();
        m_http.reset();
        m_network.reset();
        m_scans.reset();
        m_folders.reset();
    }

    void mountArsiv() { m_volumes->mount(FakeVolumeSource::volume(kArsiv, fsPath(u"arsiv"_s), u"ARSIV"_s, u"/"_s)); }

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

    std::optional<MediaFileRecord> file(qint64 folderId, const QString &relPath) const
    {
        auto found = MediaFileRepository(*m_database, m_clock).findByPath(folderId, relPath);
        return found ? *found : std::nullopt;
    }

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

    qsizetype apiRequests() const
    {
        return std::ranges::count_if(m_server->requests(), [](const FakeTmdbServer::RecordedRequest &r) {
            return r.path.startsWith(u"/tmdb/3/"_s);
        });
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
        m_timeout = 3s;
        QVERIFY(startServer());
    }

    void cleanup()
    {
        teardownServices();
        m_imageServer.reset();
        m_server.reset();
        m_fixtures.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 3 strict reading: the US-003 table row "Dizi Adı/Sezon 1/Bölüm 04.mkv" (Turkish folder words) is bound to
    // the TMDB record of "Dizi Adı" when TMDB has one, as S01E04 with its metadata; series poster from TMDB's default
    // (no image lists, AC 5 last step).
    void turkishLayoutRowBindsToTmdbRecord()
    {
        build();
        mountArsiv();
        touch(u"arsiv/Kutuphane/Dizi Adı/Sezon 1/Bölüm 04.mkv"_s);
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        QVERIFY(folder > 0);
        const auto row = file(folder, u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s);
        QVERIFY(row);
        QCOMPARE(row->matchState, MatchState::Matched);
        QCOMPARE(tmdbIdOf(folder, u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s), qint64(990001));
        QVERIFY(row->episodeId);

        const auto series = MetadataRepository(*m_database, m_clock).seriesByTmdbId(990001);
        QVERIFY(series && *series);
        QCOMPARE((*series)->title, u"Dizi Adı"_s);
        QCOMPARE((*series)->firstAirYear, std::optional<int>(2015));
        QCOMPARE((*series)->lastAirYear, std::optional<int>(2016));
        QCOMPARE((*series)->posterFile, u"posters/dizi_adi_poster_default.jpg"_s);
        QCOMPARE((*series)->backdropFile, u"backdrops/dizi_adi_backdrop_default.jpg"_s);
        const auto episodes = MetadataRepository(*m_database, m_clock).episodes((*series)->id);
        QVERIFY(episodes && episodes->size() == 1);
        QCOMPARE(episodes->front().season, 1);
        QCOMPARE(episodes->front().episode, 4);
        QCOMPARE(episodes->front().title, u"Bölüm Adı 4"_s);
        QCOMPARE(episodes->front().runtimeMin, std::optional<int>(44));
        QCOMPARE(episodes->front().stillFile, u"stills/dizi_adi_s1e4_still.jpg"_s);
        QVERIFY(QFileInfo(imagesDir() + u"/stills/dizi_adi_s1e4_still.jpg"_s).size() > 0);
        QCOMPARE(m_server->requestCount(u"/search/tv"_s), 1);
        QCOMPARE(m_server->requestCount(u"/tv/990001/season/1"_s), 1);
    }

    // AC 4: TR blank title -> EN blank title -> original title; blank TR overview -> EN overview. EN interface: blank
    // EN title -> original title.
    void titleFallsBackToOriginalTitle()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Isimsiz Film (2011).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(file(folder, u"Isimsiz Film (2011).mkv"_s)->matchState, MatchState::Matched);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(990002);
        QVERIFY(movie && *movie);
        QCOMPARE((*movie)->title, u"Orijinal Ad"_s);
        QCOMPARE((*movie)->overview, u"English overview only."_s);
        // Default poster (no image list), no backdrop at all.
        QCOMPARE((*movie)->posterFile, u"posters/isimsiz_poster_default.jpg"_s);
        QVERIFY((*movie)->backdropFile.isEmpty());
    }

    void englishTitleFallsBackToOriginalTitle()
    {
        m_language = u"en"_s;
        build();
        mountArsiv();
        touch(u"arsiv/K/Isimsiz Film (2011).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(990002);
        QVERIFY(movie && *movie);
        QCOMPARE((*movie)->title, u"Orijinal Ad"_s);
        QCOMPARE((*movie)->metaLanguage, u"en-US"_s);
        for (const auto &request : m_server->requests()) {
            if (request.path.startsWith(u"/tmdb/3/"_s)) {
                QCOMPARE(request.query.queryItemValue(u"language"_s), u"en-US"_s);
            }
        }
    }

    // AC 5 + T-013 review: hostile TMDB image paths are refused without a request and nothing is written outside
    // images/; the movie is still matched (placeholder poster).
    void unsafeImagePathsNeverLeaveImagesDir()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Kacak Yol (2012).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(file(folder, u"Kacak Yol (2012).mkv"_s)->matchState, MatchState::Matched);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(990003);
        QVERIFY(movie && *movie);
        QVERIFY((*movie)->posterFile.isEmpty());
        QVERIFY((*movie)->backdropFile.isEmpty());
        for (const auto &request : m_server->requests()) {
            QVERIFY2(!request.path.contains(u"escape"_s), qPrintable(request.path));
        }
        QDirIterator it(m_dir->path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QVERIFY2(!it.next().contains(u"escape"_s), qPrintable(it.filePath()));
        }
    }

    // Image server answers 404: the record is stored without that image (placeholder), the file is matched.
    void imageNotFoundStillMatches()
    {
        m_imageServer = std::make_unique<ScriptedHttpServer>();
        QVERIFY(m_imageServer->listen());
        m_imageServer->setHandler([](const ScriptedHttpServer::Request &, int) {
            return ScriptedHttpServer::Response{.status = 404, .body = "not found"};
        });
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(file(folder, u"Inception (2010).mkv"_s)->matchState, MatchState::Matched);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(27205);
        QVERIFY(movie && *movie);
        QVERIFY((*movie)->posterFile.isEmpty());
        QVERIFY((*movie)->backdropFile.isEmpty());
        QCOMPARE(m_imageServer->requestCount(), 2);
        // No image request ever carries the API key.
        for (const auto &request : m_imageServer->requests()) {
            QVERIFY(!request.target.contains("api_key"));
            QVERIFY(request.header("Authorization").isEmpty());
        }
    }

    // AC 6: image server failures that are network problems (500, dropped connection) keep the file pending; when
    // the image host is back, the next trigger matches it with its images.
    void imageServerFailureKeepsPending_data()
    {
        QTest::addColumn<int>("action");
        QTest::newRow("500") << 0;
        QTest::newRow("connection dropped") << 1;
    }

    void imageServerFailureKeepsPending()
    {
        QFETCH(int, action);
        m_imageServer = std::make_unique<ScriptedHttpServer>();
        QVERIFY(m_imageServer->listen());
        bool broken = true;
        m_imageServer->setHandler([&broken, action](const ScriptedHttpServer::Request &, int) {
            if (!broken) {
                return ScriptedHttpServer::Response{.status = 200, .body = QByteArray(64, 'x')};
            }
            if (action == 0) {
                return ScriptedHttpServer::Response{.status = 500, .body = "boom"};
            }
            return ScriptedHttpServer::Response{.action = ScriptedHttpServer::Response::Action::Close};
        });
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(file(folder, u"Inception (2010).mkv"_s)->matchState, MatchState::Pending);
        QCOMPARE(count(u"SELECT COUNT(*) FROM movies"_s), 0);

        broken = false;
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(file(folder, u"Inception (2010).mkv"_s)->matchState, MatchState::Matched);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(27205);
        QVERIFY(movie && *movie);
        QCOMPARE((*movie)->posterFile, u"posters/inception_poster_tr.jpg"_s);
        QVERIFY(QFileInfo(imagesDir() + u"/posters/inception_poster_tr.jpg"_s).size() > 0);
    }

    // AC 6: TMDB 500 and timeouts keep files pending (never unmatched).
    void serverErrorAndTimeoutKeepPending_data()
    {
        QTest::addColumn<FakeTmdbServer::Mode>("mode");
        QTest::newRow("500") << FakeTmdbServer::Mode::ServerError;
        QTest::newRow("timeout") << FakeTmdbServer::Mode::Slow;
    }

    void serverErrorAndTimeoutKeepPending()
    {
        QFETCH(FakeTmdbServer::Mode, mode);
        m_timeout = 300ms;
        build();
        m_server->setSlowDelay(2s);
        m_server->setMode(mode);
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Breaking.Bad.S01E02.mkv"_s);
        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QVERIFY(!finished.isEmpty());
        QCOMPARE(finished.last().at(0).toBool(), false);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'pending'"_s), 2);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'unmatched'"_s), 0);
    }

    // No search result is a decision (unmatched / no_result), not a network problem.
    void noResultIsUnmatched()
    {
        build();
        m_server->setMode(FakeTmdbServer::Mode::Empty);
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        const auto row = file(folder, u"Inception (2010).mkv"_s);
        QCOMPARE(row->matchState, MatchState::Unmatched);
        QCOMPARE(row->unmatchedReason, UnmatchedReason::NoResult);
    }

    // NFR-08: matching (US-003 examples + QA records) leaves the library tree byte-for-byte unchanged; every image
    // is below <data>/images/{posters,backdrops,stills}.
    void libraryTreeIsNeverWritten()
    {
        build();
        mountArsiv();
        const QStringList paths = {
            u"Filmler/Inception (2010)/Inception (2010).mkv"_s,
            u"The.Matrix.1999.1080p.BluRay.x264.mkv"_s,
            u"Blade Runner 2049 (2017) [2160p].mkv"_s,
            u"2001.A.Space.Odyssey.1968.mkv"_s,
            u"Breaking.Bad.S01E02.720p.mkv"_s,
            u"Dark/Season 2/Dark - S02E05 - Lost and Found.mkv"_s,
            u"the.office.us.2x03.mp4"_s,
            u"Severance (2022)/S01/Severance.S01E01.mkv"_s,
            u"Dizi Adı/Sezon 1/Bölüm 04.mkv"_s,
            u"rastgele_video_final2.mp4"_s,
        };
        for (const QString &path : paths) {
            touch(u"arsiv/Kutuphane/"_s + path);
        }
        const QStringList before = snapshot(fsPath(u"arsiv"_s));
        const qint64 folder = addFolder(u"arsiv/Kutuphane"_s);
        QVERIFY(folder > 0);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 9);
        QCOMPARE(snapshot(fsPath(u"arsiv"_s)), before);

        int images = 0;
        QDirIterator it(imagesDir(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString relative = QDir(imagesDir()).relativeFilePath(it.next());
            const QString folderName = relative.section(u'/', 0, 0);
            QVERIFY2(folderName == u"posters"_s || folderName == u"backdrops"_s || folderName == u"stills"_s,
                     qPrintable(relative));
            QCOMPARE(relative.count(u'/'), 1);
            ++images;
        }
        QVERIFY(images >= 15);
        // Nothing else appeared in the data directory besides the database and images.
        for (const QString &entry : QDir(m_dir->dataPath()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
            QVERIFY2(entry.startsWith(u"library.sqlite"_s) || entry == u"images"_s, qPrintable(entry));
        }
    }

    // Secrets: the API key never appears in a log message (debug included), also on 401 and network errors.
    void secretsNeverLogged()
    {
        QLoggingCategory::setFilterRules(u"makara.*=true"_s);
        LogCapture logs;
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Breaking.Bad.S01E02.mkv"_s);
        touch(u"arsiv/K/Isimsiz Film (2011).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        touch(u"arsiv/K/The.Matrix.1999.mkv"_s);
        m_server->setMode(FakeTmdbServer::Mode::InvalidKey);
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(file(folder, u"The.Matrix.1999.mkv"_s)->matchState, MatchState::Pending);
        m_server->setMode(FakeTmdbServer::Mode::ServerError);
        m_scans->rescanAll();
        QVERIFY(settle());
        QLoggingCategory::setFilterRules(QString());

        QVERIFY(logs.size() > 0);
        QVERIFY(logs.contains(u"match:"_s));
        for (const auto &message : logs.messages()) {
            QVERIFY2(!message.text.contains(u"test-key"_s), qPrintable(message.text));
        }
    }

    // T-012 review: extras (is_extra = 1) are never sent to TMDB.
    void extrasAreNeverSent()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010)/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Inception (2010)/Extras/The Matrix 1999.mkv"_s);
        touch(u"arsiv/K/Inception (2010)/Featurettes/Blade Runner 2049 (2017).mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE is_extra = 1"_s), 2);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE is_extra = 1 AND match_state = 'matched'"_s), 0);
        for (const auto &request : m_server->requests()) {
            const QString query = request.query.queryItemValue(u"query"_s);
            QVERIFY2(query.isEmpty() || query == u"Inception"_s, qPrintable(query));
        }
    }

    // A trigger while a run is going queues exactly one more run.
    void triggerDuringRunQueuesAnotherRun()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/The.Matrix.1999.mkv"_s);
        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        QSignalSpy state(m_matches.get(), &MatchService::matchStateChanged);
        QDir().mkpath(fsPath(u"arsiv/K"_s));
        const auto added = m_folders->addFolder(QFileInfo(fsPath(u"arsiv/K"_s)).canonicalFilePath());
        QVERIFY(added);
        QVERIFY(QTest::qWaitFor([this] { return m_matches->matchState().running; }, kWaitMs));
        m_matches->retryPending();
        m_matches->retryPending(); // still one queued run
        QVERIFY(!m_matches->isIdle());
        QVERIFY(settle());
        QCOMPARE(finished.size(), 2);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 2);
    }

    // AC 8: after matching, a restarted service layer (database reopened, key loaded = start-up run, a rescan) sends
    // nothing to the TMDB host, completes its run, changes no row; images are on disk.
    void offlineRestartWithoutServerKeepsEverything()
    {
        build();
        mountArsiv();
        touch(u"arsiv/K/Inception (2010).mkv"_s);
        touch(u"arsiv/K/Breaking.Bad.S01E02.mkv"_s);
        const qint64 folder = addFolder(u"arsiv/K"_s);
        QVERIFY(folder > 0);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 2);
        const qsizetype requestsBefore = m_server->requestCount();

        teardownServices();
        m_database.reset();
        auto reopened = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(reopened);
        m_database = std::move(*reopened);
        // Same server (its request log continues): nothing more may arrive.
        build(false);
        QSignalSpy finished(m_matches.get(), &MatchService::runFinished);
        m_keys->load();
        QVERIFY(QTest::qWaitFor([&] { return !finished.isEmpty(); }, kWaitMs));
        QCOMPARE(finished.first().at(0).toBool(), true);
        m_scans->rescanAll();
        QVERIFY(settle());
        QCOMPARE(m_server->requestCount(), requestsBefore);
        QCOMPARE(count(u"SELECT COUNT(*) FROM media_files WHERE match_state = 'matched'"_s), 2);
        auto movie = MetadataRepository(*m_database, m_clock).movieByTmdbId(27205);
        QVERIFY(movie && *movie);
        QVERIFY(QFileInfo(imagesDir() + u"/"_s + (*movie)->posterFile).size() > 0);
        QVERIFY(QFileInfo(imagesDir() + u"/"_s + (*movie)->backdropFile).size() > 0);
    }
};

QTEST_MAIN(TestMatchServiceQa)
#include "tst_match_service_qa.moc"
