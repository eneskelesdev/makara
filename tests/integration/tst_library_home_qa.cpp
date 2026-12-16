// SPDX-License-Identifier: GPL-3.0-or-later
// QA for T-016 (US-002, US-003, US-004, US-005): Home's data against the real application graph and the fake TMDB
// server. Covers what the developer tests do not: the archive is never written to while a folder is added, scanned and
// matched (NFR-08); Home's reloads and signals stay on the main thread (DB rule); a pending featured item plays its
// file; out-of-range / empty calls are harmless; an unreachable folder keeps its items on the shelf (US-021 rule);
// a library whose folders hold nothing displayable (only unmatched files, or no video at all) and what Home shows then.
#include "AppContext.h"
#include "AssumeFilesProbe.h"
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "LogCapture.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "platform/SecretStore.h"
#include "ui/HomeViewModel.h"
#include "ui/RecentShelfModel.h"
#include "ui/Router.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QThread>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr int kWaitMs = 30'000;

// Every entry below `root` with its size and modification time (files and directories).
QStringList snapshot(const QString &root)
{
    QStringList out;
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        out.append(u"%1|%2|%3|%4"_s.arg(QDir(root).relativeFilePath(info.absoluteFilePath()))
                       .arg(info.isDir() ? 0 : info.size())
                       .arg(info.lastModified().toMSecsSinceEpoch())
                       .arg(info.permissions().toInt()));
    }
    const QFileInfo self(root);
    out.append(u".|%1"_s.arg(self.lastModified().toMSecsSinceEpoch()));
    out.sort();
    return out;
}

} // namespace

class TestLibraryHomeQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    AssumeFilesProbe m_files;
    std::unique_ptr<FakeTmdbServer> m_server;
    std::unique_ptr<AppContext> m_context;

    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_dir->path() + u"/fs/"_s + relative); }
    QString imagesDir() const { return m_dir->dataFilePath(u"images"_s); }

    void touch(const QString &relative) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(5));
    }

    void build(bool follow)
    {
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database.has_value(), database ? "" : qPrintable(database.error().detail));
        auto secrets = std::make_unique<InMemorySecretStore>();
        secrets->setValues({{SecretStore::kTmdbApiKey.toString(), u"test-key-0000"_s}});
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .clock = &m_clock,
            .probe = &m_files,
            .settingsFile = m_dir->configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanBatchSize = 2,
            .scanAddedFolders = follow,
            .tmdbEndpoints =
                TmdbClient::Endpoints{.apiBase = m_server->apiBaseUrl(), .imageBase = m_server->imageBaseUrl()},
            .secrets = std::move(secrets),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = imagesDir(),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = follow,
        });
        QSignalSpy loaded(&m_context->tmdbKeys(), &TmdbKeyProvider::loadedChanged);
        m_context->tmdbKeys().load();
        QVERIFY(loaded.wait(5'000));
    }

    HomeViewModel &home() const { return m_context->home(); }
    Database &database() const { return m_context->database(); }

    bool settle()
    {
        return QTest::qWaitFor(
            [this] {
                if (!m_context->scans().isIdle() || !m_context->matches().isIdle()) {
                    return false;
                }
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                return m_context->scans().isIdle() && m_context->matches().isIdle() && !home().refreshPending();
            },
            kWaitMs);
    }

    qint64 addFolder(const QString &relative)
    {
        const auto added = m_context->folders().addFolder(QFileInfo(fsPath(relative)).canonicalFilePath());
        return added.has_value() ? added->id : 0;
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
    }

    void cleanup()
    {
        m_context.reset();
        m_server.reset();
        m_dir.reset();
    }

    // NFR-08: adding, scanning and matching a folder (posters downloaded) leaves the archive untouched; images go below
    // the data directory.
    void archiveIsNeverWritten()
    {
        build(true);
        touch(u"arsiv/Filmler/Inception (2010)/Inception (2010).mkv"_s);
        touch(u"arsiv/Filmler/The.Matrix.1999.1080p.BluRay.x264.mkv"_s);
        touch(u"arsiv/Diziler/Breaking.Bad.S01E01.720p.mkv"_s);
        touch(u"arsiv/Diziler/Breaking.Bad.S01E02.720p.mkv"_s);
        touch(u"arsiv/rastgele_video_final2.mp4"_s);
        touch(u"arsiv/notes.txt"_s);
        const QString root = QFileInfo(fsPath(u"arsiv"_s)).canonicalFilePath();
        QTest::qWait(20); // directory mtimes settle before the snapshot
        const QStringList before = snapshot(root);
        QVERIFY(addFolder(u"arsiv"_s) > 0);
        QVERIFY(settle());
        QCOMPARE(home().mode(), u"home"_s);
        QVERIFY(home().itemCount() >= 3);
        // Something was really downloaded (into images/, not into the archive).
        QVERIFY(!QDir(imagesDir()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(!imagesDir().startsWith(root));
        // "Play" and reloads only read.
        m_context->router().start();
        QVERIFY(home().playHero());
        home().refresh();
        QCOMPARE(snapshot(root), before);
    }

    // DB rule: Home reloads on the main thread only; no "foreign thread" refusals while a real scan + match runs.
    void homeFollowsTheLibraryOnTheMainThread()
    {
        build(true);
        for (int i = 0; i < 12; ++i) {
            touch(u"arsiv/Movie Number %1 (%2).mkv"_s.arg(i).arg(1990 + i));
        }
        touch(u"arsiv/Breaking.Bad.S01E01.720p.mkv"_s);
        QThread *const mainThread = QCoreApplication::instance()->thread();
        int offThread = 0;
        int emitted = 0;
        const auto check = [&] {
            ++emitted;
            if (QThread::currentThread() != mainThread) {
                ++offThread;
            }
        };
        connect(&home(), &HomeViewModel::modeChanged, this, check, Qt::DirectConnection);
        connect(&home(), &HomeViewModel::itemCountChanged, this, check, Qt::DirectConnection);
        connect(&home(), &HomeViewModel::homeHeroChanged, this, check, Qt::DirectConnection);
        connect(&home(), &HomeViewModel::scanStateChanged, this, check, Qt::DirectConnection);
        connect(home().recentModel(), &QAbstractItemModel::modelReset, this, check, Qt::DirectConnection);
        connect(home().recentModel(), &QAbstractItemModel::dataChanged, this, check, Qt::DirectConnection);
        LogCapture log(LogCapture::PassThrough::Yes);
        QVERIFY(addFolder(u"arsiv"_s) > 0);
        QVERIFY(settle());
        QVERIFY(emitted > 0);
        QCOMPARE(offThread, 0);
        QVERIFY(!log.contains(u"foreign thread"_s));
        QVERIFY(!log.contains(u"other than its owner"_s));
        QVERIFY(!log.contains(u"cannot read the library"_s));
        QCOMPARE(home().mode(), u"home"_s);
        // The fake TMDB server knows only some titles: the "Movie Number" files end up unmatched (not on the shelf).
        QVERIFY(home().itemCount() >= 1);
        QCOMPARE(home().recentModel()->rowCount(), home().itemCount());
    }

    // AC "Oynat": a pending (not yet matched) featured item plays its file too; a pending series its first episode.
    void pendingHeroPlaysItsFile()
    {
        build(false);
        const QString folderPath = fsPath(u"Filmler"_s);
        QDir().mkpath(folderPath);
        const QString canonical = QFileInfo(folderPath).canonicalFilePath();
        LibraryFixtureBuilder fx(database());
        const qint64 folder = fx.addFolder(canonical);
        QVERIFY(folder > 0);
        m_context->folders().refresh();

        LibraryFixtureBuilder::File movie;
        movie.folderId = folder;
        movie.relPath = u"Dune (2021)/Dune.2021.mkv"_s;
        movie.addedAt = 10;
        movie.parsedTitle = u"Dune"_s;
        movie.parsedYear = 2021;
        QVERIFY(fx.addFile(movie) > 0);
        home().refresh();
        QCOMPARE(home().mode(), u"home"_s);
        QVERIFY(home().homeHero().pending);
        QCOMPARE(home().homeHero().itemId, 0);
        QCOMPARE(home().homeHero().title, u"Dune"_s);
        QCOMPARE(home().homeHero().year, 2021);
        Router &router = m_context->router();
        router.start();
        QVERIFY(!home().openHeroDetails()); // no detail page for a pending item
        QCOMPARE(router.currentPage(), Router::Page::Home);
        QVERIFY(home().playHero());
        QCOMPARE(router.currentPage(), Router::Page::Player);
        QCOMPARE(router.currentProperties().value(u"filePath"_s).toString(), QDir(canonical).filePath(movie.relPath));

        // A pending series added later: the hero, and "Play" opens S01E01 although S01E02 was added first.
        for (const auto &[ep, rel, added] :
             {std::tuple{2, u"Dark/Dark.S01E02.mkv"_s, 20}, std::tuple{1, u"Dark/Dark.S01E01.mkv"_s, 30}}) {
            LibraryFixtureBuilder::File file;
            file.folderId = folder;
            file.relPath = rel;
            file.addedAt = added;
            file.parsedKind = u"episode"_s;
            file.parsedTitle = u"Dark"_s;
            file.parsedSeason = 1;
            file.parsedEpisode = ep;
            file.seriesGroupKey = u"dark"_s;
            QVERIFY(fx.addFile(file) > 0);
        }
        home().refresh();
        QCOMPARE(home().homeHero().kind, u"series"_s);
        QVERIFY(home().homeHero().pending);
        QCOMPARE(home().recentModel()->rowCount(), 2); // two episodes: one poster
        router.start();
        QVERIFY(home().playHero());
        QCOMPARE(router.currentProperties().value(u"filePath"_s).toString(),
                 QDir(canonical).filePath(u"Dark/Dark.S01E01.mkv"_s));
    }

    // Calls from QML with bad input do nothing (no crash, no navigation).
    void badCallsAreHarmless()
    {
        build(false);
        Router &router = m_context->router();
        router.start();
        QVERIFY(!home().openRecent(-1));
        QVERIFY(!home().openRecent(0));
        QVERIFY(!home().openRecent(1'000'000));
        QVERIFY(!home().openHeroDetails());
        QVERIFY(!home().playHero());
        QCOMPARE(router.currentPage(), Router::Page::Home);
    }

    // US-021 / CLAUDE.md: a folder that cannot be reached (disk unplugged) keeps its items on the shelf and as the
    // featured item; Home does not fall back to the setup screen.
    void unreachableFolderKeepsItsItems()
    {
        build(true);
        touch(u"disk/Filmler/Inception (2010).mkv"_s);
        QVERIFY(addFolder(u"disk/Filmler"_s) > 0);
        QVERIFY(settle());
        QCOMPARE(home().mode(), u"home"_s);
        QCOMPARE(home().itemCount(), 1);
        const QString title = home().homeHero().title;

        QVERIFY(QDir(fsPath(u"disk"_s)).removeRecursively());
        m_context->folders().refresh();
        QTRY_VERIFY(!home().refreshPending());
        home().refresh();
        QCOMPARE(home().mode(), u"home"_s);
        QCOMPARE(home().itemCount(), 1);
        QCOMPARE(home().recentModel()->rowCount(), 1);
        QCOMPARE(home().homeHero().title, title);
    }

    // Developer decision 4 (characterization): a folder whose files are all unmatched (or that has no video at all)
    // leaves Home on the setup screen after the scan, although the library has a folder. Kept as a test so a product
    // decision that changes it shows up here.
    void folderWithNothingDisplayableShowsSetup()
    {
        build(true);
        touch(u"belirsiz/rastgele_video_final2.mp4"_s);
        QDir().mkpath(fsPath(u"bos"_s));
        QStringList modes;
        connect(&home(), &HomeViewModel::modeChanged, this, [&] { modes.append(home().mode()); });
        QVERIFY(addFolder(u"belirsiz"_s) > 0);
        QVERIFY(settle());
        QVERIFY(addFolder(u"bos"_s) > 0);
        QVERIFY(settle());
        QCOMPARE(m_context->folders().folders().size(), 2);
        QCOMPARE(home().itemCount(), 0);
        QCOMPARE(home().mode(), u"setup"_s);
        // T-029: the setup screen knows the folders and offers the unmatched file.
        QVERIFY(home().hasFolders());
        QCOMPARE(home().unmatchedCount(), 1);
        // setup -> preparing -> setup, twice.
        QCOMPARE(modes, (QStringList{u"preparing"_s, u"setup"_s, u"preparing"_s, u"setup"_s}));
    }
};

QTEST_MAIN(TestLibraryHomeQa)
#include "tst_library_home_qa.moc"
