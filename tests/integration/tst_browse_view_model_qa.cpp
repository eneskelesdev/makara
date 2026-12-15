// SPDX-License-Identifier: GPL-3.0-or-later
// T-019 QA (US-006): BrowseViewModel checked independently of tst_browse_view_model. Scan and match signals reload the
// filled grids in place (coalesced); a removed folder takes its rows out in place; the sort survives reloads; open()
// follows the sorted row; "Year" puts unknown years last; refresh() never fills an unopened grid.
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/ScanService.h"
#include "ui/BrowseViewModel.h"
#include "ui/GridModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestBrowseViewModelQa : public QObject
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

    // Scan batches and match results (not only folder changes) reload the filled grids, in place and coalesced.
    void scanAndMatchSignalsReloadInPlace()
    {
        addMovie(u"Alpha"_s, 2001, 10);
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QSignalSpy reset(movies, &QAbstractItemModel::modelReset);
        QSignalSpy inserted(movies, &QAbstractItemModel::rowsInserted);

        addMovie(u"Beta"_s, 2002, 20);
        emit m_context->scans().scanStateChanged();
        QVERIFY(browse().refreshPending());
        QTRY_COMPARE(movies->rowCount(), 2);

        addMovie(u"Gamma"_s, 2003, 30);
        emit m_context->matches().matchStateChanged();
        emit m_context->matches().runFinished(true);
        emit m_context->scans().scanStateChanged();
        QTRY_COMPARE(movies->rowCount(), 3);
        QCOMPARE(inserted.count(), 2); // one per coalesced reload
        QCOMPARE(reset.count(), 0);
        QCOMPARE(titles(movies), QStringList({u"Alpha"_s, u"Beta"_s, u"Gamma"_s}));
    }

    // refresh() without any opened grid creates none; a reload keeps the chosen sort.
    void refreshKeepsSortAndCreatesNothing()
    {
        addMovie(u"Alpha"_s, 1999, 10);
        addMovie(u"Beta"_s, 2005, 20);
        browse().refresh();
        QCOMPARE(browse().movies(), nullptr);
        QCOMPARE(browse().series(), nullptr);

        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        movies->setSort(GridModel::Sort::ByYear);
        addMovie(u"Gamma"_s, 2010, 30);
        addMovie(u"Unknown"_s, 0, 40); // no year: after every dated movie
        browse().refresh();
        QCOMPARE(movies->sort(), GridModel::Sort::ByYear);
        QCOMPARE(titles(movies), QStringList({u"Gamma"_s, u"Beta"_s, u"Alpha"_s, u"Unknown"_s}));
        QCOMPARE(browse().series(), nullptr);
    }

    // open() uses the row of the sorted grid (what the user sees), not the insertion order.
    void openFollowsTheSortedRow()
    {
        addMovie(u"Alpha"_s, 1999, 10);
        addMovie(u"Beta"_s, 2005, 20);
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QVERIFY(m_context->router().openBrowse(u"movies"_s));
        movies->setSort(GridModel::Sort::ByRecent);
        QCOMPARE(titles(movies), QStringList({u"Beta"_s, u"Alpha"_s}));
        QVERIFY(browse().open(u"movies"_s, 0));
        QCOMPARE(m_context->router().currentPage(), Router::Page::Movie);
        QCOMPARE(m_context->router().currentProperties().value(u"itemId"_s).toLongLong(),
                 movies->items().at(0).item.itemId);
        QVERIFY(m_context->router().back());
        QCOMPARE(m_context->router().currentPage(), Router::Page::Browse);
    }

    // A folder removed from the library: its rows leave the open grid in place (no reset); other folders stay.
    void removedFolderLeavesInPlace()
    {
        addMovie(u"Alpha"_s, 1999, 10);
        const QString otherPath = QDir(m_dir->path()).filePath(u"Ikinci"_s);
        QVERIFY(QDir().mkpath(otherPath));
        const qint64 keep = m_folderId;
        m_folderId = LibraryFixtureBuilder(database()).addFolder(QFileInfo(otherPath).canonicalFilePath());
        QVERIFY(m_folderId > 0);
        addMovie(u"Beta"_s, 2005, 20);
        m_context->folders().refresh();
        QVERIFY(browse().load(u"movies"_s));
        GridModel *movies = loaded(u"movies"_s);
        QVERIFY(movies);
        QCOMPARE(movies->rowCount(), 2);
        QSignalSpy reset(movies, &QAbstractItemModel::modelReset);
        QSignalSpy removed(movies, &QAbstractItemModel::rowsRemoved);
        QVERIFY(m_context->folders().removeFolder(m_folderId).has_value());
        QTRY_COMPARE(movies->rowCount(), 1);
        QCOMPARE(titles(movies), QStringList({u"Alpha"_s}));
        QCOMPARE(reset.count(), 0);
        QCOMPARE(removed.count(), 1);
        m_folderId = keep;
    }
};

QTEST_MAIN(TestBrowseViewModelQa)
#include "tst_browse_view_model_qa.moc"
