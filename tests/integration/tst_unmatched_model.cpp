// SPDX-License-Identifier: GPL-3.0-or-later
// T-029 (US-019): the rows of the Unmatched page on the application graph: which files, reasons, order, extras group,
// offline folders, "Play" with and without a saved position, live updates; no unmatched file on shelves and grids.
#include "AppContext.h"
#include "AssumeFilesProbe.h"
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "library/ScanService.h"
#include "repositories/PlaybackStateRepository.h"
#include "ui/HomeViewModel.h"
#include "ui/PlayGate.h"
#include "ui/Router.h"
#include "ui/UnmatchedModel.h"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestUnmatchedModel : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    AssumeFilesProbe m_files;
    std::unique_ptr<AppContext> m_context;
    QString m_disk;
    QString m_path;
    qint64 m_folder = 0;

    UnmatchedModel &model() const { return m_context->unmatched(); }
    FakeVolumeSource &volumes() const { return dynamic_cast<FakeVolumeSource &>(m_context->volumes()); }

    qint64 addFile(const QString &relPath, const QString &reason, bool extra = false, bool missing = false,
                   const QString &state = u"unmatched"_s) const
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folder;
        file.relPath = relPath;
        file.matchState = state;
        file.parsedKind = reason == u"parse_failed"_s ? u"unknown"_s : u"movie"_s;
        file.isExtra = extra;
        file.missing = missing;
        const qint64 id = LibraryFixtureBuilder(m_context->database()).addFile(file);
        if (!reason.isEmpty()) {
            (void)m_context->database().execute(
                u"UPDATE media_files SET unmatched_reason = '%1' WHERE id = %2"_s.arg(reason).arg(id));
        }
        return id;
    }

    QVariant role(int row, int role) const { return model().data(model().index(row), role); }
    QStringList names() const
    {
        QStringList list;
        for (int row = 0; row < model().rowCount(); ++row) {
            list.append(role(row, UnmatchedModel::ExtrasHeaderRole).toBool()
                            ? u"-"_s
                            : role(row, UnmatchedModel::FileNameRole).toString());
        }
        return list;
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
            .probe = &m_files,
            .settingsFile = m_dir->configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir->dataFilePath(u"subtitles"_s),
            .scanAddedFolders = false,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s),
                                                   .imageBase = QUrl(u"http://127.0.0.1:9/tmdb-img/"_s)},
            .secrets = std::make_unique<InMemorySecretStore>(),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = m_dir->dataFilePath(u"images"_s),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = false,
        });
        QDir().mkpath(m_dir->path() + u"/fs/disk/Filmler"_s);
        m_disk = QFileInfo(m_dir->path() + u"/fs/disk"_s).canonicalFilePath();
        m_path = m_disk + u"/Filmler"_s;
        volumes().mount(FakeVolumeSource::volume(u"1111-AAAA"_s, m_disk, u"ARSIV"_s));
        const auto added = m_context->folders().addFolder(m_path);
        QVERIFY(added.has_value());
        m_folder = added->id;
    }

    void cleanup()
    {
        m_context.reset();
        m_dir.reset();
    }

    void rowsAndReasons()
    {
        addFile(u"b/final2.mp4"_s, u"parse_failed"_s);
        addFile(u"a.mkv"_s, u"ambiguous"_s);
        addFile(u"c.mkv"_s, u"no_result"_s);
        addFile(u"gone.mkv"_s, u"no_result"_s, false, true);
        addFile(u"waiting.mkv"_s, {}, false, false, u"pending"_s);
        QCOMPARE(model().rowCount(), 0); // nothing before the page asks
        model().load();
        QCOMPARE(names(), (QStringList{u"a.mkv"_s, u"final2.mp4"_s, u"c.mkv"_s}));
        QCOMPARE(model().fileCount(), 3);
        QCOMPARE(role(0, UnmatchedModel::ReasonRole).toString(), u"ambiguous"_s);
        QCOMPARE(role(1, UnmatchedModel::ReasonRole).toString(), u"unparsed"_s);
        QCOMPARE(role(2, UnmatchedModel::ReasonRole).toString(), u"noresult"_s);
        QCOMPARE(role(0, UnmatchedModel::FolderPathRole).toString(), m_path);
        QCOMPARE(role(1, UnmatchedModel::FolderPathRole).toString(), m_path + u"/b"_s);
        QVERIFY(role(0, UnmatchedModel::AvailableRole).toBool());

        // Not on the shelves and grids (the pending one is).
        const LibraryQueries queries(m_context->database());
        QCOMPARE(queries.shelfItemCount().value(), 1);
        QCOMPARE(queries.recentlyAdded(20)->size(), 1);
        QCOMPARE(queries.gridItems(ShelfItem::Kind::Movie)->size(), 1);
    }

    void extrasAreAClosedGroup()
    {
        addFile(u"trailer.mkv"_s, u"parse_failed"_s, true);
        addFile(u"x.mkv"_s, u"no_result"_s);
        model().load();
        QCOMPARE(names(), (QStringList{u"x.mkv"_s, u"-"_s}));
        QCOMPARE(model().fileCount(), 1);
        QCOMPARE(model().extraCount(), 1);
        QSignalSpy reset(&model(), &QAbstractItemModel::modelReset);
        model().setExtrasShown(true);
        QCOMPARE(names(), (QStringList{u"x.mkv"_s, u"-"_s, u"trailer.mkv"_s}));
        QCOMPARE(role(2, UnmatchedModel::ReasonRole).toString(), QString());
        model().setExtrasShown(false);
        QCOMPARE(names(), (QStringList{u"x.mkv"_s, u"-"_s}));
        QCOMPARE(reset.size(), 0);
        m_context->home().refresh();
        QCOMPARE(m_context->home().unmatchedCount(), 1);
    }

    void playWithoutAMatch()
    {
        const qint64 file = addFile(u"b/final2.mp4"_s, u"parse_failed"_s);
        model().load();
        Router &router = m_context->router();
        router.start();
        QVERIFY(model().play(file));
        QCOMPARE(router.currentPage(), Router::Page::Player);
        QCOMPARE(router.currentProperties().value(u"fileId"_s).toLongLong(), file);
        QCOMPARE(router.currentProperties().value(u"filePath"_s).toString(), m_path + u"/b/final2.mp4"_s);
        QCOMPARE(router.currentProperties().value(u"startPosition"_s).toDouble(), 0.0);
        router.back();

        QVERIFY(PlaybackStateRepository(m_context->database(), m_clock).savePosition(file, 600.0, 3000.0));
        model().refresh();
        QCOMPARE(role(0, UnmatchedModel::SavedPositionRole).toDouble(), 600.0);
        QVERIFY(model().play(file));
        QCOMPARE(router.currentProperties().value(u"startPosition"_s).toDouble(), 600.0);
        router.back();
        QVERIFY(!model().play(0));
        QVERIFY(!model().play(9999));
    }

    void offlineFilesStay()
    {
        const qint64 file = addFile(u"x.mkv"_s, u"no_result"_s);
        model().load();
        m_context->router().start();
        QVERIFY(volumes().unmount(m_disk));
        QTRY_VERIFY(!role(0, UnmatchedModel::AvailableRole).toBool());
        QCOMPARE(model().rowCount(), 1);
        QCOMPARE(role(0, UnmatchedModel::FolderPathRole).toString(), m_path);
        QVERIFY(model().play(file)); // asks for the disk
        QCOMPARE(m_context->playGate().state(), u"waiting"_s);
        QCOMPARE(m_context->router().currentPage(), Router::Page::Home);
    }

    // After a scan signal: the matched file leaves, the others stay where they are; the badge number follows.
    void followsTheLibrary()
    {
        QList<qint64> files;
        for (int i = 0; i < 5; ++i) {
            files.append(addFile(u"%1.mkv"_s.arg(i), u"no_result"_s));
        }
        model().load();
        m_context->home().refresh();
        QCOMPARE(m_context->home().unmatchedCount(), 5);
        QSignalSpy reset(&model(), &QAbstractItemModel::modelReset);
        QSignalSpy badge(&m_context->home(), &HomeViewModel::unmatchedCountChanged);
        QVERIFY(m_context->database().execute(
            u"UPDATE media_files SET match_state = 'matched', unmatched_reason = NULL WHERE id = %1"_s.arg(
                files.at(1))));
        emit m_context->scans().scanStateChanged();
        QTRY_COMPARE(names(), (QStringList{u"0.mkv"_s, u"2.mkv"_s, u"3.mkv"_s, u"4.mkv"_s}));
        QCOMPARE(reset.size(), 0);
        QTRY_COMPARE(badge.size(), 1);
        QCOMPARE(m_context->home().unmatchedCount(), 4);
    }

    // The setup screen's facts: is there a folder, connected or not, and how many files have no match.
    void setupFacts()
    {
        HomeViewModel &home = m_context->home();
        home.refresh();
        QCOMPARE(home.mode(), u"setup"_s); // a folder without videos
        QVERIFY(home.hasFolders());
        QCOMPARE(home.unmatchedCount(), 0);
        addFile(u"x.mkv"_s, u"no_result"_s);
        addFile(u"trailer.mkv"_s, u"parse_failed"_s, true);
        home.refresh();
        QCOMPARE(home.mode(), u"setup"_s);
        QCOMPARE(home.unmatchedCount(), 1);
        QVERIFY(volumes().unmount(m_disk)); // offline: the same
        QTRY_VERIFY(!home.refreshPending());
        home.refresh();
        QCOMPARE(home.mode(), u"setup"_s);
        QVERIFY(home.hasFolders());
        QCOMPARE(home.unmatchedCount(), 1);
        QVERIFY(m_context->folders().removeFolder(m_folder));
        home.refresh();
        QVERIFY(!home.hasFolders());
        QCOMPARE(home.unmatchedCount(), 0);
    }
};

QTEST_MAIN(TestUnmatchedModel)
#include "tst_unmatched_model.moc"
