// SPDX-License-Identifier: GPL-3.0-or-later
// T-017 (US-005, US-006, US-008, US-017, US-021): LibraryQueries' grid and detail queries and the browsing models.
// GridModel rows and roles (one row per series, pending items, no unmatched / extra / missing files), the three sorts
// (title with the interface language's collation, recently added, year), in-place reloads (dataChanged / inserted rows,
// reset only on a mode or sort change), `available` following FolderService::statusChanged; SeriesDetailModel
// seasons (specials last) and EpisodeListModel rows (episodes on disk only); MovieDetailModel; a pending file of a
// matched item joins that item (T-016 review); the v4 browse indexes are used.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "platform/FileSystemProbe.h"
#include "ui/EpisodeListModel.h"
#include "ui/GridModel.h"
#include "ui/MovieDetailModel.h"
#include "ui/SeriesDetailModel.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QUrl>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kArsivUuid = u"7C1E4B2A-93F0-4D6E-B8A1-2F5C90D13E77"_s;

QString describe(const Error &error)
{
    return QString::fromLatin1(errorCodeName(error.code)) + u": "_s + error.detail;
}

QStringList titles(const QAbstractItemModel &model)
{
    QStringList list;
    for (int row = 0; row < model.rowCount(); ++row) {
        list.append(model.index(row, 0).data(GridModel::TitleRole).toString());
    }
    return list;
}

QVariant role(const QAbstractItemModel &model, int row, int roleId)
{
    return model.index(row, 0).data(roleId);
}

} // namespace

