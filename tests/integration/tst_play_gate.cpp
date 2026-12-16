// SPDX-License-Identifier: GPL-3.0-or-later
// T-033 (US-022, US-033): PlayGate: the player opens only for a file that is there; a file on a disk that is not
// connected waits for that disk (same or another path) and plays from the position asked for; another disk, a retry in
// vain, a shared disk ID, cancelling; a missing file or folder is "not found" with its expected path and a rescan.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakePlayerEngine.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/ScanService.h"
#include "player/PlayerController.h"
#include "ui/PlayGate.h"
#include "ui/Router.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestPlayGate : public QObject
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
    bool isPlaying() const { return router().currentPage() == Router::Page::Player; }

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

    void aFileThatIsTherePlaysAtOnce()
    {
        QSignalSpy states(&gate(), &PlayGate::stateChanged);
        QVERIFY(gate().play(m_file, 0.0));
        QVERIFY(isPlaying());
        QCOMPARE(router().currentProperties().value(u"filePath"_s).toString(), filePath());
        QCOMPARE(states.size(), 0); // no dialog
        QVERIFY(!gate().play({}, 0.0));
        QVERIFY(!gate().play({.fileId = 5, .folderId = 999, .relPath = u"x.mkv"_s}, 0.0));
    }

    void playsWhenTheDiskComesBack_data()
    {
        QTest::addColumn<bool>("elsewhere");
        QTest::addColumn<double>("position");
        QTest::newRow("same path, resume") << false << 754.5;
        QTest::newRow("another path, resume") << true << 754.5;
        QTest::newRow("same path, from the beginning") << false << 0.0;
    }

    void playsWhenTheDiskComesBack()
    {
        QFETCH(bool, elsewhere);
        QFETCH(double, position);
        // What the player page does with the request.
        FakePlayerEngine engine;
        connect(&router(), &Router::pushRequested, &engine, [&](const QUrl &url, const QVariantMap &properties) {
            if (url == Router::pageUrl(Router::Page::Player)) {
                engine.load(properties.value(u"filePath"_s).toString(),
                            properties.value(u"startPosition"_s).toDouble());
            }
        });
        volumes().unmount(m_disk);
        QVERIFY(gate().play(m_file, position));
        QCOMPARE(gate().state(), u"waiting"_s);
        QCOMPARE(gate().diskName(), u"ARSIV"_s);
        QVERIFY(!isPlaying());

        QString expected = filePath();
        QElapsedTimer timer;
        timer.start();
        if (elsewhere) {
            const QString other = makeDir(u"other"_s);
            expected = other + u"/Filmler/a/film.mkv"_s;
            touch(expected);
            mountDisk(other);
        } else {
            mountDisk(m_disk);
        }
        QTRY_COMPARE(gate().state(), u"found"_s);
        QVERIFY(!isPlaying()); // the message can be read
        QTRY_VERIFY(isPlaying());
        QVERIFY(timer.elapsed() < 5'000);
        QCOMPARE(gate().state(), QString());
        QCOMPARE(engine.lastCall(u"load"_s)->args, (QVariantList{expected, position}));
    }

    void anotherDiskChangesNothing()
    {
        volumes().unmount(m_disk);
        QVERIFY(gate().play(m_file, 10.0));
        volumes().mount(FakeVolumeSource::volume(u"2222-BBBB"_s, m_disk, u"YEDEK"_s)); // even at the same path
        m_context->folders().refresh();
        QTest::qWait(1'000); // longer than the "found" message
        QCOMPARE(gate().state(), u"waiting"_s);
        QVERIFY(!isPlaying());
    }

    void retryAndCancel()
    {
        volumes().unmount(m_disk);
        QVERIFY(gate().play(m_file, 10.0));
        gate().retry();
        QCOMPARE(gate().state(), u"stillMissing"_s);
        gate().retry();
        QCOMPARE(gate().state(), u"stillMissing"_s);
        mountDisk(m_disk);
        QTRY_COMPARE(gate().state(), u"found"_s);
        gate().cancel(); // even now
        QCOMPARE(gate().state(), QString());
        QTest::qWait(1'000);
        QVERIFY(!isPlaying());
        QCOMPARE(router().currentPage(), Router::Page::Home);
    }

    void diskLostAgainWhileStarting()
    {
        volumes().unmount(m_disk);
        QVERIFY(gate().play(m_file, 10.0));
        mountDisk(m_disk);
        QTRY_COMPARE(gate().state(), u"found"_s);
        volumes().unmount(m_disk);
        QTRY_COMPARE(gate().state(), u"waiting"_s);
        QTest::qWait(1'000);
        QVERIFY(!isPlaying());
    }

    void sharedDiskId()
    {
        MountedVolume clone = FakeVolumeSource::volume(u"1111-AAAA"_s, makeDir(u"clone"_s), u"ARSIV"_s);
        ++clone.devNum;
        volumes().mount(clone);
        m_context->folders().refresh();
        QVERIFY(gate().play(m_file, 10.0));
        QCOMPARE(gate().state(), u"duplicate"_s);
        QVERIFY(!isPlaying());
        volumes().unmount(clone.mountPoint); // solved: plays
        QTRY_VERIFY(isPlaying());
    }

    void missingFileIsNotFound()
    {
        QVERIFY(QFile::remove(filePath()));
        QVERIFY(gate().play(m_file, 10.0));
        QCOMPARE(gate().state(), u"notFound"_s);
        QCOMPARE(gate().expectedPath(), filePath());
        QCOMPARE(gate().diskName(), u"ARSIV"_s);
        QVERIFY(!isPlaying());
        QSignalSpy scanned(&m_context->scans(), &ScanService::scanFinished);
        gate().rescan();
        QCOMPARE(gate().state(), QString());
        QVERIFY(scanned.wait(5'000));
        QCOMPARE(scanned.constFirst().constFirst().toLongLong(), m_file.folderId);
        QVERIFY(!isPlaying());
    }

    void missingFolderIsNotFound()
    {
        QVERIFY(QDir(m_disk + u"/Filmler"_s).removeRecursively());
        m_context->folders().refresh();
        QCOMPARE(m_context->folders().folder(m_file.folderId)->status, FolderStatus::MissingOnDisk);
        QVERIFY(gate().play(m_file, 10.0));
        QCOMPARE(gate().state(), u"notFound"_s);
        QCOMPARE(gate().expectedPath(), filePath());
    }

    void diskComesBackWithoutTheFile()
    {
        volumes().unmount(m_disk);
        QVERIFY(gate().play(m_file, 10.0));
        QVERIFY(QFile::remove(filePath()));
        mountDisk(m_disk);
        QTRY_COMPARE(gate().state(), u"notFound"_s);
        QVERIFY(!isPlaying());
    }
};

QTEST_GUILESS_MAIN(TestPlayGate)
#include "tst_play_gate.moc"
