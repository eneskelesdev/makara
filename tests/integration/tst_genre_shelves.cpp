// SPDX-License-Identifier: GPL-3.0-or-later
// T-040 (US-028): LibraryQueries::genreShelves / genreItems / genreName. Movies and series of a genre together, at
// least 3 items, most items first (ties by name), 8 shelves of the 20 newest items, no unmatched / pending / missing /
// extra files; GenreShelvesModel keeps a genre's poster model over refreshes; the genre grid of BrowseViewModel.
#include "AppContext.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "ui/BrowseViewModel.h"
#include "ui/GenreShelvesModel.h"
#include "ui/GridModel.h"
#include "ui/HomeViewModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QFileInfo>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestGenreShelves : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<AppContext> m_context;
    qint64 m_folderId = 0;
    int m_time = 0;

    Database &database() const { return m_context->database(); }
    LibraryQueries queries() const { return LibraryQueries(database()); }

    void exec(const QString &sql) const
    {
        const auto done = database().execute(sql);
        QVERIFY2(done.has_value(), done ? "" : qPrintable(done.error().detail));
    }

    void genre(int id, const QString &name) const
    {
        exec(u"INSERT INTO genres (tmdb_id, name) VALUES (%1, '%2')"_s.arg(id).arg(name));
    }

    LibraryFixtureBuilder::File file(const QString &title)
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.addedAt = ++m_time;
        file.relPath = u"%1-%2.mkv"_s.arg(title).arg(m_time);
        file.matchState = u"matched"_s;
        file.parsedTitle = title;
        return file;
    }

    // A matched movie; later ones are newer.
    qint64 movie(const QString &title, const QList<int> &genres, bool missing = false, bool extra = false)
    {
        LibraryFixtureBuilder builder(database());
        const qint64 id = builder.addMovie(title, 2000);
        for (const int genreId : genres) {
            exec(u"INSERT INTO movie_genres (movie_id, genre_id) VALUES (%1, %2)"_s.arg(id).arg(genreId));
        }
        LibraryFixtureBuilder::File f = file(title);
        f.movieId = id;
        f.missing = missing;
        f.isExtra = extra;
        (void)builder.addFile(f);
        return id;
    }

    qint64 series(const QString &title, const QList<int> &genres)
    {
        LibraryFixtureBuilder builder(database());
        const qint64 id = builder.addSeries(title, 2010);
        for (const int genreId : genres) {
            exec(u"INSERT INTO series_genres (series_id, genre_id) VALUES (%1, %2)"_s.arg(id).arg(genreId));
        }
        for (int e = 1; e <= 2; ++e) {
            LibraryFixtureBuilder::File f = file(title);
            f.parsedKind = u"episode"_s;
            f.seriesGroupKey = title.toLower();
            f.episodeId = builder.addEpisode(id, 1, e);
            (void)builder.addFile(f);
        }
        return id;
    }

    static QStringList titles(const QList<ShelfItem> &items)
    {
        QStringList out;
        for (const ShelfItem &item : items) {
            out.append(item.title);
        }
        return out;
    }

