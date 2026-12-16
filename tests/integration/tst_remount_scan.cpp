// SPDX-License-Identifier: GPL-3.0-or-later
// T-034 (US-023, US-033): a disk that is connected again, at the same or another path: its folder is Online, shown at
// the new path and scanned by itself; new files are added, known ones keep their rows without TMDB requests; the same
// after a restart with the old path stored.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "platform/SecretStore.h"
#include "repositories/MediaFileRepository.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestRemountScan : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<FakeTmdbServer> m_server;
    ManualClock m_clock;
    std::unique_ptr<AppContext> m_context;
    QString m_root;

    FakeVolumeSource &volumes() const { return dynamic_cast<FakeVolumeSource &>(m_context->volumes()); }
    void mountDisk(const QString &name) const
    {
        volumes().mount(FakeVolumeSource::volume(u"1111-AAAA"_s, m_root + u"/"_s + name, u"ARSIV"_s));
    }
    void touch(const QString &relative) const
    {
        const QString path = m_root + u"/"_s + relative;
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(5));
    }
    QList<MediaFileRecord> files(qint64 folder) const
    {
        return MediaFileRepository(m_context->database(), m_clock).listByFolder(folder).value();
    }

    void build(std::unique_ptr<FakeVolumeSource> source)
    {
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        auto secrets = std::make_unique<InMemorySecretStore>();
        secrets->setValues({{SecretStore::kTmdbApiKey.toString(), u"test-key-0000"_s}});
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::move(source),
            .clock = &m_clock,
            .probe = nullptr,
            .settingsFile = m_dir->configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanBatchSize = 2,
            .scanAddedFolders = true,
            .tmdbEndpoints =
                TmdbClient::Endpoints{.apiBase = m_server->apiBaseUrl(), .imageBase = m_server->imageBaseUrl()},
            .secrets = std::move(secrets),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir->dataFilePath(u"images"_s),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = true,
            .sleepInhibitor = nullptr,
        });
        QSignalSpy loaded(&m_context->tmdbKeys(), &TmdbKeyProvider::loadedChanged);
        m_context->tmdbKeys().load();
        QVERIFY(loaded.wait(5'000));
    }

    // Adds disk/Filmler with two files; returns once they are scanned and looked up.
    qint64 addFolder() const
    {
        QSignalSpy scanned(&m_context->scans(), &ScanService::scanFinished);
        QSignalSpy matched(&m_context->matches(), &MatchService::runFinished);
        const auto added = m_context->folders().addFolder(m_root + u"/disk/Filmler"_s);
        if (!added || !scanned.wait(10'000) || (matched.isEmpty() && !matched.wait(20'000))) {
            return 0;
        }
        return added->id;
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        QDir().mkpath(m_dir->path() + u"/fs"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        touch(u"disk/Filmler/Inception (2010).mkv"_s);
        touch(u"disk/Filmler/Qqqq Zzzz (1999).mkv"_s);
        build(std::make_unique<FakeVolumeSource>());
        mountDisk(u"disk"_s);
    }

    void cleanup()
    {
        m_context.reset();
        m_server.reset();
        m_dir.reset();
    }

    void comesBack_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("same path") << u"disk"_s;
        QTest::newRow("another path") << u"disk1"_s;
    }

    void comesBack()
    {
        QFETCH(QString, name);
        const qint64 folder = addFolder();
        QVERIFY(folder > 0);
        const QList<MediaFileRecord> before = files(folder);
        QCOMPARE(before.size(), 2);

        volumes().unmount(m_root + u"/disk"_s);
        QTRY_COMPARE(m_context->folders().folder(folder)->status, FolderStatus::Offline);
        QVERIFY(m_context->scans().isIdle());
        if (name != u"disk"_s) {
            QVERIFY(QDir().rename(m_root + u"/disk"_s, m_root + u"/"_s + name));
        }
        m_server->clearRequests();

        QSignalSpy scanned(&m_context->scans(), &ScanService::scanFinished);
        QElapsedTimer timer;
        timer.start();
        mountDisk(name);
        QTRY_COMPARE(m_context->folders().folder(folder)->status, FolderStatus::Online);
        QVERIFY(timer.elapsed() < 5'000);
        QCOMPARE(m_context->folders().folder(folder)->absPath, m_root + u"/"_s + name + u"/Filmler"_s);
        QVERIFY(scanned.wait(10'000));
        QCOMPARE(scanned.size(), 1);
        QCOMPARE(scanned.constFirst().at(1).toInt(), 0);
        QTest::qWait(300); // a lookup would have started
        QCOMPARE(m_server->requestCount(), 0);
        const QList<MediaFileRecord> after = files(folder);
        QCOMPARE(after.size(), 2);
        for (qsizetype i = 0; i < after.size(); ++i) {
            QCOMPARE(after.at(i).id, before.at(i).id);
            QCOMPARE(after.at(i).movieId, before.at(i).movieId);
            QCOMPARE(after.at(i).matchState, before.at(i).matchState);
            QCOMPARE(after.at(i).presence, FilePresence::Present);
        }
    }

    void newFilesAreAdded()
    {
        const qint64 folder = addFolder();
        QVERIFY(folder > 0);
        volumes().unmount(m_root + u"/disk"_s);
        touch(u"disk/Filmler/Yeni (2021).mkv"_s);
        QSignalSpy scanned(&m_context->scans(), &ScanService::scanFinished);
        mountDisk(u"disk"_s);
        QVERIFY(scanned.wait(10'000));
        QCOMPARE(scanned.constFirst().at(1).toInt(), 1);
        QCOMPARE(files(folder).size(), 3);
    }

    // Several folders of one disk, and a disk that comes and goes: every folder is scanned in the end, once at a time.
    void twoFoldersAndABouncingDisk()
    {
        const qint64 first = addFolder();
        touch(u"disk/Diziler/a.mkv"_s);
        const auto second = m_context->folders().addFolder(m_root + u"/disk/Diziler"_s);
        QVERIFY(second.has_value());
        QTRY_VERIFY_WITH_TIMEOUT(m_context->scans().isIdle(), 10'000);
        touch(u"disk/Filmler/b.mkv"_s);
        touch(u"disk/Diziler/b.mkv"_s);
        for (int i = 0; i < 3; ++i) {
            volumes().unmount(m_root + u"/disk"_s);
            mountDisk(u"disk"_s);
        }
        QTRY_COMPARE_WITH_TIMEOUT(files(first).size(), 3, 10'000);
        QTRY_COMPARE_WITH_TIMEOUT(files(second->id).size(), 2, 10'000);
        QTRY_VERIFY_WITH_TIMEOUT(m_context->scans().isIdle(), 10'000);
        QCOMPARE(m_context->scans().scanState(), ScanState{});
    }

    // Closed, the disk is mounted elsewhere, started again: Online at the new path from the start, the same rows.
    void restartWithTheDiskElsewhere()
    {
        const qint64 folder = addFolder();
        QVERIFY(folder > 0);
        const QList<MediaFileRecord> before = files(folder);
        m_context.reset();
        QVERIFY(QDir().rename(m_root + u"/disk"_s, m_root + u"/disk1"_s));
        auto source = std::make_unique<FakeVolumeSource>();
        source->mount(FakeVolumeSource::volume(u"1111-AAAA"_s, m_root + u"/disk1"_s, u"ARSIV"_s));
        build(std::move(source));
        const std::optional<FolderInfo> info = m_context->folders().folder(folder);
        QVERIFY(info.has_value());
        QCOMPARE(info->status, FolderStatus::Online);
        QCOMPARE(info->absPath, m_root + u"/disk1/Filmler"_s);
        QSignalSpy scanned(&m_context->scans(), &ScanService::scanFinished);
        m_context->scans().rescanAll(); // main.cpp
        QVERIFY(scanned.wait(10'000));
        const QList<MediaFileRecord> after = files(folder);
        QCOMPARE(after.size(), before.size());
        for (qsizetype i = 0; i < after.size(); ++i) {
            QCOMPARE(after.at(i).id, before.at(i).id);
            QCOMPARE(after.at(i).movieId, before.at(i).movieId);
        }
    }
};

QTEST_GUILESS_MAIN(TestRemountScan)
#include "tst_remount_scan.moc"
