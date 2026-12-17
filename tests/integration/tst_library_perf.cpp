// SPDX-License-Identifier: GPL-3.0-or-later
// T-017 performance (NFR-03, NFR-04) on a 2,000-item library (1,700 movies + 300 series, 5,000 files;
// LibraryFixtureBuilder) with watch states and pending files that join matched items:
//   - first fill of the movie grid model <= 1 s (target <= 200 ms),
//   - all of Home's shelf models <= 2 s (target <= 300 ms),
//   - a sort change of the movie grid <= 300 ms.
// Each measurement runs once to warm the SQLite page cache; the second run is the measured one.
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "ui/BrowseViewModel.h"
#include "ui/GridModel.h"
#include "ui/HomeViewModel.h"
#include "ui/RecentShelfModel.h"

#include <QDir>
#include <QElapsedTimer>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr int kMovies = 1'700;
constexpr int kSeries = 300;
constexpr int kFiles = 5'000;
constexpr qint64 kGridBudgetMs = 1'000;
constexpr qint64 kGridTargetMs = 200;
constexpr qint64 kHomeBudgetMs = 2'000;
constexpr qint64 kHomeTargetMs = 300;
constexpr qint64 kSortBudgetMs = 300;
constexpr qint64 kSearchBudgetMs = 300;
constexpr qint64 kContinueBudgetMs = 100;

} // namespace

class TestLibraryPerf : public QObject
{
    Q_OBJECT

private:
    TempDataDir m_dir;
    std::unique_ptr<AppContext> m_context;

    QString imagesDir() const { return m_dir.dataFilePath(u"images"_s); }