private slots:
    void init()
    {
        m_time = 0;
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
        m_context->folders().refresh();
        m_context->router().start();
    }

    void cleanup()
    {
        m_context.reset();
        m_dir.reset();
    }

    void shelvesNeedThreeItemsAndAreSortedBySize()
    {
        genre(18, u"Dram"_s);
        genre(878, u"Bilim Kurgu"_s);
        genre(53, u"Gerilim"_s);
        genre(35, u"Komedi"_s);
        movie(u"A"_s, {18, 878});
        movie(u"B"_s, {18, 878, 35});
        movie(u"C"_s, {18, 878, 53});
        movie(u"D"_s, {53, 35});
        series(u"Show"_s, {18, 53});
        // Not on a shelf: they would be the third comedy.
        movie(u"Gone"_s, {35}, true);
        movie(u"Extra"_s, {35}, false, true);
        LibraryFixtureBuilder::File pending = file(u"Pending"_s);
        pending.matchState = u"pending"_s;
        QVERIFY(LibraryFixtureBuilder(database()).addFile(pending) > 0);

        const auto shelves = queries().genreShelves();
        QVERIFY2(shelves.has_value(), shelves ? "" : qPrintable(shelves.error().detail));
        QCOMPARE(shelves->size(), 3);
        QCOMPARE(shelves->at(0).name, u"Dram"_s); // 4 items, a series once
        QCOMPARE(shelves->at(0).itemCount, 4);
        QCOMPARE(titles(shelves->at(0).items), (QStringList{u"Show"_s, u"C"_s, u"B"_s, u"A"_s}));
        QCOMPARE(shelves->at(0).items.constFirst().kind, ShelfItem::Kind::Series);
        QCOMPARE(shelves->at(1).name, u"Bilim Kurgu"_s); // 3 each: by name
        QCOMPARE(shelves->at(2).name, u"Gerilim"_s);
        QCOMPARE(*queries().genreName(53), u"Gerilim"_s);
        QCOMPARE(*queries().genreName(1), QString());
    }

    void atMostEightShelvesOfTwentyItems()
    {
        QList<int> all;
        for (int id = 1; id <= 10; ++id) {
            genre(id, u"Genre %1"_s.arg(id));
            all.append(id);
        }
        for (int i = 0; i < 22; ++i) {
            movie(u"M%1"_s.arg(i), i < 3 ? all : QList<int>{10});
        }
        const auto shelves = queries().genreShelves();
        QVERIFY(shelves.has_value());
        QCOMPARE(shelves->size(), 8);
        QCOMPARE(shelves->constFirst().genreId, 10);
        QCOMPARE(shelves->constFirst().itemCount, 22);
        QCOMPARE(shelves->constFirst().items.size(), 20);
        QCOMPARE(shelves->constFirst().items.constFirst().title, u"M21"_s);
        QCOMPARE(queries().genreItems(10)->size(), 22);
    }

    void homeKeepsTheShelfModelOfAGenre()
    {
        genre(18, u"Dram"_s);
        genre(53, u"Gerilim"_s);
        for (int i = 0; i < 3; ++i) {
            movie(u"M%1"_s.arg(i), {18, 53});
        }
        const qint64 show = series(u"Show"_s, {18});
        HomeViewModel &home = m_context->home();
        home.refresh();
        GenreShelvesModel *shelves = home.genreShelves();
        QCOMPARE(shelves->rowCount(), 2);
        const RecentShelfModel *drama = shelves->shelf(18);
        QVERIFY(drama);
        QCOMPARE(drama->rowCount(), 4);
        QVERIFY(drama->items().constFirst().available);

        QVERIFY(home.openGenreItem(18, 0));
        QCOMPARE(m_context->router().currentProperties().value(u"itemId"_s).toLongLong(), show);
        QVERIFY(!home.openGenreItem(18, 99));
        QVERIFY(!home.openGenreItem(1, 0));

        // Another language and a new order; the poster model stays.
        exec(u"UPDATE genres SET name = 'Drama' WHERE tmdb_id = 18"_s);
        movie(u"New"_s, {53});
        movie(u"Newer"_s, {53});
        home.refresh();
        QCOMPARE(shelves->index(0).data(GenreShelvesModel::NameRole).toString(), u"Gerilim"_s);
        QCOMPARE(shelves->index(1).data(GenreShelvesModel::NameRole).toString(), u"Drama"_s);
        QCOMPARE(shelves->shelf(18), drama);

        exec(u"DELETE FROM movie_genres WHERE genre_id = 18"_s);
        home.refresh();
        QCOMPARE(shelves->rowCount(), 1);
        QVERIFY(!shelves->shelf(18));
    }

    void genreGrid()
    {
        genre(18, u"Dram"_s);
        genre(53, u"Gerilim"_s);
        movie(u"Beta"_s, {18});
        movie(u"Other"_s, {53});
        series(u"Alpha"_s, {18});
        BrowseViewModel &browse = m_context->browse();
        QVERIFY(!browse.load(u"genre"_s, u"Dram"_s));
        QVERIFY(browse.load(u"genre"_s, u"18"_s));
        QCOMPARE(browse.genreName(), u"Dram"_s);
        QTRY_VERIFY(browse.genre());
        const auto gridTitles = [&browse] {
            QStringList out;
            for (const GridItem &grid : browse.genre()->items()) {
                out.append(grid.item.title);
            }
            return out;
        };
        QCOMPARE(gridTitles(), (QStringList{u"Alpha"_s, u"Beta"_s}));
        QVERIFY(browse.open(u"genre"_s, 0));
        QCOMPARE(m_context->router().currentPage(), Router::Page::Series);

        QVERIFY(browse.load(u"genre"_s, u"53"_s));
        QCOMPARE(browse.genreName(), u"Gerilim"_s);
        QCOMPARE(gridTitles(), QStringList{u"Other"_s});
        movie(u"Another"_s, {53});
        browse.refresh();
        QCOMPARE(gridTitles(), (QStringList{u"Another"_s, u"Other"_s}));
    }
};

QTEST_MAIN(TestGenreShelves)
#include "tst_genre_shelves.moc"
