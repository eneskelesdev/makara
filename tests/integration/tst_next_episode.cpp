// SPDX-License-Identifier: GPL-3.0-or-later
// T-043 (US-031): an episode that has played to its end is followed by the next one on disk after a countdown: which
// one, the countdown, "Play now", "Cancel", the setting, a disk that is not connected or goes away meanwhile.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakePlayerEngine.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "platform/FileSystemProbe.h"
#include "player/PlaybackSession.h"
#include "player/PlayerController.h"
#include "repositories/PlaybackStateRepository.h"
#include "ui/NextEpisodeController.h"
#include "ui/PlayGate.h"
#include "ui/PlayRequest.h"
#include "ui/Router.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestNextEpisode : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<AppContext> m_context;
    FakePlayerEngine *m_engine = nullptr;
    std::unique_ptr<NextEpisodeController> m_next;
    QString m_disk;
    qint64 m_folder = 0;
    qint64 m_series = 0;

    Router &router() const { return m_context->router(); }
    PlayerController &player() const { return m_context->player(); }
    FakeVolumeSource &volumes() const { return dynamic_cast<FakeVolumeSource &>(m_context->volumes()); }
    QString playing() const { return router().currentProperties().value(u"filePath"_s).toString(); }
    QString settingsFile() const { return m_dir->configFilePath(u"makara.conf"_s); }

    qint64 addFolder(const QString &disk, const QString &uuid) const
    {
        const QString path = m_dir->path() + u"/fs/"_s + disk;
        QDir().mkpath(path + u"/Diziler"_s);
        volumes().mount(FakeVolumeSource::volume(uuid, QFileInfo(path).canonicalFilePath(), disk));
        const auto added = m_context->folders().addFolder(QFileInfo(path).canonicalFilePath() + u"/Diziler"_s);
        return added ? added->id : 0;
    }

    qint64 addEpisode(int season, int episode, qint64 folderId = 0) const
    {
        LibraryFixtureBuilder builder(m_context->database());
        LibraryFixtureBuilder::File file;
        file.folderId = folderId > 0 ? folderId : m_folder;
        file.relPath = u"S%1E%2.mkv"_s.arg(season).arg(episode);
        file.matchState = u"matched"_s;
        file.parsedKind = u"episode"_s;
        file.episodeId = builder.addEpisode(m_series, season, episode);
        QFile onDisk(m_context->folders().folder(file.folderId)->absPath + u'/' + file.relPath);
        return onDisk.open(QIODevice::WriteOnly) ? builder.addFile(file) : 0;
    }

    void makeController(std::chrono::milliseconds tick)
    {
        m_next = std::make_unique<NextEpisodeController>(
            m_context->database(), m_context->folders(), RealFileSystemProbe::instance(), player(),
            m_context->playGate(), settingsFile(), QString(), NextEpisodeController::Options{.tick = tick});
        m_next->setAutoplay(true);
    }

    // Plays the episode to its end.
    void finish(qint64 fileId)
    {
        m_engine->clearCalls();
        router().play({.fileId = fileId, .filePath = u"/x/%1.mkv"_s.arg(fileId)});
        player().attachEngine(m_engine);
        player().open(playing(), 0.0, fileId);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        m_engine->emitDuration(2400);
        m_engine->emitFileLoaded();
        m_engine->emitPosition(2398.5);
        m_engine->emitPosition(2399.5);
        m_engine->emitEof();
    }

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
        m_folder = addFolder(u"disk"_s, u"1111-AAAA"_s);
        QVERIFY(m_folder > 0);
        m_disk = QFileInfo(m_dir->path() + u"/fs/disk"_s).canonicalFilePath();
        m_series = LibraryFixtureBuilder(m_context->database()).addSeries(u"Dark"_s, 2017);
        m_context->nextEpisode().setAutoplay(false); // the test's own controller counts faster
        m_engine = new FakePlayerEngine(this);
        makeController(std::chrono::milliseconds(5));
        router().start();
    }

    void cleanup()
    {
        m_next.reset();
        player().detachEngine(m_engine);
        delete m_engine;
        m_context.reset();
        m_dir.reset();
    }

    void countdownPlaysTheNextEpisode()
    {
        const qint64 first = addEpisode(1, 1);
        const qint64 second = addEpisode(1, 2);
        addEpisode(2, 1);
        QVERIFY(m_context->database().execute(u"UPDATE episodes SET title = 'Yalanlar' WHERE episode = 2"_s));
        QSignalSpy seconds(m_next.get(), &NextEpisodeController::secondsLeftChanged);
        finish(first);
        QVERIFY(m_next->waiting());
        QCOMPARE(m_next->secondsLeft(), 10);
        QCOMPARE(m_next->season(), 1);
        QCOMPARE(m_next->episode(), 2);
        QCOMPARE(m_next->title(), u"Yalanlar"_s);
        // The finished episode is watched (T-026).
        QVERIFY((*PlaybackStateRepository(m_context->database(), m_clock).get(first))->watched);

        const int depth = router().depth();
        QTRY_VERIFY(!m_next->waiting());
        QCOMPARE(seconds.size(), 11); // 10 ... 0
        QCOMPARE(playing(), m_disk + u"/Diziler/S1E2.mkv"_s);
        QCOMPARE(router().currentProperties().value(u"fileId"_s).toLongLong(), second);
        QCOMPARE(router().currentProperties().value(u"startPosition"_s).toDouble(), 0.0);
        QCOMPARE(router().depth(), depth);
    }

    void aStartedNextEpisodeBeginsAnew()
    {
        const qint64 first = addEpisode(1, 1);
        const qint64 second = addEpisode(1, 2);
        QVERIFY(PlaybackStateRepository(m_context->database(), m_clock).savePosition(second, 900.0, 2400.0));
        finish(first);
        m_next->playNow();
        QCOMPARE(router().currentProperties().value(u"fileId"_s).toLongLong(), second);
        QCOMPARE(router().currentProperties().value(u"startPosition"_s).toDouble(), 0.0);
    }

    void whichEpisodeIsNext()
    {
        const qint64 special = addEpisode(0, 1);
        const qint64 first = addEpisode(1, 1);
        const qint64 second = addEpisode(1, 2);
        const qint64 last = addEpisode(2, 4);
        PlaybackStateRepository states(m_context->database(), m_clock);
        QVERIFY(states.finish(second, 2400.0));
        const LibraryQueries queries(m_context->database());
        QCOMPARE((*queries.episodeAfter(first))->fileId, last); // watched ones are passed over, then the next season
        QVERIFY(!queries.episodeAfter(last)->has_value());
        QVERIFY(!queries.episodeAfter(special)->has_value());
        QVERIFY(!queries.episodeAfter(999)->has_value());
        finish(last);
        QVERIFY(!m_next->waiting());
    }

    void cancelAndLeave()
    {
        makeController(std::chrono::hours(1));
        const qint64 first = addEpisode(1, 1);
        addEpisode(1, 2);
        QSignalSpy closed(m_next.get(), &NextEpisodeController::closeRequested);
        finish(first);
        m_next->cancel();
        QVERIFY(!m_next->waiting());
        QCOMPARE(closed.size(), 1);

        finish(first);
        QVERIFY(m_next->waiting());
        player().detachEngine(m_engine); // the page is left
        QVERIFY(!m_next->waiting());
        QCOMPARE(closed.size(), 1);
    }

    void switchedOff()
    {
        const qint64 first = addEpisode(1, 1);
        addEpisode(1, 2);
        m_next->setAutoplay(false);
        QVERIFY(!NextEpisodeController(m_context->database(), m_context->folders(), RealFileSystemProbe::instance(),
                                       player(), m_context->playGate(), settingsFile(), QString(), {})
                     .autoplay());
        QSignalSpy closed(m_next.get(), &NextEpisodeController::closeRequested);
        finish(first);
        QVERIFY(!m_next->waiting());
        QCOMPARE(closed.size(), 1);
    }

    void notConnected()
    {
        makeController(std::chrono::hours(1));
        const qint64 spare = addFolder(u"yedek"_s, u"2222-BBBB"_s);
        const qint64 first = addEpisode(1, 1);
        addEpisode(1, 2, spare);
        const QString mountPoint = QFileInfo(m_dir->path() + u"/fs/yedek"_s).canonicalFilePath();

        // Its disk goes during the countdown.
        QSignalSpy closed(m_next.get(), &NextEpisodeController::closeRequested);
        finish(first);
        QVERIFY(m_next->waiting());
        volumes().unmount(mountPoint);
        QTRY_COMPARE(closed.size(), 1);
        QVERIFY(!m_next->waiting());

        finish(first);
        QVERIFY(!m_next->waiting());

        // The file itself is gone.
        const qint64 third = addEpisode(1, 3);
        QVERIFY(third > 0);
        QVERIFY(m_context->database().execute(u"DELETE FROM media_files WHERE rel_path = 'S1E2.mkv'"_s));
        QVERIFY(QFile::remove(m_disk + u"/Diziler/S1E3.mkv"_s));
        finish(first);
        QVERIFY(!m_next->waiting());
    }
};

QTEST_MAIN(TestNextEpisode)
#include "tst_next_episode.moc"
