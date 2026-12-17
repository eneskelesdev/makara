// SPDX-License-Identifier: GPL-3.0-or-later
// T-039 (US-027, NFR-08): the online subtitle search of the player against the fake OpenSubtitles server: what is asked
// for matched and unmatched files, the download into the profile (UTF-8, no second download, archive untouched), the
// language filter, quota, sign-in and network failures.
#include "Clock.h"
#include "Database.h"
#include "FakeOpenSubtitlesServer.h"
#include "FakePlayerEngine.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "OsHash.h"
#include "TempDataDir.h"
#include "library/OpenSubtitlesAccountService.h"
#include "net/HttpClient.h"
#include "net/OpenSubtitlesClient.h"
#include "player/ExternalSubtitleService.h"
#include "player/OnlineSubtitleService.h"
#include "player/PlayerController.h"
#include "repositories/SubtitleRepository.h"
#include "ui/SubtitleSearchModel.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

// The services as AppContext wires them.
struct Run
{
    QNetworkAccessManager network;
    HttpClient http;
    OpenSubtitlesClient client;
    InMemorySecretStore store;
    OpenSubtitlesAccountService account;
    ExternalSubtitleService subtitles;
    FakePlayerEngine engine;
    PlayerController player;
    OnlineSubtitleService online;
    SubtitleSearchModel model;

    Run(const QUrl &base, Database &database, const Clock &clock, const TempDataDir &dir)
        : http(network, options())
        , client(http, base, nullptr, 1ms)
        , account(store, client)
        , subtitles(database, clock, dir.dataFilePath(u"subtitles"_s))
        , player(dir.configFilePath(u"makara.conf"_s), nullptr)
        , online(database, clock, client, account, subtitles)
        , model(online, account, subtitles, player, clock, dir.configFilePath(u"makara.conf"_s))
    {
        player.setSubtitleService(&subtitles);
        player.attachEngine(&engine);
    }

    static HttpClient::Options options()
    {
        HttpClient::Options options;
        options.timeout = 500ms;
        return options;
    }

    [[nodiscard]] bool loadAccount(bool stored = true)
    {
        if (stored) {
            store.setValues({{SecretStore::kOpenSubtitlesApiKey.toString(), u"test-key-0000"_s},
                             {SecretStore::kOpenSubtitlesUsername.toString(), u"test-user"_s},
                             {SecretStore::kOpenSubtitlesPassword.toString(), u"test-password"_s}});
        }
        account.load();
        return QTest::qWaitFor([this] { return account.isLoaded(); });
    }

    [[nodiscard]] bool play(const QString &path, qint64 fileId)
    {
        engine.clearCalls();
        player.open(path, 0.0, fileId);
        if (!QTest::qWaitFor([this] { return engine.lastCall(u"load"_s).has_value(); })) {
            return false;
        }
        engine.emitDuration(6000);
        engine.emitFileLoaded();
        return true;
    }

    // The state the search ends in.
    [[nodiscard]] QString settled()
    {
        return QTest::qWaitFor([this] { return model.state() != u"searching"_s; }) ? model.state() : u"searching"_s;
    }
    [[nodiscard]] QString search()
    {
        model.begin();
        return settled();
    }
    [[nodiscard]] bool download(int row)
    {
        model.download(row);
        return QTest::qWaitFor([this] { return !model.downloading(); });
    }
    [[nodiscard]] QVariant value(int row, int role) const { return model.data(model.index(row), role); }

    // The engine answers the request to add a subtitle.
    [[nodiscard]] QString showAdded()
    {
        const auto call = engine.lastCall(u"addExternalSubtitle"_s);
        if (!call) {
            return {};
        }
        TrackInfo track;
        track.id = 1;
        track.type = TrackInfo::Subtitle;
        track.external = true;
        track.externalPath = call->args.constFirst().toString();
        track.selected = true;
        engine.setTracks({track});
        return track.externalPath;
    }
};