    static void report(const char *what, qint64 elapsed, qint64 target, qint64 budget)
    {
        qInfo().noquote() << u"%1: %2 ms (target %3 ms, budget %4 ms)"_s.arg(QString::fromLatin1(what))
                                 .arg(elapsed)
                                 .arg(target)
                                 .arg(budget);
    }

private slots:
    void initTestCase()
    {
        {
            auto database = Database::open(m_dir.dataFilePath(u"library.sqlite"_s));
            QVERIFY(database.has_value());
            LibraryFixtureBuilder fixture(**database);
            const QString folder = QDir(m_dir.path()).filePath(u"Arsiv"_s);
            QVERIFY(QDir().mkpath(folder));
            const qint64 folderId = fixture.addFolder(QFileInfo(folder).canonicalFilePath());
            QVERIFY(folderId > 0);
            QVERIFY(fixture.buildMatchedLibrary(folderId, kMovies, kSeries, kFiles, 1'700'000'000));
            // Watch states (every 7th file watched, every 5th half-way) and pending files of matched items (one new
            // copy for every 20th movie, one new episode for every 10th series): the joins and look-ups of the grid.
            const QStringList extra{
                u"INSERT INTO playback_state (file_id, position_s, duration_s, watched) SELECT id, NULL, 3000, 1 "
                u"FROM media_files WHERE id % 7 = 0"_s,
                u"INSERT OR IGNORE INTO playback_state (file_id, position_s, duration_s, watched) "
                u"SELECT id, 1500, 3000, 0 FROM media_files WHERE id % 5 = 0"_s,
                u"INSERT INTO media_files (folder_id, rel_path, added_at, parsed_kind, parsed_title, parsed_year, "
                u"match_state) SELECT folder_id, rel_path || '.copy.mkv', added_at + 10000, 'movie', parsed_title, "
                u"parsed_year, 'pending' FROM media_files WHERE parsed_kind = 'movie' AND id % 20 = 0"_s,
                u"INSERT INTO media_files (folder_id, rel_path, added_at, parsed_kind, parsed_title, parsed_season, "
                u"parsed_episode, series_group_key, match_state) SELECT folder_id, rel_path || '.new.mkv', "
                u"added_at + 10000, 'episode', parsed_title, 2, 1, series_group_key, 'pending' FROM media_files "
                u"WHERE parsed_kind = 'episode' AND parsed_episode = 1 AND id % 10 = 0"_s,
            };
            for (const QString &sql : extra) {
                auto done = (*database)->execute(sql);
                QVERIFY2(done, done ? "" : qPrintable(done.error().detail));
            }
        }
        auto database = Database::open(m_dir.dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        m_context = std::make_unique<AppContext>(AppContext::Parts{
            .database = std::move(*database),
            .volumes = std::make_unique<FakeVolumeSource>(),
            .settingsFile = m_dir.configFilePath(u"makara.conf"_s),
            .subtitlesDir = m_dir.dataFilePath(u"subtitles"_s),
            .scanAddedFolders = false,
            .tmdbEndpoints = TmdbClient::Endpoints{.apiBase = QUrl(u"http://127.0.0.1:9/tmdb/3"_s),
                                                   .imageBase = QUrl(u"http://127.0.0.1:9/tmdb-img/"_s)},
            .secrets = std::make_unique<InMemorySecretStore>(),
            .tmdbEnvironmentKey = QString(),
            .imagesDir = imagesDir(),
            .metadataLanguage = [] { return u"en"_s; },
            .autoMatch = false,
        });
    }

    void cleanupTestCase() { m_context.reset(); }

    void movieGridFirstFill()
    {
        qint64 elapsed = -1;
        for (int run = 0; run < 2; ++run) {
            GridModel model(m_context->database(), m_context->folders(), imagesDir());
            model.setCollationLocale(QLocale(QLocale::Turkish, QLocale::Turkey));
            QElapsedTimer timer;
            timer.start();
            QVERIFY(model.reload());
            elapsed = timer.elapsed();
            QCOMPARE(model.rowCount(), kMovies); // pending copies joined their movies
            QVERIFY(model.index(0, 0).data(GridModel::AvailableRole).toBool());
        }
        report("movie grid first fill", elapsed, kGridTargetMs, kGridBudgetMs);
        QVERIFY2(elapsed <= kGridBudgetMs, qPrintable(u"took %1 ms"_s.arg(elapsed)));

        GridModel series(m_context->database(), m_context->folders(), imagesDir());
        series.setMode(GridModel::Mode::Series);
        QElapsedTimer timer;
        timer.start();
        QVERIFY(series.reload());
        report("series grid first fill", timer.elapsed(), kGridTargetMs, kGridBudgetMs);
        QCOMPARE(series.rowCount(), kSeries);
        QVERIFY2(timer.elapsed() <= kGridBudgetMs, qPrintable(u"took %1 ms"_s.arg(timer.elapsed())));
    }

    // T-028: every 7th file is watched, every 5th half-way, so nearly every series and many movies take part.
    void continueWatchingQuery()
    {
        qint64 elapsed = -1;
        for (int run = 0; run < 2; ++run) {
            QElapsedTimer timer;
            timer.start();
            const auto items = LibraryQueries(m_context->database()).continueWatching(20);
            elapsed = timer.elapsed();
            QVERIFY(items.has_value());
            QCOMPARE(items->size(), 20);
        }
        report("Continue watching", elapsed, kContinueBudgetMs, kContinueBudgetMs);
        QVERIFY2(elapsed <= kContinueBudgetMs, qPrintable(u"took %1 ms"_s.arg(elapsed)));
    }

    // Every shelf model of Home that exists so far ("Continue watching", "Recently added" + the item count, genre
    // shelves: three genres per item).
    void homeShelvesFill()
    {
        for (const QString &sql : {
                 u"INSERT INTO genres (tmdb_id, name) WITH RECURSIVE g(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM g"
                 " WHERE i < 20) SELECT i, 'Genre ' || i FROM g"_s,
                 u"INSERT INTO movie_genres (movie_id, genre_id) SELECT id, (id + o.k) % 20 + 1 FROM movies,"
                 " (SELECT 0 AS k UNION SELECT 3 UNION SELECT 7) o"_s,
                 u"INSERT INTO series_genres (series_id, genre_id) SELECT id, (id + o.k) % 20 + 1 FROM series,"
                 " (SELECT 0 AS k UNION SELECT 3 UNION SELECT 7) o"_s,
             }) {
            const auto done = m_context->database().execute(sql);
            QVERIFY2(done.has_value(), done ? "" : qPrintable(done.error().detail));
        }
        qint64 elapsed = -1;
        for (int run = 0; run < 2; ++run) {
            QElapsedTimer timer;
            timer.start();
            HomeViewModel home(m_context->database(), m_context->folders(), m_context->scans(), m_context->matches(),
                               m_context->watchState(), m_context->router(), m_context->playGate(), imagesDir(),
                               HomeViewModel::Options{});
            elapsed = timer.elapsed();
            QCOMPARE(home.recentModel()->rowCount(), 20);
            QCOMPARE(home.genreShelves()->rowCount(), 8);
            QCOMPARE(home.itemCount(), kMovies + kSeries);
        }
        report("Home shelves", elapsed, kHomeTargetMs, kHomeBudgetMs);
        QVERIFY2(elapsed <= kHomeBudgetMs, qPrintable(u"took %1 ms"_s.arg(elapsed)));
    }

    // T-041: results <= 300 ms after a key.
    void search()
    {
        qint64 slowest = 0;
        for (const QString &text : {u"mo"_s, u"mov"_s, u"movie 1"_s, u"zz"_s}) {
            QElapsedTimer timer;
            timer.start();
            m_context->browse().search(text);
            slowest = qMax(slowest, timer.elapsed());
            QCOMPARE(m_context->browse().results()->rowCount() > 0, text != u"zz"_s);
        }
        report("search (slowest)", slowest, kSearchBudgetMs, kSearchBudgetMs);
        QVERIFY2(slowest <= kSearchBudgetMs, qPrintable(u"took %1 ms"_s.arg(slowest)));
    }

    void sortChange()
    {
        GridModel model(m_context->database(), m_context->folders(), imagesDir());
        model.setCollationLocale(QLocale(QLocale::Turkish, QLocale::Turkey));
        QVERIFY(model.reload());
        qint64 slowest = 0;
        for (const GridModel::Sort sort :
             {GridModel::Sort::ByRecent, GridModel::Sort::ByYear, GridModel::Sort::ByTitle, GridModel::Sort::ByYear}) {
            QElapsedTimer timer;
            timer.start();
            model.setSort(sort);
            slowest = qMax(slowest, timer.elapsed());
            QCOMPARE(model.rowCount(), kMovies);
        }
        report("movie grid sort change (slowest)", slowest, kSortBudgetMs, kSortBudgetMs);
        QVERIFY2(slowest <= kSortBudgetMs, qPrintable(u"took %1 ms"_s.arg(slowest)));
    }
};

QTEST_MAIN(TestLibraryPerf)
#include "tst_library_perf.moc"