class TestLibraryQueries : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_folders;
    qint64 m_folderId = 0;   // path mode, always online
    qint64 m_diskFolder = 0; // on the fake disk "ARSIV" (uuid mode), online while mounted
    qint64 m_nextAdded = 1'000;

    QString imagesDir() const { return m_dir->dataFilePath(u"images"_s); }
    LibraryFixtureBuilder fixture() const { return LibraryFixtureBuilder(*m_database); }
    LibraryQueries queries() const { return LibraryQueries(*m_database); }

    void exec(const QString &sql) const
    {
        auto done = m_database->execute(sql);
        QVERIFY2(done, done ? "" : qPrintable(describe(done.error()) + u" in "_s + sql));
    }

    qint64 movieFile(qint64 movieId, const QString &relPath, qint64 folderId = 0, std::optional<qint64> size = {})
    {
        return fixture().addFile({.folderId = folderId == 0 ? m_folderId : folderId,
                                  .relPath = relPath,
                                  .addedAt = m_nextAdded++,
                                  .matchState = u"matched"_s,
                                  .parsedKind = u"movie"_s,
                                  .parsedTitle = relPath,
                                  .movieId = movieId,
                                  .sizeBytes = size});
    }

    qint64 movie(const QString &title, std::optional<int> year, qint64 folderId = 0)
    {
        const qint64 id = fixture().addMovie(title, year, u"posters/%1.jpg"_s.arg(title));
        movieFile(id, title + u".mkv"_s, folderId);
        return id;
    }

    qint64 episodeFile(qint64 seriesId, int season, int episode, qint64 folderId = 0,
                       const QString &groupKey = u"show"_s)
    {
        const qint64 episodeId = fixture().addEpisode(seriesId, season, episode);
        return fixture().addFile({.folderId = folderId == 0 ? m_folderId : folderId,
                                  .relPath = u"Show %1/S%2E%3.mkv"_s.arg(seriesId).arg(season).arg(episode),
                                  .addedAt = m_nextAdded++,
                                  .matchState = u"matched"_s,
                                  .parsedKind = u"episode"_s,
                                  .parsedTitle = u"Show"_s,
                                  .parsedSeason = season,
                                  .parsedEpisode = episode,
                                  .seriesGroupKey = groupKey,
                                  .episodeId = episodeId});
    }

    void playback(qint64 fileId, std::optional<double> position, double duration, bool watched)
    {
        exec(
            u"INSERT OR REPLACE INTO playback_state (file_id, position_s, duration_s, watched) VALUES (%1, %2, %3, %4)"_s
                .arg(fileId)
                .arg(position ? QString::number(*position) : u"NULL"_s)
                .arg(duration)
                .arg(watched ? 1 : 0));
    }

    std::unique_ptr<GridModel> grid(GridModel::Mode mode, GridModel::Sort sort = GridModel::Sort::ByTitle)
    {
        auto model = std::make_unique<GridModel>(*m_database, *m_folders, imagesDir());
        model->setMode(mode);
        model->setSort(sort);
        model->setCollationLocale(QLocale(QLocale::Turkish, QLocale::Turkey));
        return model;
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs/arsiv/Filmler"_s);
        QDir().mkpath(m_dir->path() + u"/fs/home/Filmler"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_volumes->mount(FakeVolumeSource::volume(kArsivUuid, m_root + u"/arsiv"_s, u"ARSIV"_s));
        m_folders = std::make_unique<FolderService>(
            *m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
            FolderService::Options{.subtitlesDir = m_dir->dataFilePath(u"subtitles"_s)});
        auto home = m_folders->addFolder(m_root + u"/home/Filmler"_s);
        auto disk = m_folders->addFolder(m_root + u"/arsiv/Filmler"_s);
        QVERIFY(home && disk);
        m_folderId = home->id;
        m_diskFolder = disk->id;
        QCOMPARE(m_folders->folder(m_diskFolder)->identityMode, FolderIdentityMode::Uuid);
        QCOMPARE(m_folders->folder(m_diskFolder)->status, FolderStatus::Online);
    }

    void cleanup()
    {
        m_folders.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 1 + AC 3: roles; movies only in the movie grid, pending movies with matchPending; unmatched, extras and
    // missing files nowhere.
    void movieGridRowsAndRoles()
    {
        const qint64 alien = movie(u"Alien"_s, 1979);
        exec(u"UPDATE movies SET poster_file = 'posters/alien.jpg' WHERE id = %1"_s.arg(alien));
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Bekleyen (2020).mkv"_s,
                           .addedAt = m_nextAdded++,
                           .parsedTitle = u"Bekleyen"_s,
                           .parsedYear = 2020});
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"bozuk.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"unmatched"_s,
                           .parsedKind = u"unknown"_s});
        const qint64 gone = fixture().addMovie(u"Gone"_s, 2001);
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Gone.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"matched"_s,
                           .movieId = gone,
                           .missing = true});
        const qint64 extraOnly = fixture().addMovie(u"Trailer Only"_s, 2002);
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Trailer.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"matched"_s,
                           .movieId = extraOnly,
                           .isExtra = true});
        const qint64 show = fixture().addSeries(u"Show"_s, 2010);
        episodeFile(show, 1, 1);

        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(!model->loaded());
        QVERIFY(model->reload());
        QVERIFY(model->loaded());
        QCOMPARE(titles(*model), (QStringList{u"Alien"_s, u"Bekleyen"_s}));
        QCOMPARE(model->property("count").toInt(), 2);

        const QHash<int, QByteArray> names = model->roleNames();
        for (const char *name :
             {"itemId", "kind", "title", "year", "posterUrl", "watched", "progress", "available", "matchPending"}) {
            QVERIFY2(names.values().contains(QByteArray(name)), name);
        }
        QCOMPARE(role(*model, 0, GridModel::ItemIdRole).toLongLong(), alien);
        QCOMPARE(role(*model, 0, GridModel::KindRole).toString(), u"movie"_s);
        QCOMPARE(role(*model, 0, GridModel::YearRole).toInt(), 1979);
        QCOMPARE(role(*model, 0, GridModel::PosterUrlRole).toString(),
                 QUrl::fromLocalFile(QDir(imagesDir()).filePath(u"posters/alien.jpg"_s)).toString());
        QCOMPARE(role(*model, 0, GridModel::MatchPendingRole).toBool(), false);
        QCOMPARE(role(*model, 0, GridModel::AvailableRole).toBool(), true);
        QCOMPARE(role(*model, 1, GridModel::ItemIdRole).toLongLong(), 0);
        QCOMPARE(role(*model, 1, GridModel::MatchPendingRole).toBool(), true);
        QCOMPARE(role(*model, 1, GridModel::YearRole).toInt(), 2020);
        QCOMPARE(role(*model, 1, GridModel::PosterUrlRole).toString(), QString()); // placeholder
    }

    // AC 1: a series is one row however many episodes it has; pending episodes are one row per series group.
    void seriesGridOneRowPerSeries()
    {
        const qint64 show = fixture().addSeries(u"Show"_s, 2010);
        for (int e = 1; e <= 5; ++e) {
            episodeFile(show, 1, e);
        }
        episodeFile(show, 2, 1);
        for (int e = 1; e <= 3; ++e) {
            fixture().addFile({.folderId = m_folderId,
                               .relPath = u"Yeni/S01E%1.mkv"_s.arg(e),
                               .addedAt = m_nextAdded++,
                               .parsedKind = u"episode"_s,
                               .parsedTitle = u"Yeni"_s,
                               .parsedSeason = 1,
                               .parsedEpisode = e,
                               .seriesGroupKey = u"yeni"_s});
        }
        movie(u"Alien"_s, 1979);

        auto model = grid(GridModel::Mode::Series);
        QVERIFY(model->reload());
        QCOMPARE(titles(*model), (QStringList{u"Show"_s, u"Yeni"_s}));
        QCOMPARE(role(*model, 0, GridModel::KindRole).toString(), u"series"_s);
        QCOMPARE(role(*model, 0, GridModel::ItemIdRole).toLongLong(), show);
        QCOMPARE(role(*model, 1, GridModel::MatchPendingRole).toBool(), true);
    }

    // AC 2: title order follows the interface language's collation (Turkish: C < Ç, I < İ; numbers by value).
    void sortsByTitleWithInterfaceCollation()
    {
        for (const QString &title : {u"Zeytin"_s, u"Çiçek"_s, u"Cuma"_s, u"İnci"_s, u"Ilık"_s, u"Üzüm"_s, u"Ufuk"_s,
                                     u"Rocky 10"_s, u"Rocky 2"_s, u"dağ"_s}) {
            movie(title, 2000);
        }
        auto model = grid(GridModel::Mode::Movies);
        QVERIFY(model->reload());
        QCOMPARE(titles(*model), (QStringList{u"Cuma"_s, u"Çiçek"_s, u"dağ"_s, u"Ilık"_s, u"İnci"_s, u"Rocky 2"_s,
                                              u"Rocky 10"_s, u"Ufuk"_s, u"Üzüm"_s, u"Zeytin"_s}));

        // English collation: Ç is a C with an accent ("Çiçek" before "Cuma"); a reset, as a sort change.
        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);
        model->setCollationLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        QCOMPARE(resets.count(), 1);
        QCOMPARE(titles(*model).mid(0, 2), (QStringList{u"Çiçek"_s, u"Cuma"_s}));
    }

    // AC 2: "Recently added" (newest file of the item, a series by its latest episode) and "Year" (newest first,
    // equal years by title, unknown years last); switching resets the model.
    void sortsByRecentAndYear()
    {
        movie(u"Beta"_s, 1999);                     // added 1000
        movie(u"Alfa"_s, 1999);                     // 1001
        movie(u"Yeni"_s, 2024);                     // 1002
        movie(u"Yılsız"_s, {});                     // 1003
        const qint64 eski = movie(u"Eski"_s, 1950); // 1004
        movieFile(eski, u"Eski.2.mkv"_s);           // 1005: Eski is now the newest

        auto model = grid(GridModel::Mode::Movies);
        QVERIFY(model->reload());
        QCOMPARE(titles(*model), (QStringList{u"Alfa"_s, u"Beta"_s, u"Eski"_s, u"Yeni"_s, u"Yılsız"_s}));

        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);
        QSignalSpy sortChanged(model.get(), &GridModel::sortChanged);
        model->setSort(GridModel::Sort::ByRecent);
        QCOMPARE(titles(*model), (QStringList{u"Eski"_s, u"Yılsız"_s, u"Yeni"_s, u"Alfa"_s, u"Beta"_s}));
        model->setSort(GridModel::Sort::ByYear);
        QCOMPARE(titles(*model), (QStringList{u"Yeni"_s, u"Alfa"_s, u"Beta"_s, u"Eski"_s, u"Yılsız"_s}));
        QCOMPARE(resets.count(), 2);
        QCOMPARE(sortChanged.count(), 2);
        model->setSort(GridModel::Sort::ByYear); // unchanged: nothing
        QCOMPARE(resets.count(), 2);

        // Series by their latest episode.
        const qint64 a = fixture().addSeries(u"A Dizi"_s, 2000);
        const qint64 b = fixture().addSeries(u"B Dizi"_s, 2001);
        episodeFile(a, 1, 1, 0, u"a"_s);
        episodeFile(b, 1, 1, 0, u"b"_s);
        episodeFile(a, 1, 2, 0, u"a"_s);
        auto series = grid(GridModel::Mode::Series, GridModel::Sort::ByRecent);
        QVERIFY(series->reload());
        QCOMPARE(titles(*series), (QStringList{u"A Dizi"_s, u"B Dizi"_s}));
    }

    // US-006 / US-017: watched mark and progress of movies and series.
    void watchedAndProgress()
    {
        const qint64 seen = fixture().addMovie(u"Seen"_s, 2000);
        playback(movieFile(seen, u"Seen.mkv"_s), {}, 6000, true);
        const qint64 half = fixture().addMovie(u"Half"_s, 2000);
        playback(movieFile(half, u"Half.mkv"_s), 1500, 6000, false);
        movie(u"Fresh"_s, 2000);
        const qint64 partly = fixture().addSeries(u"Partly"_s, 2000);
        playback(episodeFile(partly, 1, 1, 0, u"p"_s), {}, 1000, true);
        episodeFile(partly, 1, 2, 0, u"p"_s);
        const qint64 done = fixture().addSeries(u"Done"_s, 2000);
        playback(episodeFile(done, 1, 1, 0, u"d"_s), {}, 1000, true);
        playback(episodeFile(done, 1, 2, 0, u"d"_s), {}, 1000, true);

        auto movies = grid(GridModel::Mode::Movies);
        QVERIFY(movies->reload());
        QCOMPARE(titles(*movies), (QStringList{u"Fresh"_s, u"Half"_s, u"Seen"_s}));
        QCOMPARE(role(*movies, 0, GridModel::WatchedRole).toBool(), false);
        QCOMPARE(role(*movies, 0, GridModel::ProgressRole).toDouble(), 0.0);
        QCOMPARE(role(*movies, 1, GridModel::WatchedRole).toBool(), false);
        QCOMPARE(role(*movies, 1, GridModel::ProgressRole).toDouble(), 0.25);
        QCOMPARE(role(*movies, 2, GridModel::WatchedRole).toBool(), true);
        QCOMPARE(role(*movies, 2, GridModel::ProgressRole).toDouble(), 0.0);

        auto series = grid(GridModel::Mode::Series);
        QVERIFY(series->reload());
        QCOMPARE(titles(*series), (QStringList{u"Done"_s, u"Partly"_s}));
        QCOMPARE(role(*series, 0, GridModel::WatchedRole).toBool(), true);
        QCOMPARE(role(*series, 1, GridModel::WatchedRole).toBool(), false);
        QCOMPARE(role(*series, 1, GridModel::ProgressRole).toDouble(), 0.5);
    }

    // Technical note: rows are cached; a reload updates them in place (no reset), only mode / sort changes reset.
    void reloadUpdatesRowsInPlace()
    {
        const qint64 beta = movie(u"Beta"_s, 2000);
        movie(u"Delta"_s, 2000);
        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model->reload());
        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);
        QSignalSpy changed(model.get(), &QAbstractItemModel::dataChanged);
        QSignalSpy inserted(model.get(), &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(model.get(), &QAbstractItemModel::rowsRemoved);
        QSignalSpy moved(model.get(), &QAbstractItemModel::rowsMoved);
        QSignalSpy count(model.get(), &GridModel::countChanged);

        // Nothing changed: nothing emitted.
        QVERIFY(model->reload());
        QCOMPARE(changed.count() + inserted.count() + removed.count() + moved.count() + resets.count(), 0);

        // A poster arrived: one dataChanged.
        exec(u"UPDATE movies SET poster_file = 'posters/beta.jpg' WHERE id = %1"_s.arg(beta));
        QVERIFY(model->reload());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).value<QModelIndex>().row(), 0);
        QVERIFY(role(*model, 0, GridModel::PosterUrlRole).toString().endsWith(u"posters/beta.jpg"_s));

        // A new movie between them: one inserted row.
        movie(u"Charlie"_s, 2000);
        QVERIFY(model->reload());
        QCOMPARE(inserted.count(), 1);
        QCOMPARE(inserted.at(0).at(1).toInt(), 1);
        QCOMPARE(titles(*model), (QStringList{u"Beta"_s, u"Charlie"_s, u"Delta"_s}));
        QCOMPARE(count.count(), 1);

        // Matching renames Beta to "Echo": its row moves to the end.
        exec(u"UPDATE movies SET title = 'Echo' WHERE id = %1"_s.arg(beta));
        QVERIFY(model->reload());
        QCOMPARE(titles(*model), (QStringList{u"Charlie"_s, u"Delta"_s, u"Echo"_s}));
        QCOMPARE(role(*model, 2, GridModel::ItemIdRole).toLongLong(), beta);
        QVERIFY(moved.count() >= 1);

        // A file disappeared (missing): one removed row.
        exec(u"UPDATE media_files SET presence = 'missing' WHERE movie_id = %1"_s.arg(beta));
        QVERIFY(model->reload());
        QCOMPARE(removed.count(), 1);
        QCOMPARE(titles(*model), (QStringList{u"Charlie"_s, u"Delta"_s}));
        QCOMPARE(resets.count(), 0);

        // Mode change: reset.
        model->setMode(GridModel::Mode::Series);
        QCOMPARE(resets.count(), 1);
        QCOMPARE(model->rowCount(), 0);
    }

    // Nothing in the genre (T-040: tst_genre_shelves); the search grid is empty until T-041.
    void genreAndSearchModesAreEmptyForNow()
    {
        movie(u"Alien"_s, 1979);
        auto model = grid(GridModel::Mode::Genre);
        model->setGenreId(878);
        QVERIFY(model->reload());
        QCOMPARE(model->rowCount(), 0);
        model->setMode(GridModel::Mode::Search);
        model->setSearchText(u"Alien"_s);
        QCOMPARE(model->rowCount(), 0);
    }

    // AC 6: a folder state change updates `available` of the affected rows with dataChanged (grid, episodes, details).
    void availableFollowsFolderStatus()
    {
        const qint64 onDisk = movie(u"Disk Movie"_s, 2000, m_diskFolder);
        movie(u"Home Movie"_s, 2000);
        const qint64 both = movie(u"Both"_s, 2000);
        movieFile(both, u"Both.copy.mkv"_s, m_diskFolder);
        const qint64 show = fixture().addSeries(u"Show"_s, 2000);
        episodeFile(show, 1, 1, m_diskFolder);
        episodeFile(show, 1, 2);

        auto model = grid(GridModel::Mode::Movies);
        QVERIFY(model->reload());
        QCOMPARE(titles(*model), (QStringList{u"Both"_s, u"Disk Movie"_s, u"Home Movie"_s}));
        EpisodeListModel episodes(*m_database, *m_folders, imagesDir());
        QVERIFY(episodes.load(show, 1));
        MovieDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(onDisk));
        QCOMPARE(detail.available(), true);
        QCOMPARE(detail.folderStatus(), u"online"_s);
        QCOMPARE(detail.diskName(), u"ARSIV"_s);

        QSignalSpy gridChanged(model.get(), &QAbstractItemModel::dataChanged);
        QSignalSpy episodesChanged(&episodes, &QAbstractItemModel::dataChanged);
        QSignalSpy detailAvailability(&detail, &MovieDetailModel::availabilityChanged);
        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);

        QVERIFY(m_volumes->unmount(m_root + u"/arsiv"_s));
        QCOMPARE(m_folders->folder(m_diskFolder)->status, FolderStatus::Offline);

        // Grid: rows 0 (Both) and 1 (Disk Movie) hold a file on the disk: one dataChanged for the run, role available.
        QCOMPARE(gridChanged.count(), 1);
        QCOMPARE(gridChanged.at(0).at(0).value<QModelIndex>().row(), 0);
        QCOMPARE(gridChanged.at(0).at(1).value<QModelIndex>().row(), 1);
        QCOMPARE(gridChanged.at(0).at(2).value<QList<int>>(), QList<int>{GridModel::AvailableRole});
        QCOMPARE(resets.count(), 0);
        QCOMPARE(role(*model, 0, GridModel::AvailableRole).toBool(), true); // its other copy is at home
        QCOMPARE(role(*model, 1, GridModel::AvailableRole).toBool(), false);
        QCOMPARE(role(*model, 2, GridModel::AvailableRole).toBool(), true);

        QCOMPARE(episodesChanged.count(), 1);
        QCOMPARE(episodesChanged.at(0).at(0).value<QModelIndex>().row(), 0);
        QCOMPARE(role(episodes, 0, EpisodeListModel::AvailableRole).toBool(), false);
        QCOMPARE(role(episodes, 1, EpisodeListModel::AvailableRole).toBool(), true);

        QCOMPARE(detailAvailability.count(), 1);
        QCOMPARE(detail.available(), false);
        QCOMPARE(detail.folderStatus(), u"offline"_s);
        QCOMPARE(detail.diskName(), u"ARSIV"_s); // remembered label
        // The offline folder's rows stay (US-021): still listed after a reload.
        QVERIFY(model->reload());
        QCOMPARE(model->rowCount(), 3);

        m_volumes->mount(FakeVolumeSource::volume(kArsivUuid, m_root + u"/arsiv"_s, u"ARSIV"_s));
        QCOMPARE(gridChanged.count(), 2);
        QCOMPARE(role(*model, 1, GridModel::AvailableRole).toBool(), true);
        QCOMPARE(detail.available(), true);
    }

    // AC 4: series detail with the seasons on disk (specials last) and the episode rows of the selected season.
    void seriesDetailSeasonsAndEpisodes()
    {
        const qint64 show =
            fixture().addSeries(u"Show"_s, 2017, u"posters/show.jpg"_s, u"backdrops/show.jpg"_s, u"A show."_s);
        exec(u"UPDATE series SET last_air_year = 2020, original_title = 'The Show' WHERE id = %1"_s.arg(show));
        exec(u"INSERT INTO genres (tmdb_id, name) VALUES (18, 'Dram'), (9648, 'Gizem')"_s);
        exec(u"INSERT INTO series_genres (series_id, genre_id) VALUES (%1, 9648), (%1, 18)"_s.arg(show));
        const qint64 special = episodeFile(show, 0, 1);
        const qint64 s2e1 = episodeFile(show, 2, 1);
        const qint64 s1e2 = episodeFile(show, 1, 2);
        const qint64 s1e1 = episodeFile(show, 1, 1);
        fixture().addEpisode(show, 1, 3); // known to TMDB, not on disk: not listed
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Show/S01E04.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"matched"_s,
                           .parsedKind = u"episode"_s,
                           .episodeId = fixture().addEpisode(show, 1, 4),
                           .missing = true}); // missing: not listed
        exec(u"UPDATE episodes SET title = 'Pilot', overview = 'First.', runtime_min = 52, still_file = "
             u"'stills/1.jpg' WHERE series_id = %1 AND season = 1 AND episode = 1"_s.arg(show));
        playback(s1e1, {}, 3000, true);
        playback(s1e2, 600, 3000, false);
        Q_UNUSED(special);

        SeriesDetailModel detail(*m_database, *m_folders, imagesDir());
        QSignalSpy seasonChanged(&detail, &SeriesDetailModel::selectedSeasonChanged);
        QVERIFY(detail.load(show));
        QVERIFY(detail.valid());
        QCOMPARE(detail.title(), u"Show"_s);
        QCOMPARE(detail.originalTitle(), u"The Show"_s);
        QCOMPARE(detail.firstAirYear(), 2017);
        QCOMPARE(detail.lastAirYear(), 2020);
        QCOMPARE(detail.genres(), (QStringList{u"Gizem"_s, u"Dram"_s})); // TMDB order
        QCOMPARE(detail.overview(), u"A show."_s);
        QVERIFY(detail.backdropUrl().endsWith(u"/images/backdrops/show.jpg"_s));
        QCOMPARE(detail.episodeCount(), 4);
        QCOMPARE(detail.watchedCount(), 1);
        QCOMPARE(detail.available(), true);

        const QVariantList seasons = detail.seasons();
        QCOMPARE(seasons.size(), 3);
        QCOMPARE(seasons.at(0).toMap().value(u"season"_s).toInt(), 1);
        QCOMPARE(seasons.at(0).toMap().value(u"episodeCount"_s).toInt(), 2);
        QCOMPARE(seasons.at(0).toMap().value(u"watchedCount"_s).toInt(), 1);
        QCOMPARE(seasons.at(1).toMap().value(u"season"_s).toInt(), 2);
        QCOMPARE(seasons.at(2).toMap().value(u"season"_s).toInt(), 0);
        QCOMPARE(seasons.at(2).toMap().value(u"specials"_s).toBool(), true);
        QCOMPARE(seasons.at(0).toMap().value(u"specials"_s).toBool(), false);

        // First season on disk (not specials) is selected; its episodes on disk only, by episode number.
        QCOMPARE(detail.selectedSeason(), 1);
        QCOMPARE(seasonChanged.count(), 1);
        EpisodeListModel *episodes = detail.episodes();
        QAbstractItemModelTester tester(episodes, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QCOMPARE(episodes->rowCount(), 2);
        const QHash<int, QByteArray> names = episodes->roleNames();
        for (const char *name : {"fileId", "season", "episode", "title", "runtimeMin", "stillUrl", "overview",
                                 "watched", "progress", "available", "isNext"}) {
            QVERIFY2(names.values().contains(QByteArray(name)), name);
        }
        QCOMPARE(role(*episodes, 0, EpisodeListModel::FileIdRole).toLongLong(), s1e1);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::SeasonRole).toInt(), 1);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::EpisodeRole).toInt(), 1);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::TitleRole).toString(), u"Pilot"_s);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::OverviewRole).toString(), u"First."_s);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::RuntimeMinRole).toInt(), 52);
        QVERIFY(role(*episodes, 0, EpisodeListModel::StillUrlRole).toString().endsWith(u"/images/stills/1.jpg"_s));
        QCOMPARE(role(*episodes, 0, EpisodeListModel::WatchedRole).toBool(), true);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::ProgressRole).toDouble(), 0.0);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::AvailableRole).toBool(), true);
        QCOMPARE(role(*episodes, 0, EpisodeListModel::IsNextRole).toBool(), false);
        QCOMPARE(role(*episodes, 1, EpisodeListModel::FileIdRole).toLongLong(), s1e2);
        QCOMPARE(role(*episodes, 1, EpisodeListModel::TitleRole).toString(), QString());
        QCOMPARE(role(*episodes, 1, EpisodeListModel::StillUrlRole).toString(), QString());
        QCOMPARE(role(*episodes, 1, EpisodeListModel::WatchedRole).toBool(), false);
        QCOMPARE(role(*episodes, 1, EpisodeListModel::ProgressRole).toDouble(), 0.2);
        QCOMPARE(role(*episodes, 1, EpisodeListModel::SavedPositionRole).toDouble(), 600.0);

        // T-021: the next episode is the first unwatched one; it is marked and has its saved position.
        QCOMPARE(detail.nextSeason(), 1);
        QCOMPARE(detail.nextEpisode(), 2);
        QCOMPARE(detail.nextPosition(), 600.0);
        QCOMPARE(role(*episodes, 1, EpisodeListModel::IsNextRole).toBool(), true);
        // Season 1 watched: the next season, selected when the page opens; regular seasons come before specials.
        playback(s1e2, {}, 3000, true);
        QVERIFY(detail.load(show));
        QCOMPARE(detail.nextSeason(), 2);
        QCOMPARE(detail.selectedSeason(), 2);
        QCOMPARE(detail.nextPosition(), 0.0);
        // Every regular episode watched: "Play" starts over, nothing is marked.
        playback(s2e1, {}, 3000, true);
        QVERIFY(detail.load(show));
        QCOMPARE(detail.nextSeason(), 1);
        QCOMPARE(detail.nextEpisode(), 1);
        QCOMPARE(detail.selectedSeason(), 1);
        QCOMPARE(episodes->nextFileId(), 0);

        // Specials are a season like the others.
        detail.setSelectedSeason(0);
        QCOMPARE(detail.selectedSeason(), 0);
        QCOMPARE(episodes->season(), 0);
        QCOMPARE(episodes->rowCount(), 1);
        detail.setSelectedSeason(3); // not on disk: ignored
        QCOMPARE(detail.selectedSeason(), 0);

        // A reload keeps the selected season.
        QVERIFY(detail.reload());
        QCOMPARE(detail.selectedSeason(), 0);

        // Unknown series: invalid, nothing listed.
        QVERIFY(detail.load(show + 100));
        QVERIFY(!detail.valid());
        QCOMPARE(detail.selectedSeason(), -1);
        QCOMPARE(episodes->rowCount(), 0);
    }

    // Only specials on disk: season 0 is selected.
    void seriesWithOnlySpecials()
    {
        const qint64 show = fixture().addSeries(u"Specials"_s, 2017);
        episodeFile(show, 0, 1);
        SeriesDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(show));
        QCOMPARE(detail.selectedSeason(), 0);
        QCOMPARE(detail.episodes()->rowCount(), 1);
    }

    // AC 5: movie detail fields.
    void movieDetailFields()
    {
        const qint64 id =
            fixture().addMovie(u"Yörünge 7"_s, 2019, u"posters/y7.jpg"_s, u"backdrops/y7.jpg"_s, u"Uzayda."_s);
        exec(u"UPDATE movies SET original_title = 'Orbit 7', runtime_min = 118, rating = 7.4 WHERE id = %1"_s.arg(id));
        exec(u"INSERT INTO genres (tmdb_id, name) VALUES (878, 'Bilim Kurgu'), (53, 'Gerilim')"_s);
        exec(u"INSERT INTO movie_genres (movie_id, genre_id) VALUES (%1, 878), (%1, 53)"_s.arg(id));
        movieFile(id, u"Yörünge 7 (2019)/trailer-ish small.mkv"_s, m_diskFolder, 10);
        const qint64 main = movieFile(id, u"Yörünge 7 (2019)/Yorunge.7.2019.2160p.mkv"_s, m_diskFolder, 1000);
        playback(main, 1234.5, 7080, false);

        MovieDetailModel detail(*m_database, *m_folders, imagesDir());
        QSignalSpy changed(&detail, &MovieDetailModel::detailChanged);
        QVERIFY(detail.load(id));
        QCOMPARE(changed.count(), 1);
        QVERIFY(detail.valid());
        QCOMPARE(detail.movieId(), id);
        QCOMPARE(detail.title(), u"Yörünge 7"_s);
        QCOMPARE(detail.originalTitle(), u"Orbit 7"_s);
        QCOMPARE(detail.year(), 2019);
        QCOMPARE(detail.runtimeMin(), 118);
        QCOMPARE(detail.genres(), (QStringList{u"Bilim Kurgu"_s, u"Gerilim"_s}));
        QCOMPARE(detail.rating(), 7.4);
        QCOMPARE(detail.overview(), u"Uzayda."_s);
        QVERIFY(detail.posterUrl().endsWith(u"/images/posters/y7.jpg"_s));
        QVERIFY(detail.backdropUrl().endsWith(u"/images/backdrops/y7.jpg"_s));
        QCOMPARE(detail.fileId(), main); // the largest file
        QCOMPARE(detail.fileName(), u"Yorunge.7.2019.2160p.mkv"_s);
        QCOMPARE(detail.resolution(), QString()); // not read from the file yet
        QCOMPARE(detail.diskName(), u"ARSIV"_s);
        QCOMPARE(detail.folderStatus(), u"online"_s);
        QCOMPARE(detail.available(), true);
        QCOMPARE(detail.savedPosition(), 1234.5);
        QCOMPARE(detail.duration(), 7080.0);
        QCOMPARE(detail.watched(), false);

        // Same data again: no change signal; watched after a mark.
        QVERIFY(detail.reload());
        QCOMPARE(changed.count(), 1);
        playback(main, {}, 7080, true);
        QVERIFY(detail.reload());
        QCOMPARE(changed.count(), 2);
        QCOMPARE(detail.watched(), true);
        QCOMPARE(detail.savedPosition(), 0.0);

        // T-017 note: the copy on an online folder is played first, even a smaller one.
        const qint64 copy = movieFile(id, u"Yörünge 7 (2019)/copy.mkv"_s, m_folderId, 5);
        QVERIFY(detail.reload());
        QCOMPARE(detail.fileId(), main);
        QVERIFY(m_volumes->unmount(m_root + u"/arsiv"_s));
        QTRY_COMPARE(detail.fileId(), copy);
        QCOMPARE(detail.available(), true);

        // Unknown movie: invalid; a movie without files on disk: no file, not available.
        QVERIFY(detail.load(id + 100));
        QVERIFY(!detail.valid());
        QCOMPARE(detail.title(), QString());
        const qint64 lost = fixture().addMovie(u"Lost"_s, 2000);
        QVERIFY(detail.load(lost));
        QVERIFY(detail.valid());
        QCOMPARE(detail.fileId(), 0);
        QCOMPARE(detail.fileName(), QString());
        QCOMPARE(detail.folderStatus(), QString());
        QCOMPARE(detail.available(), false);
    }

    // T-016 review: a new file of a matched movie / series that is still pending joins that item (no second
    // "pending" poster on the shelf or in the grids).
    void pendingFileOfMatchedItemJoinsIt()
    {
        const qint64 inception = fixture().addMovie(u"Başlangıç"_s, 2010);
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Inception (2010)/Inception.mkv"_s,
                           .addedAt = 100,
                           .matchState = u"matched"_s,
                           .parsedTitle = u"Inception"_s,
                           .parsedYear = 2010,
                           .movieId = inception});
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Inception (2010)/Inception.1080p.mkv"_s,
                           .addedAt = 200,
                           .parsedTitle = u"Inception"_s,
                           .parsedYear = 2010});
        // Same title, other year: a different movie, still pending on its own.
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Inception (1990)/Inception.mkv"_s,
                           .addedAt = 150,
                           .parsedTitle = u"Inception"_s,
                           .parsedYear = 1990});
        const qint64 show = fixture().addSeries(u"Dizi"_s, 2015);
        episodeFile(show, 1, 1, 0, u"dizi|/Diziler/Dizi"_s);
        fixture().addFile({.folderId = m_folderId,
                           .relPath = u"Dizi/S01E02.mkv"_s,
                           .addedAt = 5'000,
                           .parsedKind = u"episode"_s,
                           .parsedTitle = u"Dizi"_s,
                           .parsedSeason = 1,
                           .parsedEpisode = 2,
                           .seriesGroupKey = u"dizi|/Diziler/Dizi"_s});

        auto recent = queries().recentlyAdded(20);
        QVERIFY2(recent, recent ? "" : qPrintable(describe(recent.error())));
        QCOMPARE(recent->size(), 3);
        QCOMPARE(recent->at(0).kind, ShelfItem::Kind::Series);
        QCOMPARE(recent->at(0).itemId, show);
        QCOMPARE(recent->at(0).addedAt, 5'000); // the pending episode counts for the series
        QCOMPARE(recent->at(1).itemId, inception);
        QCOMPARE(recent->at(1).title, u"Başlangıç"_s);
        QCOMPARE(recent->at(1).addedAt, 200);
        QVERIFY(recent->at(2).pending);
        QCOMPARE(recent->at(2).year, std::optional<int>(1990));
        QCOMPARE(*queries().shelfItemCount(), 3);

        auto movies = grid(GridModel::Mode::Movies);
        QVERIFY(movies->reload());
        QCOMPARE(movies->rowCount(), 2);
        auto series = grid(GridModel::Mode::Series);
        QVERIFY(series->reload());
        QCOMPARE(series->rowCount(), 1);
        QCOMPARE(role(*series, 0, GridModel::MatchPendingRole).toBool(), false);
    }

    // AC 8: the pending look-ups of the item query use the v4 indexes (no full scan per pending file).
    void itemQueryUsesBrowseIndexes()
    {
        const QList<std::pair<QString, QString>> lookups{
            {u"EXPLAIN QUERY PLAN SELECT movie_id FROM media_files WHERE parsed_title = 'x' AND parsed_year IS 1"_s,
             u"idx_files_parsed_movie"_s},
            {u"EXPLAIN QUERY PLAN SELECT id FROM media_files WHERE series_group_key = 'x'"_s,
             u"idx_files_series_group"_s},
        };
        for (const auto &[sql, index] : lookups) {
            auto plan = m_database->execute(sql);
            QVERIFY(plan);
            QStringList details;
            while (plan->next()) {
                details.append(plan->value(3).toString());
            }
            const QString joined = details.join(u'|');
            QVERIFY2(joined.contains(index), qPrintable(joined));
        }
    }
};

QTEST_GUILESS_MAIN(TestLibraryQueries)
#include "tst_library_queries.moc"