QStringList filesBelow(const QString &dir)
{
    QStringList files;
    QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        files.append(it.next());
    }
    files.sort();
    return files;
}

QByteArray contentOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class TestOnlineSubtitleService : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeOpenSubtitlesServer> m_server;
    std::unique_ptr<Run> m_run;
    QString m_archive;
    qint64 m_folder = 0;

    [[nodiscard]] QString video(const QString &name, const QString &dir = {}) const
    {
        const QString folder = dir.isEmpty() ? m_archive : dir;
        const QString path = QDir(folder).filePath(name);
        QFile file(path);
        return QDir().mkpath(folder) && file.open(QIODevice::WriteOnly) && file.write(QByteArray(200'000, 'm')) > 0
                   ? path
                   : QString();
    }

    [[nodiscard]] qint64 addMovieFile(const QString &name)
    {
        LibraryFixtureBuilder builder(*m_database);
        LibraryFixtureBuilder::File file;
        file.folderId = m_folder;
        file.relPath = name;
        file.matchState = u"matched"_s;
        file.movieId = builder.addMovie(u"Inception"_s, 2010);
        return builder.addFile(file);
    }

    [[nodiscard]] qint64 scalar(const QString &sql) const
    {
        auto query = m_database->execute(sql);
        return query && query->next() ? query->value(0).toLongLong() : -1;
    }

    // The parameter of the last search.
    [[nodiscard]] QString asked(const QString &name) const
    {
        const auto requests = m_server->requests();
        for (auto it = requests.crbegin(); it != requests.crend(); ++it) {
            if (it->path.endsWith(u"/subtitles"_s)) {
                return it->query.queryItemValue(name, QUrl::FullyDecoded).replace(u'+', u' ');
            }
        }
        return u"no search"_s;
    }

    void restart()
    {
        m_run.reset();
        m_run = std::make_unique<Run>(m_server->apiBaseUrl(), *m_database, m_clock, *m_dir);
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_clock.set(1'797'440'000); // 2026-12-16
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        m_database = std::move(*database);
        m_archive = m_dir->dataFilePath(u"disk/Filmler"_s);
        m_folder = LibraryFixtureBuilder(*m_database).addFolder(m_archive);
        m_server = std::make_unique<FakeOpenSubtitlesServer>();
        QVERIFY(m_server->listen());
        restart();
    }

    void cleanup()
    {
        m_run.reset();
        m_server.reset();
        m_database.reset();
        m_dir.reset();
    }

    void movieIsSearchedByHashAndTmdbId()
    {
        const QString path = video(u"film.mkv"_s);
        const qint64 file = addMovieFile(u"film.mkv"_s);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(path, file));
        m_run->engine.clearCalls();
        QCOMPARE(m_run->search(), u"results"_s);
        QVERIFY(m_run->engine.calls().isEmpty()); // not paused
        const auto hash = OsHash::compute(path);
        QVERIFY(hash.has_value());
        QCOMPARE(asked(u"moviehash"_s), *hash);
        QCOMPARE(asked(u"tmdb_id"_s).toLongLong(), scalar(u"SELECT tmdb_id FROM movies"_s));
        QCOMPARE(asked(u"query"_s), QString());
        QCOMPARE(asked(u"languages"_s), u"en,tr"_s);

        // Made for this file first, then Turkish before English, then by downloads.
        QCOMPARE(m_run->model.rowCount(), 4);
        QVERIFY(m_run->value(0, SubtitleSearchModel::HashMatchRole).toBool());
        QCOMPARE(m_run->value(0, SubtitleSearchModel::NameRole), u"Inception.2010.1080p.BluRay.x264.tr.srt"_s);
        QCOMPARE(m_run->value(0, SubtitleSearchModel::DownloadsRole), 5400);
        QCOMPARE(m_run->value(1, SubtitleSearchModel::DownloadsRole), 12000);
        QCOMPARE(m_run->value(3, SubtitleSearchModel::DownloadsRole), 90210);
        QCOMPARE(m_run->model.remainingDownloads(), 17);
        QCOMPARE(m_run->model.allowedDownloads(), 20);
    }

    void episodeIsSearchedByItsSeries()
    {
        LibraryFixtureBuilder builder(*m_database);
        LibraryFixtureBuilder::File row;
        row.folderId = m_folder;
        row.relPath = u"e.mkv"_s;
        row.matchState = u"matched"_s;
        row.parsedKind = u"episode"_s;
        row.episodeId = builder.addEpisode(builder.addSeries(u"Breaking Bad"_s, 2008), 1, 2);
        const qint64 file = builder.addFile(row);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(u"e.mkv"_s), file));
        QCOMPARE(m_run->search(), u"results"_s);
        QCOMPARE(asked(u"parent_tmdb_id"_s).toLongLong(), scalar(u"SELECT tmdb_id FROM series"_s));
        QCOMPARE(asked(u"season_number"_s), u"1"_s);
        QCOMPARE(asked(u"episode_number"_s), u"2"_s);
        QCOMPARE(asked(u"tmdb_id"_s), QString());
        QCOMPARE(asked(u"moviehash"_s).size(), 16);
    }

    void unmatchedFileIsSearchedByName_data()
    {
        QTest::addColumn<QString>("title");
        QTest::addColumn<int>("year");
        QTest::addColumn<QString>("query");
        QTest::newRow("parsed") << u"Kayip Film"_s << 1999 << u"kayip film 1999"_s;
        QTest::newRow("not parsed") << QString() << 0 << u"ev videosu"_s;
    }
    void unmatchedFileIsSearchedByName()
    {
        QFETCH(QString, title);
        QFETCH(int, year);
        LibraryFixtureBuilder::File row;
        row.folderId = m_folder;
        row.relPath = u"Ev.Videosu.1080p.mkv"_s;
        row.matchState = u"unmatched"_s;
        row.parsedKind = year > 0 ? u"movie"_s : u"unknown"_s;
        row.parsedTitle = title;
        row.parsedYear = year > 0 ? std::optional<int>(year) : std::nullopt;
        const qint64 file = LibraryFixtureBuilder(*m_database).addFile(row);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(row.relPath), file));
        QCOMPARE(m_run->search(), u"results"_s);
        QTEST(asked(u"query"_s), "query");
        QCOMPARE(asked(u"moviehash"_s).size(), 16);
    }

    void languageFilterSearchesAgain()
    {
        const qint64 file = addMovieFile(u"film.mkv"_s);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(u"film.mkv"_s), file));
        QCOMPARE(m_run->search(), u"results"_s);
        m_run->model.setFilter(u"en"_s);
        QCOMPARE(m_run->model.state(), u"searching"_s);
        QCOMPARE(m_run->settled(), u"results"_s);
        QCOMPARE(asked(u"languages"_s), u"en"_s);
        QCOMPARE(m_run->model.rowCount(), 1);
        m_run->model.setFilter(u"all"_s);
        QCOMPARE(m_run->settled(), u"results"_s);
        QCOMPARE(asked(u"languages"_s), QString());
        QCOMPARE(m_run->model.rowCount(), 5);
        QCOMPARE(m_server->requestCount(u"/login"_s), 1);
    }

    void downloadIsStoredShownAndNotRepeated()
    {
        // "ğüşıöç İ" in Windows-1254.
        m_server->setSubtitle("1\r\n00:00:01,000 --> 00:00:03,000\r\n\xF0\xFC\xFE\xFD\xF6\xE7 \xDD\r\n");
        const QString path = video(u"film.mkv"_s);
        const qint64 file = addMovieFile(u"film.mkv"_s);
        const QStringList archive = filesBelow(m_archive);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(path, file));
        QCOMPARE(m_run->search(), u"results"_s);
        QSignalSpy osd(&m_run->player, &PlayerController::osdRequested);
        QSignalSpy chosen(&m_run->player, &PlayerController::subtitleChosen);
        QSignalSpy done(&m_run->model, &SubtitleSearchModel::downloaded);
        QVERIFY(m_run->download(0));
        QCOMPARE(done.size(), 1);
        const QString copy = m_run->showAdded();
        QCOMPARE(copy, m_dir->dataFilePath(u"subtitles/%1/Inception.2010.1080p.BluRay.x264.tr.srt"_s.arg(file)));
        QCOMPARE(m_run->engine.lastCall(u"addExternalSubtitle"_s)->args.at(1), QVariant(true));
        QCOMPARE(QString::fromUtf8(contentOf(copy)), u"1\r\n00:00:01,000 --> 00:00:03,000\r\nğüşıöç İ\r\n"_s);
        QCOMPARE(chosen.size(), 1);
        QCOMPARE(osd.size(), 1);
        QVERIFY(m_run->player.isDownloadedSubtitle(copy));
        QCOMPARE(m_run->model.remainingDownloads(), 16);

        const auto rows = SubtitleRepository(*m_database, m_clock).listForFile(file);
        QVERIFY(rows.has_value());
        QCOMPARE(rows->size(), 1);
        QCOMPARE(rows->constFirst().source, SubtitleSource::OpenSubtitles);
        QCOMPARE(rows->constFirst().providerFileId, u"1002"_s);
        QCOMPARE(rows->constFirst().language, u"tr"_s);
        QCOMPARE(filesBelow(m_archive), archive);

        // The same result again: the copy is shown, nothing is downloaded.
        QVERIFY(m_run->value(0, SubtitleSearchModel::DownloadedRole).toBool());
        QVERIFY(m_run->download(0));
        QCOMPARE(m_run->engine.lastCall(u"selectSubtitleTrack"_s)->args, (QVariantList{1}));
        QCOMPARE(m_server->requestCount(u"/download"_s), 1);

        // After a restart, with the disk somewhere else.
        restart();
        QVERIFY(m_run->play(video(u"film.mkv"_s, m_dir->dataFilePath(u"disk1/Filmler"_s)), file));
        QCOMPARE(m_run->engine.lastCall(u"addExternalSubtitle"_s)->args.constFirst().toString(), copy);
        QCOMPARE(m_server->requestCount(u"/download"_s), 1);
    }

    void nameFromTheServiceStaysInTheProfile_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("stored");
        QTest::newRow("path") << u"../../../evil.srt"_s << u"en"_s << u"evil.en.srt"_s;
        QTest::newRow("backslashes") << u"..\\evil.ass"_s << u"en"_s << u"evil.en.ass"_s;
        QTest::newRow("hidden") << u".srt"_s << u"pt-BR"_s << u"7.pt.srt"_s;
        QTest::newRow("empty") << QString() << QString() << u"7.srt"_s;
        QTest::newRow("no suffix") << u"Film.2010"_s << u"tr"_s << u"Film.2010.tr.srt"_s;
        QTest::newRow("long") << QString(400, u'ş') << u"tr"_s << QString(100, u'ş') + u".tr.srt"_s;
    }
    void nameFromTheServiceStaysInTheProfile()
    {
        QFETCH(QString, name);
        QFETCH(QString, language);
        QFETCH(QString, stored);
        const qint64 file = addMovieFile(u"film.mkv"_s);
        OpenSubtitlesResult result;
        result.fileId = 7;
        result.fileName = name;
        result.language = language;
        const auto copy = m_run->subtitles.importDownload(file, result, "1\n00:00:01,000 --> 00:00:02,000\nx\n");
        QVERIFY(copy.has_value());
        QCOMPARE(*copy, m_dir->dataFilePath(u"subtitles/%1/%2"_s.arg(file).arg(stored)));
        QVERIFY(!m_run->subtitles.importDownload(file, result, "<html>").has_value());
    }

    void failuresLeavePlaybackAlone_data()
    {
        using Mode = FakeOpenSubtitlesServer::Mode;
        QTest::addColumn<Mode>("mode");
        QTest::addColumn<QString>("state");
        QTest::newRow("nothing found") << Mode::Empty << u"empty"_s;
        QTest::newRow("password") << Mode::BadCredentials << u"auth"_s;
        QTest::newRow("API key") << Mode::BadApiKey << u"auth"_s;
        QTest::newRow("timeout") << Mode::Timeout << u"error"_s;
    }
    void failuresLeavePlaybackAlone()
    {
        QFETCH(FakeOpenSubtitlesServer::Mode, mode);
        const qint64 file = addMovieFile(u"film.mkv"_s);
        m_server->setMode(mode);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(u"film.mkv"_s), file));
        m_run->engine.clearCalls();
        const QString state = m_run->search();
        QTEST(state, "state");
        QVERIFY(m_run->engine.calls().isEmpty());
        QVERIFY(m_run->player.loaded());

        m_server->setMode(FakeOpenSubtitlesServer::Mode::Normal);
        m_run->model.search();
        QCOMPARE(m_run->settled(), u"results"_s);
    }

    void noAccountSendsNothing()
    {
        const qint64 file = addMovieFile(u"film.mkv"_s);
        QVERIFY(m_run->play(video(u"film.mkv"_s), file));
        m_run->model.begin();
        QCOMPARE(m_run->model.state(), u"searching"_s); // the store has not answered yet
        QVERIFY(m_run->loadAccount(false));
        QCOMPARE(m_run->settled(), u"noAccount"_s);
        QVERIFY(m_server->requests().isEmpty());
    }

    void usedUpQuotaAndFailedDownload()
    {
        const qint64 file = addMovieFile(u"film.mkv"_s);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(u"film.mkv"_s), file));
        QCOMPARE(m_run->search(), u"results"_s);
        m_server->setMode(FakeOpenSubtitlesServer::Mode::Timeout);
        QVERIFY(m_run->download(1));
        QVERIFY(m_run->model.downloadFailed());
        QCOMPARE(m_run->model.state(), u"results"_s);

        m_server->setMode(FakeOpenSubtitlesServer::Mode::QuotaExceeded);
        m_run->model.retryDownload();
        QTRY_VERIFY(!m_run->model.downloading());
        QVERIFY(!m_run->model.downloadFailed());
        QVERIFY(m_run->model.quotaFull());
        QCOMPARE(m_run->model.remainingDownloads(), 0);
        QCOMPARE(m_run->model.quotaResetAt(),
                 QDateTime(QDate(2026, 12, 17), QTime(0, 0), QTimeZone::UTC).toSecsSinceEpoch());
        QVERIFY(!m_run->engine.lastCall(u"addExternalSubtitle"_s).has_value());

        // Still used up when the panel is opened again, until the time the service named.
        m_server->setMode(FakeOpenSubtitlesServer::Mode::Normal);
        QCOMPARE(m_run->search(), u"results"_s);
        QVERIFY(m_run->model.quotaFull());
        m_clock.set(m_run->model.quotaResetAt());
        QCOMPARE(m_run->search(), u"results"_s);
        QVERIFY(!m_run->model.quotaFull());
    }

    void downloadForAFileThatIsNoLongerOpen()
    {
        const qint64 file = addMovieFile(u"film.mkv"_s);
        QVERIFY(m_run->loadAccount());
        QVERIFY(m_run->play(video(u"film.mkv"_s), file));
        QCOMPARE(m_run->search(), u"results"_s);
        QSignalSpy done(&m_run->model, &SubtitleSearchModel::downloaded);
        m_run->model.download(0);
        m_run->model.end();
        m_run->player.detachEngine(&m_run->engine);
        QTRY_VERIFY(!m_run->model.downloading());
        QCOMPARE(done.size(), 0);
        QCOMPARE(m_run->subtitles.pathsFor(file).size(), 1);
        QVERIFY(!m_run->engine.lastCall(u"addExternalSubtitle"_s).has_value());
    }
};

QTEST_GUILESS_MAIN(TestOnlineSubtitleService)
#include "tst_online_subtitle_service.moc"
