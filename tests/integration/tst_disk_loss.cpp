// SPDX-License-Identifier: GPL-3.0-or-later
// T-034 (US-024): the disk goes away while its file plays: playback ends without waiting, position and tracks are
// stored, DiskLoss says so; an engine error counts only if the folder is gone too; "Resume" continues from the stored
// position once the disk is back.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakePlayerEngine.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "player/DiskLossWatch.h"
#include "player/PlaybackSession.h"
#include "player/PlayerController.h"
#include "repositories/PlaybackStateRepository.h"
#include "ui/PlayGate.h"
#include "ui/Router.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestDiskLoss : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<AppContext> m_context;
    QString m_disk;
    PlayableFile m_file;

    PlayGate &gate() const { return m_context->playGate(); }
    Router &router() const { return m_context->router(); }
    FakeVolumeSource &volumes() const { return dynamic_cast<FakeVolumeSource &>(m_context->volumes()); }
    QString filePath() const { return m_disk + u"/Filmler/a/film.mkv"_s; }

    // Creates an empty directory and returns its canonical path.
    QString makeDir(const QString &relative) const
    {
        const QString path = m_dir->path() + u"/fs/"_s + relative;
        QDir().mkpath(path);
        return QFileInfo(path).canonicalFilePath();
    }
    static void touch(const QString &path)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    void mountDisk(const QString &path) const
    {
        volumes().mount(FakeVolumeSource::volume(u"1111-AAAA"_s, path, u"ARSIV"_s));
    }
    PlayerController &player() const { return m_context->player(); }
    DiskLossWatch &loss() const { return m_context->diskLoss(); }
    PlaybackState stored() const
    {
        const auto state = PlaybackStateRepository(m_context->database(), m_clock).get(m_file.fileId);
        return state && *state ? **state : PlaybackState{};
    }
    // Plays the file up to `position` of 6000 s.
    void playTo(FakePlayerEngine &engine, double position) const
    {
        player().attachEngine(&engine);
        player().open(filePath(), 0.0, m_file.fileId);
        QTRY_VERIFY(engine.lastCall(u"load"_s).has_value());
        engine.emitDuration(6000);
        engine.emitFileLoaded();
        engine.emitPosition(position - 0.5);
        engine.emitPosition(position);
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
        m_disk = makeDir(u"disk"_s);
        touch(filePath());
        mountDisk(m_disk);
        const auto added = m_context->folders().addFolder(m_disk + u"/Filmler"_s);
        QVERIFY(added.has_value());
        LibraryFixtureBuilder::File file;
        file.folderId = added->id;
        file.relPath = u"a/film.mkv"_s;
        file.matchState = u"unmatched"_s;
        file.parsedKind = u"movie"_s;
        m_file = {.fileId = LibraryFixtureBuilder(m_context->database()).addFile(file),
                  .folderId = added->id,
                  .relPath = file.relPath};
        QVERIFY(m_file.fileId > 0);
        router().start();
    }

    void cleanup()
    {
        m_context.reset();
        m_dir.reset();
    }

    void theDiskIsPulled()
    {
        FakePlayerEngine engine;
        playTo(engine, 1720.0);
        TrackInfo subtitle;
        subtitle.id = 2;
        subtitle.type = TrackInfo::Subtitle;
        engine.setTracks({subtitle});
        player().selectSubtitle(2);
        player().setSubDelay(0.5);
        QSignalSpy lost(&loss(), &DiskLossWatch::lostChanged);
        QElapsedTimer timer;
        timer.start();
        volumes().unmount(m_disk);
        QVERIFY2(timer.elapsed() < 500, "the main thread was blocked");
        QTRY_VERIFY(loss().lost());
        QCOMPARE(lost.size(), 1);
        QCOMPARE(engine.callNames().last(), u"stop"_s);
        QVERIFY(!player().loaded());
        QCOMPARE(loss().diskName(), u"ARSIV"_s);
        QCOMPARE(loss().savedPosition(), 1720.0);
        QCOMPARE(stored().positionS, std::optional(1720.0));
        QCOMPARE(stored().subtitleTrack, u"sid:2"_s);
        QCOMPARE(stored().subDelayMs, 500);

        // Late signals of the stopped engine change nothing.
        engine.emitPosition(0.0);
        engine.emitError(u"read error"_s);
        engine.emitFileLoaded();
        QVERIFY(!player().failed());
        QVERIFY(!player().loaded());
        QCOMPARE(stored().positionS, std::optional(1720.0));

        loss().dismiss(); // the page closes
        QVERIFY(!loss().lost());

        // Back at another path: "Resume" continues there.
        const QString other = makeDir(u"other"_s);
        const QString moved = other + u"/Filmler/a/film.mkv"_s;
        touch(moved);
        mountDisk(other);
        QVERIFY(gate().play(m_file, *stored().positionS));
        QTRY_COMPARE(router().currentPage(), Router::Page::Player);
        QCOMPARE(router().currentProperties().value(u"filePath"_s).toString(), moved);
        QCOMPARE(router().currentProperties().value(u"startPosition"_s).toDouble(), 1720.0);
    }

    void justStartedHasNoPosition()
    {
        FakePlayerEngine engine;
        playTo(engine, 5.0);
        volumes().unmount(m_disk);
        QTRY_VERIFY(loss().lost());
        QCOMPARE(loss().savedPosition(), -1.0);
        loss().dismiss();
        player().detachEngine(&engine);
    }

    // mpv's read error comes first, the volume change a moment later.
    void readErrorThenTheDiskIsGone()
    {
        FakePlayerEngine engine;
        playTo(engine, 900.0);
        m_context->playback().save(); // the periodic one
        engine.emitError(u"read error"_s);
        QVERIFY(player().failed());
        QVERIFY(!loss().lost());
        volumes().unmount(m_disk);
        QTRY_VERIFY(loss().lost());
        QVERIFY(!player().failed()); // the dialog instead of "can't be played"
        QCOMPARE(loss().savedPosition(), 900.0);
        loss().dismiss();
        player().detachEngine(&engine);
    }

    // Still listed as mounted, but its folder cannot be read any more.
    void readErrorOfAnUnreadableDisk()
    {
        FakePlayerEngine engine;
        playTo(engine, 900.0);
        QVERIFY(QDir(m_disk + u"/Filmler"_s).removeRecursively());
        QVERIFY(!loss().lost());
        engine.emitError(u"read error"_s);
        QTRY_VERIFY(loss().lost());
        loss().dismiss();
        player().detachEngine(&engine);
    }

    void aDamagedFileIsNoLostDisk()
    {
        FakePlayerEngine engine;
        playTo(engine, 900.0);
        engine.emitError(u"bad file"_s);
        m_context->folders().refresh();
        QVERIFY(player().failed());
        QVERIFY(!loss().lost());
        loss().dismiss();
        player().detachEngine(&engine);
    }

    void otherDisksDoNotMatter()
    {
        const QString spare = makeDir(u"spare"_s);
        volumes().mount(FakeVolumeSource::volume(u"2222-BBBB"_s, spare, u"YEDEK"_s));
        FakePlayerEngine engine;
        playTo(engine, 900.0);
        volumes().unmount(spare);
        // A clone makes the folder ambiguous, the playing file is still there.
        MountedVolume clone = FakeVolumeSource::volume(u"1111-AAAA"_s, makeDir(u"clone"_s), u"ARSIV"_s);
        ++clone.devNum;
        volumes().mount(clone);
        QCOMPARE(m_context->folders().folder(m_file.folderId)->status, FolderStatus::DuplicateUuid);
        QVERIFY(player().loaded());
        QVERIFY(!loss().lost());
        loss().dismiss();
        player().detachEngine(&engine);
        volumes().clear(); // nothing plays
        QVERIFY(!loss().lost());
    }
};

QTEST_GUILESS_MAIN(TestDiskLoss)
#include "tst_disk_loss.moc"
