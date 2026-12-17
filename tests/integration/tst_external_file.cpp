// SPDX-License-Identifier: GPL-3.0-or-later
// T-044 (US-032): a video opened from outside the library pages: position, tracks, delay and added subtitles are kept
// by its path, the library never gets to know it; a file of the library is played as that item; what is no file.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakePlayerEngine.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "player/PlayerController.h"
#include "repositories/PlaybackStateRepository.h"
#include "ui/FileOpener.h"
#include "ui/Router.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTest>

using namespace Qt::StringLiterals;

class TestExternalFile : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<AppContext> m_context;
    std::unique_ptr<FakePlayerEngine> m_engine;
    QString m_root; // canonical

    Router &router() const { return m_context->router(); }
    PlayerController &player() const { return m_context->player(); }
    FileOpener &opener() const { return m_context->fileOpener(); }
    QVariant property(const QString &name) const { return router().currentProperties().value(name); }

    QString touch(const QString &relative, const QByteArray &data = "x") const
    {
        const QString path = m_root + u'/' + relative;
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() ? path : QString();
    }

    int count(const QString &table) const
    {
        auto query = m_context->database().execute(u"SELECT COUNT(*) FROM "_s + table);
        return query && query->next() ? query->value(0).toInt() : -1;
    }

    // Opens the file and loads it into the fake engine the way the player page does.
    void openAndLoad(const QString &path)
    {
        router().goHome();
        opener().openPath(path);
        QTRY_COMPARE(router().currentPage(), Router::Page::Player);
        load();
    }

    void load()
    {
        m_engine->clearCalls();
        player().attachEngine(m_engine.get());
        player().open(property(u"filePath"_s).toString(), property(u"startPosition"_s).toDouble(),
                      property(u"fileId"_s).toLongLong());
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        m_engine->emitDuration(6000);
        m_engine->emitFileLoaded();
        TrackInfo audio;
        audio.type = TrackInfo::Audio;
        audio.id = 2;
        TrackInfo subtitle;
        subtitle.type = TrackInfo::Subtitle;
        subtitle.id = 3;
        m_engine->setTracks({audio, subtitle});
    }

    void leave() { player().detachEngine(m_engine.get()); }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .clock = &m_clock,
            .probe = nullptr, // the real file system
            .settingsFile = m_dir->configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanBatchSize = 200,
            .scanAddedFolders = false,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s),
                                                   .imageBase = QUrl(u"http://127.0.0.1:9/tmdb-img/"_s)},
            .secrets = std::make_unique<InMemorySecretStore>(),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir->dataFilePath(u"images"_s),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = false,
            .sleepInhibitor = nullptr,
        });
        QVERIFY(QDir().mkpath(m_dir->path() + u"/fs"_s));
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        m_engine = std::make_unique<FakePlayerEngine>();
        router().start();
    }

    void cleanup()
    {
        leave();
        m_engine.reset();
        m_context.reset();
        m_dir.reset();
    }

    void everythingIsRememberedByThePath()
    {
        const QString film = touch(u"indirilen/Film.mkv"_s);
        const QString other = touch(u"indirilen/Other.mkv"_s);
        openAndLoad(film);
        QCOMPARE(property(u"filePath"_s).toString(), film);
        QCOMPARE(property(u"startPosition"_s).toDouble(), 0.0);
        QVERIFY(player().fileId() < 0);
        player().selectAudio(2);
        player().selectSubtitle(3);
        player().setSubDelay(0.5);
        m_engine->emitPosition(1719.5);
        m_engine->emitPosition(1720.0);
        leave();

        openAndLoad(other);
        QCOMPARE(property(u"startPosition"_s).toDouble(), 0.0);
        leave();

        openAndLoad(film);
        QCOMPARE(property(u"startPosition"_s).toDouble(), 1720.0);
        QCOMPARE(m_engine->lastCall(u"selectAudioTrack"_s)->args, QVariantList{2});
        QCOMPARE(m_engine->lastCall(u"selectSubtitleTrack"_s)->args, QVariantList{3});
        QCOMPARE(player().subDelay(), 0.5);

        // Played to its end: from the beginning next time.
        m_engine->emitPosition(5998.5);
        m_engine->emitPosition(5999.5);
        m_engine->emitEof();
        leave();
        openAndLoad(film);
        QCOMPARE(property(u"startPosition"_s).toDouble(), 0.0);

        QCOMPARE(count(u"media_files"_s), 0);
        QCOMPARE(count(u"playback_state"_s), 0);
        QCOMPARE(*LibraryQueries(m_context->database()).shelfItemCount(), 0);
    }

    void addedSubtitlesAreKept()
    {
        const QString film = touch(u"indirilen/Film.mkv"_s);
        const QString subtitle = touch(u"altyazi/ceviri.srt"_s, "1\n00:00:01,000 --> 00:00:02,000\nMerhaba\n");
        openAndLoad(film);
        player().loadSubtitle(QUrl::fromLocalFile(subtitle));
        const QString copy = m_engine->lastCall(u"addExternalSubtitle"_s)->args.at(0).toString();
        QVERIFY2(copy.startsWith(m_dir->dataFilePath(u"subtitles/external-"_s)), qPrintable(copy));
        TrackInfo track;
        track.type = TrackInfo::Subtitle;
        track.id = 4;
        track.external = true;
        track.externalPath = copy;
        track.selected = true;
        m_engine->setTracks({track});
        leave();
        QVERIFY(QFile::remove(subtitle));

        openAndLoad(film);
        QCOMPARE(m_engine->lastCall(u"addExternalSubtitle"_s)->args, (QVariantList{copy, true}));
        QCOMPARE(QDir(m_root + u"/indirilen"_s).entryList(QDir::Files), QStringList{u"Film.mkv"_s});
        QCOMPARE(count(u"external_subtitles"_s), 0);
    }

    void aLibraryFileIsPlayedAsThatItem()
    {
        touch(u"arsiv/Filmler/a/film.mkv"_s);
        const auto folder = m_context->folders().addFolder(m_root + u"/arsiv/Filmler"_s);
        QVERIFY(folder.has_value());
        LibraryFixtureBuilder builder(m_context->database());
        LibraryFixtureBuilder::File file;
        file.folderId = folder->id;
        file.relPath = u"a/film.mkv"_s;
        file.matchState = u"matched"_s;
        file.movieId = builder.addMovie(u"Arsiv Filmi"_s, 2019);
        const qint64 id = builder.addFile(file);
        PlaybackStateRepository states(m_context->database(), m_clock);
        QVERIFY(states.savePosition(id, 900.0, 6000.0));
        QVERIFY(QFile::link(m_root + u"/arsiv"_s, m_root + u"/kisayol"_s));

        for (const QString &path : {u"/arsiv/Filmler/a/film.mkv"_s, u"/kisayol/Filmler/a/film.mkv"_s}) {
            openAndLoad(m_root + path);
            QCOMPARE(player().fileId(), id);
            QCOMPARE(property(u"title"_s).toString(), u"Arsiv Filmi"_s);
            QCOMPARE(property(u"startPosition"_s).toDouble(), 900.0);
            leave();
        }
        openAndLoad(m_root + u"/arsiv/Filmler/a/film.mkv"_s);
        m_engine->emitPosition(1200.0);
        leave();
        QCOMPARE((*states.get(id))->positionS, std::optional(1200.0));
        QCOMPARE(count(u"external_playback_state"_s), 0);
    }

    // Nothing is remembered; the player shows its "can't be played" view.
    void whatIsNoFile()
    {
        QVERIFY(QDir().mkpath(m_root + u"/klasor.mkv"_s));
        for (const QString &path : {m_root + u"/yok.mkv"_s, m_root + u"/klasor.mkv"_s}) {
            router().goHome();
            opener().openPath(path);
            QTRY_COMPARE(router().currentPage(), Router::Page::Player);
            QCOMPARE(property(u"filePath"_s).toString(), path);
            QCOMPARE(property(u"fileId"_s).toLongLong(), 0);
        }
        QCOMPARE(count(u"external_playback_state"_s), 0);

        QVERIFY(FileOpener::isVideo(QUrl(u"file:///x/Film.MKV"_s)));
        QVERIFY(!FileOpener::isVideo(QUrl(u"file:///x/film.srt"_s)));
        QVERIFY(!FileOpener::isVideo(QUrl(u"https://example.com/film.mkv"_s)));
        router().goHome();
        opener().open(QUrl(u"https://example.com/film.mkv"_s));
        opener().openPath({});
        QTest::qWait(50);
        QCOMPARE(router().currentPage(), Router::Page::Home);
    }

    void theLastOfTwoWins()
    {
        const QString first = touch(u"a.mkv"_s);
        const QString second = touch(u"b.mkv"_s);
        QSignalSpy pushes(&router(), &Router::pushRequested);
        opener().openPath(first);
        opener().openPath(second);
        QTRY_COMPARE(router().currentPage(), Router::Page::Player);
        QTest::qWait(50);
        QCOMPARE(property(u"filePath"_s).toString(), second);
        QCOMPARE(pushes.size(), 1);
    }
};

QTEST_MAIN(TestExternalFile)
#include "tst_external_file.moc"
