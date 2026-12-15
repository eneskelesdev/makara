// SPDX-License-Identifier: GPL-3.0-or-later
// T-019 (US-006): BrowseViewModel, the view-model of the Movies / TV Shows grids. The first fill is queued (the page
// shows its skeleton first) and happens once per session; a page's sort choice stays on its model; filled grids follow
// library changes in place; open() navigates to the detail page of matched items only.
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "ui/BrowseViewModel.h"
#include "ui/GridModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestBrowseViewModel : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<AppContext> m_context;
    qint64 m_folderId = 0;

    BrowseViewModel &browse() const { return m_context->browse(); }
    Database &database() const { return m_context->database(); }

    static QStringList titles(const GridModel *model)
    {
        QStringList out;
        for (const GridItem &grid : model->items()) {
            out.append(grid.item.title);
        }
        return out;
    }

    void addMovie(const QString &title, int year, qint64 addedAt, bool pending = false)
    {
        LibraryFixtureBuilder builder(database());
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = u"%1-%2.mkv"_s.arg(title).arg(addedAt);
        file.addedAt = addedAt;
        file.parsedTitle = title;
        file.parsedYear = year;
        if (!pending) {
            file.matchState = u"matched"_s;
            file.movieId = builder.addMovie(title, year);
            QVERIFY(*file.movieId > 0);
        }
        QVERIFY(builder.addFile(file) > 0);
    }

    void addSeries(const QString &title, int year, qint64 addedAt)
    {
        LibraryFixtureBuilder builder(database());
        const qint64 series = builder.addSeries(title, year);
        QVERIFY(series > 0);
        for (int e = 1; e <= 2; ++e) {
            LibraryFixtureBuilder::File file;
            file.folderId = m_folderId;
            file.relPath = u"%1/S01E%2.mkv"_s.arg(title).arg(e);
            file.addedAt = addedAt + e;
            file.matchState = u"matched"_s;
            file.parsedKind = u"episode"_s;
            file.parsedTitle = title;
            file.parsedSeason = 1;
            file.parsedEpisode = e;
            file.seriesGroupKey = title.toLower();
            file.episodeId = builder.addEpisode(series, 1, e);
            QVERIFY(builder.addFile(file) > 0);
        }
    }

    // Waits for the queued first fill of `mode`.
    GridModel *loaded(const QString &mode)
    {
        if (!browse().model(mode)) {
            QSignalSpy filled(&browse(), &BrowseViewModel::modelsChanged);
            if (!filled.wait(5'000)) {
                return nullptr;
            }
        }
        return browse().model(mode);
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        auto opened = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(opened.has_value());
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*opened),
            .volumes = std::make_unique<FakeVolumeSource>(),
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
        const QString folder = QDir(m_dir->path()).filePath(u"Arsiv"_s);
        QVERIFY(QDir().mkpath(folder));
        m_folderId = LibraryFixtureBuilder(database()).addFolder(QFileInfo(folder).canonicalFilePath());
        QVERIFY(m_folderId > 0);
        m_context->folders().refresh();
        m_context->router().start();
    }

    void cleanup()
    {
        m_context.reset();
        m_dir.reset();
    }

    void unknownModesHaveNoGrid()
    {
        QVERIFY(!browse().load(u"genre"_s));
        QVERIFY(!browse().load(u"search"_s));
        QVERIFY(!browse().load(u"bogus"_s));
        QCOMPARE(browse().model(u"genre"_s), nullptr);
        QVERIFY(!browse().open(u"search"_s, 0));
    }

    // The grid appears one event loop turn after load(): the page shows its skeleton meanwhile.
    void firstFillIsQueuedAndHappensOnce()
    {
        addMovie(u"Beta"_s, 2001, 10);
        addMovie(u"Alpha"_s, 1999, 20);
        addSeries(u"Show"_s, 2010, 30);
        QCOMPARE(browse().movies(), nullptr);
        QCOMPARE(browse().series(), nullptr);

        QSignalSpy filled(&browse(), &BrowseViewModel::modelsChanged);
        QVERIFY(browse().load(u"movies"_s));
        QVERIFY(browse().load(u"movies"_s)); // a second request while pending: one fill
        QCOMPARE(browse().movies(), nullptr);
        QVERIFY(filled.wait(5'000));
        QCOMPARE(filled.count(), 1);
        GridModel *movies = browse().movies();
        QVERIFY(movies);
        QVERIFY(movies->loaded());
        QCOMPARE(movies->mode(), GridModel::Mode::Movies);
        QCOMPARE(titles(movies), QStringList({u"Alpha"_s, u"Beta"_s}));
        QCOMPARE(browse().series(), nullptr); // not asked for

        // Loading again keeps the same model (no new fill).
        QVERIFY(browse().load(u"movies"_s));
        QTest::qWait(10);
        QCOMPARE(filled.count(), 1);
        QCOMPARE(browse().movies(), movies);

        QVERIFY(browse().load(u"series"_s));
        GridModel *series = loaded(u"series"_s);
        QVERIFY(series);
        QCOMPARE(series->mode(), GridModel::Mode::Series);
        QCOMPARE(titles(series), QStringList({u"Show"_s})); // one row per series
        QCOMPARE(browse().movies(), movies);
    }

    // The sort choice lives on the page's model for the session; each page has its own.
    void sortIsRememberedPerPage()
    {
        addMovie(u"Alpha"_s, 1999, 30);
        addMovie(u"Beta"_s, 2005, 10);
        addMovie(u"Gamma"_s, 2001, 20);
        addSeries(u"Show A"_s, 2010, 40);
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QCOMPARE(movies->sort(), GridModel::Sort::ByTitle);
        movies->setSort(GridModel::Sort::ByYear);
        QCOMPARE(titles(movies), QStringList({u"Beta"_s, u"Gamma"_s, u"Alpha"_s}));
        movies->setSort(GridModel::Sort::ByRecent);
        QCOMPARE(titles(movies), QStringList({u"Alpha"_s, u"Gamma"_s, u"Beta"_s}));

        QVERIFY(browse().load(u"series"_s));
        GridModel *series = loaded(u"series"_s);
        QVERIFY(series);
        QCOMPARE(series->sort(), GridModel::Sort::ByTitle);

        // The page is created again (tab change): same model, same sort; a library change keeps it too.
        QVERIFY(browse().load(u"movies"_s));
        QCOMPARE(browse().movies()->sort(), GridModel::Sort::ByRecent);
        addMovie(u"Delta"_s, 2020, 50);
        browse().refresh();
        QCOMPARE(titles(movies), QStringList({u"Delta"_s, u"Alpha"_s, u"Gamma"_s, u"Beta"_s}));
    }

    // Library changes (here: a folder change) reload the filled grids in place, coalesced into one event loop turn.
    void filledGridsFollowTheLibrary()
    {
        for (int i = 0; i < 10; ++i) {
            addMovie(u"Movie %1"_s.arg(i), 1990 + i, 10 + i);
        }
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QCOMPARE(movies->rowCount(), 10);
        QSignalSpy reset(movies, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(movies, &QAbstractItemModel::rowsInserted);

        addMovie(u"Alpha"_s, 2001, 100);
        m_context->folders().refresh(); // nothing changed: no reload scheduled
        emit m_context->folders().foldersChanged();
        emit m_context->folders().foldersChanged();
        QVERIFY(browse().refreshPending());
        QTRY_COMPARE(movies->rowCount(), 11);
        QVERIFY(!browse().refreshPending());
        QCOMPARE(reset.count(), 0); // in place
        QCOMPARE(inserted.count(), 1);
        // The never shown series grid is not filled by library changes.
        QCOMPARE(browse().series(), nullptr);
    }

    void openNavigatesToDetails()
    {
        addMovie(u"Alpha"_s, 1999, 10);
        addMovie(u"Waiting"_s, 2003, 20, true);
        addSeries(u"Show"_s, 2010, 30);
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QCOMPARE(titles(movies), QStringList({u"Alpha"_s, u"Waiting"_s}));
        QVERIFY(m_context->router().openBrowse(u"movies"_s));

        QVERIFY(browse().open(u"movies"_s, 0));
        QCOMPARE(m_context->router().currentPage(), Router::Page::Movie);
        QCOMPARE(m_context->router().currentProperties().value(u"itemId"_s).toLongLong(),
                 movies->items().at(0).item.itemId);
        QVERIFY(m_context->router().back());

        // Pending (no detail page yet) and rows out of range do nothing.
        QVERIFY(!browse().open(u"movies"_s, 1));
        QVERIFY(!browse().open(u"movies"_s, 2));
        QVERIFY(!browse().open(u"movies"_s, -1));
        QCOMPARE(m_context->router().currentPage(), Router::Page::Browse);
        // A grid that is not filled yet has no rows.
        QVERIFY(!browse().open(u"series"_s, 0));

        QVERIFY(browse().load(u"series"_s));
        GridModel *series = loaded(u"series"_s);
        QVERIFY(series);
        QVERIFY(browse().open(u"series"_s, 0));
        QCOMPARE(m_context->router().currentPage(), Router::Page::Series);
        QCOMPARE(m_context->router().currentProperties().value(u"itemId"_s).toLongLong(),
                 series->items().at(0).item.itemId);
    }
};

QTEST_MAIN(TestBrowseViewModel)
#include "tst_browse_view_model.moc"
