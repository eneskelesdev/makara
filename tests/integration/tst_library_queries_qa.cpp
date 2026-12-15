// SPDX-License-Identifier: GPL-3.0-or-later
// QA (T-017, US-005, US-006, US-008, US-021, US-030): independent checks of the browsing queries and models.
//  - Turkish title collation (I/ı, İ/i, Ç, Ğ, Ö, Ş, Ü), following a LanguageManager language change; year sort ties.
//  - unmatched / missing / extra files never shown (movie grid, series grid, "Recently added"); a series whose
//    episodes are all missing disappears.
//  - pending files join a matched item only with the same parsed title + year / series_group_key.
//  - season 0 last also after season 10; episodes not on disk / extras / pending files not listed.
//  - `available` dataChanged per contiguous run (several runs, unaffected rows untouched), episode rows.
//  - in-place reloads keep persistent indexes (focus / scroll); randomized reloads stay consistent.
//  - shipped migrations v1 -> v4 and v2 -> v4 keep data and the grid query works on the migrated database.
#include "Clock.h"
#include "Database.h"
#include "FakeVolumeSource.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "library/LibraryQueries.h"
#include "platform/FileSystemProbe.h"
#include "platform/LanguageManager.h"
#include "ui/EpisodeListModel.h"
#include "ui/GridModel.h"
#include "ui/MovieDetailModel.h"
#include "ui/SeriesDetailModel.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPersistentModelIndex>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

const QString kDiskUuid = u"5A1B2C3D-0000-4E5F-8A9B-112233445566"_s;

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

class TestLibraryQueriesQa : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    QString m_root;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<FakeVolumeSource> m_volumes;
    ManualClock m_clock;
    std::unique_ptr<FolderService> m_folders;
    qint64 m_home = 0;
    qint64 m_disk = 0;
    qint64 m_nextAdded = 10'000;

    QString imagesDir() const { return m_dir->dataFilePath(u"images"_s); }
    LibraryFixtureBuilder fixture() const { return LibraryFixtureBuilder(*m_database); }

    void exec(const QString &sql) const
    {
        auto done = m_database->execute(sql);
        QVERIFY2(done, done ? "" : qPrintable(describe(done.error()) + u" in "_s + sql));
    }

    qint64 movieFile(qint64 movieId, const QString &relPath, qint64 folderId = 0, const QString &parsedTitle = {},
                     std::optional<int> parsedYear = {})
    {
        return fixture().addFile({.folderId = folderId == 0 ? m_home : folderId,
                                  .relPath = relPath,
                                  .addedAt = m_nextAdded++,
                                  .matchState = u"matched"_s,
                                  .parsedKind = u"movie"_s,
                                  .parsedTitle = parsedTitle.isEmpty() ? relPath : parsedTitle,
                                  .parsedYear = parsedYear,
                                  .movieId = movieId});
    }

    qint64 movie(const QString &title, std::optional<int> year, qint64 folderId = 0)
    {
        const qint64 id = fixture().addMovie(title, year);
        movieFile(id, title + u".mkv"_s, folderId);
        return id;
    }

    qint64 episodeFile(qint64 seriesId, int season, int episode, qint64 folderId = 0, bool missing = false,
                       bool extra = false)
    {
        const qint64 episodeId = fixture().addEpisode(seriesId, season, episode);
        return fixture().addFile({.folderId = folderId == 0 ? m_home : folderId,
                                  .relPath = u"S%1/S%2E%3.mkv"_s.arg(seriesId).arg(season).arg(episode),
                                  .addedAt = m_nextAdded++,
                                  .matchState = u"matched"_s,
                                  .parsedKind = u"episode"_s,
                                  .parsedTitle = u"Show %1"_s.arg(seriesId),
                                  .parsedSeason = season,
                                  .parsedEpisode = episode,
                                  .seriesGroupKey = u"g%1"_s.arg(seriesId),
                                  .episodeId = episodeId,
                                  .isExtra = extra,
                                  .missing = missing});
    }

    std::unique_ptr<GridModel> grid(GridModel::Mode mode, const QLocale &locale = QLocale(QLocale::Turkish))
    {
        auto model = std::make_unique<GridModel>(*m_database, *m_folders, imagesDir());
        model->setMode(mode);
        model->setCollationLocale(locale);
        return model;
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        QVERIFY(m_dir->isValid());
        QDir().mkpath(m_dir->path() + u"/fs/disk/Arsiv"_s);
        QDir().mkpath(m_dir->path() + u"/fs/home/Videolar"_s);
        m_root = QFileInfo(m_dir->path() + u"/fs"_s).canonicalFilePath();
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY2(database, database ? "" : qPrintable(describe(database.error())));
        m_database = std::move(*database);
        m_volumes = std::make_unique<FakeVolumeSource>();
        m_volumes->mount(FakeVolumeSource::volume(kDiskUuid, m_root + u"/disk"_s, u"DISK"_s));
        m_folders = std::make_unique<FolderService>(
            *m_database, *m_volumes, m_clock, RealFileSystemProbe::instance(),
            FolderService::Options{.subtitlesDir = m_dir->dataFilePath(u"subtitles"_s)});
        auto home = m_folders->addFolder(m_root + u"/home/Videolar"_s);
        auto disk = m_folders->addFolder(m_root + u"/disk/Arsiv"_s);
        QVERIFY(home && disk);
        m_home = home->id;
        m_disk = disk->id;
        QCOMPARE(m_folders->folder(m_disk)->status, FolderStatus::Online);
    }

    void cleanup()
    {
        LanguageManager::setCurrent(nullptr);
        m_folders.reset();
        m_volumes.reset();
        m_database.reset();
        m_dir.reset();
    }

    // AC 2: Turkish alphabet order: C Ç D G Ğ H I İ O Ö S Ş U Ü; lower / upper case together.
    void turkishCollationFullAlphabet()
    {
        const QStringList shuffled{u"Şeker"_s, u"Sabah"_s, u"ılık"_s,  u"İz"_s,   u"Irmak"_s, u"iğne"_s,
                                   u"Ölü"_s,   u"Orman"_s, u"Ülke"_s,  u"Uçak"_s, u"Ğ"_s,     u"Gece"_s,
                                   u"Hayat"_s, u"çay"_s,   u"Ceviz"_s, u"Deniz"_s};
        for (const QString &t : shuffled) {
            movie(t, 2000);
        }
        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model->reload());
        const QStringList expected{u"Ceviz"_s, u"çay"_s,   u"Deniz"_s, u"Gece"_s, u"Ğ"_s,     u"Hayat"_s,
                                   u"ılık"_s,  u"Irmak"_s, u"iğne"_s,  u"İz"_s,   u"Orman"_s, u"Ölü"_s,
                                   u"Sabah"_s, u"Şeker"_s, u"Uçak"_s,  u"Ülke"_s};
        QCOMPARE(titles(*model), expected);
    }

    // AC 2: the title order follows the interface language when LanguageManager switches (no explicit locale call).
    void collationFollowsLanguageManager()
    {
        LanguageManager languages(LanguageManager::Options{.settingsFile = m_dir->configFilePath(u"makara.conf"_s),
                                                           .systemLocale = QLocale(QLocale::Turkish, QLocale::Turkey)});
        LanguageManager::setCurrent(&languages);
        QCOMPARE(languages.locale().language(), QLocale::Turkish);
        for (const QString &t : {u"Cuma"_s, u"Çiçek"_s, u"Ilık"_s, u"İnci"_s, u"Işık"_s}) {
            movie(t, 2000);
        }
        GridModel model(*m_database, *m_folders, imagesDir()); // takes LanguageManager::current()
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model.reload());
        // TR: C < Ç, I (dotless) < İ.
        QCOMPARE(titles(model), (QStringList{u"Cuma"_s, u"Çiçek"_s, u"Ilık"_s, u"Işık"_s, u"İnci"_s}));

        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        languages.setLanguage(u"en"_s);
        QCOMPARE(languages.locale().language(), QLocale::English);
        QCOMPARE(resets.count(), 1);
        // EN: Ç sorts as C (Çiçek < Cuma), İ as I (Ilık < İnci < Işık).
        QCOMPARE(titles(model), (QStringList{u"Çiçek"_s, u"Cuma"_s, u"Ilık"_s, u"İnci"_s, u"Işık"_s}));

        // Recently added is language independent: no reset on a language change.
        model.setSort(GridModel::Sort::ByRecent);
        QCOMPARE(resets.count(), 2);
        languages.setLanguage(u"tr"_s);
        QCOMPARE(resets.count(), 2);
        QCOMPARE(model.sort(), GridModel::Sort::ByRecent);
        // Back to title: Turkish order again.
        model.setSort(GridModel::Sort::ByTitle);
        QCOMPARE(titles(model), (QStringList{u"Cuma"_s, u"Çiçek"_s, u"Ilık"_s, u"Işık"_s, u"İnci"_s}));
    }

    // AC 2: year sort ties by Turkish title; series by first air year; recent by the newest episode.
    void yearAndRecentSortsForSeries()
    {
        const qint64 a = fixture().addSeries(u"Şahin"_s, 2010);
        const qint64 b = fixture().addSeries(u"Sarı"_s, 2010);
        const qint64 c = fixture().addSeries(u"Eski"_s, 1990);
        const qint64 d = fixture().addSeries(u"Yılsız"_s, {});
        episodeFile(a, 1, 1);
        episodeFile(b, 1, 1);
        episodeFile(c, 1, 1);
        episodeFile(d, 1, 1);
        episodeFile(c, 1, 2); // newest episode: Eski is the most recently added
        auto model = grid(GridModel::Mode::Series);
        QVERIFY(model->reload());
        model->setSort(GridModel::Sort::ByYear);
        QCOMPARE(titles(*model), (QStringList{u"Sarı"_s, u"Şahin"_s, u"Eski"_s, u"Yılsız"_s}));
        model->setSort(GridModel::Sort::ByRecent);
        QCOMPARE(titles(*model), (QStringList{u"Eski"_s, u"Yılsız"_s, u"Sarı"_s, u"Şahin"_s}));
    }

    // AC 3: unmatched, missing and extra files are nowhere (grids, "Recently added"); a series whose files are all
    // missing disappears, one with a present episode stays (counting only that one).
    void excludedFilesAcrossGridsAndShelf()
    {
        const qint64 kept = fixture().addMovie(u"Var"_s, 2000);
        movieFile(kept, u"Var.mkv"_s);
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Var.eski.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"matched"_s,
                           .movieId = kept,
                           .missing = true});
        fixture().addFile({.folderId = m_home,
                           .relPath = u"çöp.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"unmatched"_s,
                           .parsedKind = u"unknown"_s,
                           .parsedTitle = u"çöp"_s});
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Eşleşmez S01E01.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"unmatched"_s,
                           .parsedKind = u"episode"_s,
                           .parsedTitle = u"Eşleşmez"_s,
                           .seriesGroupKey = u"esmez"_s});
        // Pending but missing: not shown either.
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Kayıp (2001).mkv"_s,
                           .addedAt = m_nextAdded++,
                           .parsedTitle = u"Kayıp"_s,
                           .parsedYear = 2001,
                           .missing = true});
        const qint64 gone = fixture().addSeries(u"Gitti"_s, 2005);
        episodeFile(gone, 1, 1, 0, true);
        episodeFile(gone, 1, 2, 0, true);
        const qint64 half = fixture().addSeries(u"Yarım"_s, 2006);
        episodeFile(half, 1, 1, 0, true);
        const qint64 present = episodeFile(half, 1, 2);
        episodeFile(half, 1, 3, 0, false, true); // extra
        exec(u"INSERT INTO playback_state (file_id, position_s, duration_s, watched) VALUES (%1, NULL, 100, 1)"_s.arg(
            present));

        auto movies = grid(GridModel::Mode::Movies);
        QVERIFY(movies->reload());
        QCOMPARE(titles(*movies), QStringList{u"Var"_s});
        auto series = grid(GridModel::Mode::Series);
        QVERIFY(series->reload());
        QCOMPARE(titles(*series), QStringList{u"Yarım"_s});
        // The only episode on disk is watched: the series is watched (missing / extra files do not count).
        QCOMPARE(role(*series, 0, GridModel::WatchedRole).toBool(), true);

        auto recent = LibraryQueries(*m_database).recentlyAdded(20);
        QVERIFY(recent);
        QStringList recentTitles;
        for (const ShelfItem &item : *recent) {
            recentTitles.append(item.title);
        }
        QCOMPARE(recentTitles, (QStringList{u"Yarım"_s, u"Var"_s}));
        QCOMPARE(*LibraryQueries(*m_database).shelfItemCount(), 2);

        SeriesDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(half));
        QCOMPARE(detail.episodeCount(), 1);
        QCOMPARE(detail.episodes()->rowCount(), 1);
        QCOMPARE(role(*detail.episodes(), 0, EpisodeListModel::FileIdRole).toLongLong(), present);
    }

    // T-016 review rule: same title + year joins; other year, no year, or other group key stays a separate pending
    // item.
    void pendingJoinRuleBoundaries()
    {
        const qint64 matched = fixture().addMovie(u"Dune: Çöl Gezegeni"_s, 2021);
        movieFile(matched, u"Dune (2021)/Dune.mkv"_s, 0, u"Dune"_s, 2021);
        const auto pending = [this](const QString &rel, std::optional<int> year) {
            fixture().addFile({.folderId = m_home,
                               .relPath = rel,
                               .addedAt = m_nextAdded++,
                               .parsedTitle = u"Dune"_s,
                               .parsedYear = year});
        };
        pending(u"Dune (2021)/Dune.2160p.mkv"_s, 2021); // joins
        pending(u"Dune (1984)/Dune.mkv"_s, 1984);       // separate
        pending(u"Dune/Dune.mkv"_s, {});                // separate (unknown year)
        pending(u"Dune (1984)/Dune.cd2.mkv"_s, 1984);   // same group as the 1984 one

        const qint64 show = fixture().addSeries(u"Karanlık"_s, 2017);
        episodeFile(show, 1, 1); // group key g<show>
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Dark/S01E02.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .parsedKind = u"episode"_s,
                           .parsedTitle = u"Show %1"_s.arg(show),
                           .parsedSeason = 1,
                           .parsedEpisode = 2,
                           .seriesGroupKey = u"g%1"_s.arg(show)}); // joins
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Dark (Remake)/S01E01.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .parsedKind = u"episode"_s,
                           .parsedTitle = u"Show %1"_s.arg(show),
                           .parsedSeason = 1,
                           .parsedEpisode = 1,
                           .seriesGroupKey = u"other-group"_s}); // other group: separate

        auto movies = grid(GridModel::Mode::Movies);
        QVERIFY(movies->reload());
        QCOMPARE(movies->rowCount(), 3);
        int matchedRows = 0;
        QList<int> pendingYears;
        for (int row = 0; row < movies->rowCount(); ++row) {
            if (role(*movies, row, GridModel::MatchPendingRole).toBool()) {
                pendingYears.append(role(*movies, row, GridModel::YearRole).toInt());
            } else {
                ++matchedRows;
                QCOMPARE(role(*movies, row, GridModel::ItemIdRole).toLongLong(), matched);
            }
        }
        std::ranges::sort(pendingYears);
        QCOMPARE(matchedRows, 1);
        QCOMPARE(pendingYears, (QList<int>{0, 1984}));

        auto series = grid(GridModel::Mode::Series);
        QVERIFY(series->reload());
        QCOMPARE(series->rowCount(), 2);
        QCOMPARE(*LibraryQueries(*m_database).shelfItemCount(), 5);

        // The joined pending file of the matched movie: its newest added_at moves the movie to the top of "Recent".
        movies->setSort(GridModel::Sort::ByRecent);
        QCOMPARE(role(*movies, 0, GridModel::MatchPendingRole).toBool(), true); // Dune.cd2 (1984), newest movie file
    }

    // AC 4: season order 1, 2, 10, then 0 last; selected season defaults to the lowest regular one.
    void specialsLastAfterDoubleDigitSeasons()
    {
        const qint64 show = fixture().addSeries(u"Uzun"_s, 1990);
        episodeFile(show, 10, 1);
        episodeFile(show, 0, 2);
        episodeFile(show, 2, 1);
        episodeFile(show, 0, 1);
        episodeFile(show, 1, 1);
        episodeFile(show, 3, 1, 0, true);        // missing: season 3 not on disk
        episodeFile(show, 4, 1, 0, false, true); // extra only: season 4 not listed
        SeriesDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(show));
        QList<int> seasons;
        for (const QVariant &season : detail.seasons()) {
            seasons.append(season.toMap().value(u"season"_s).toInt());
        }
        QCOMPARE(seasons, (QList<int>{1, 2, 10, 0}));
        QCOMPARE(detail.selectedSeason(), 1);
        detail.setSelectedSeason(3);
        QCOMPARE(detail.selectedSeason(), 1);
        detail.setSelectedSeason(0);
        QCOMPARE(detail.episodes()->rowCount(), 2);
        QCOMPARE(role(*detail.episodes(), 0, EpisodeListModel::EpisodeRole).toInt(), 1);
        QCOMPARE(role(*detail.episodes(), 1, EpisodeListModel::EpisodeRole).toInt(), 2);
    }

    // AC 4: episodes not on disk (TMDB-only, missing, pending, extra, offline-only is still listed) per season.
    void episodeListOnlyFilesOnDisk()
    {
        const qint64 show = fixture().addSeries(u"Dizi"_s, 2000);
        const qint64 e1 = episodeFile(show, 1, 1);
        fixture().addEpisode(show, 1, 2);        // TMDB only
        episodeFile(show, 1, 3, 0, true);        // missing
        episodeFile(show, 1, 4, 0, false, true); // extra
        const qint64 e5 = episodeFile(show, 1, 5, m_disk);
        fixture().addFile({.folderId = m_home,
                           .relPath = u"Dizi/S01E06.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .parsedKind = u"episode"_s,
                           .parsedTitle = u"Dizi"_s,
                           .parsedSeason = 1,
                           .parsedEpisode = 6,
                           .seriesGroupKey = u"g%1"_s.arg(show)}); // pending: not in the episode list yet
        QVERIFY(m_volumes->unmount(m_root + u"/disk"_s));

        EpisodeListModel episodes(*m_database, *m_folders, imagesDir());
        QAbstractItemModelTester tester(&episodes, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(episodes.load(show, 1));
        QCOMPARE(episodes.rowCount(), 2);
        QCOMPARE(role(episodes, 0, EpisodeListModel::FileIdRole).toLongLong(), e1);
        QCOMPARE(role(episodes, 1, EpisodeListModel::FileIdRole).toLongLong(), e5);
        // Offline disk (US-021): the row stays, unavailable.
        QCOMPARE(role(episodes, 1, EpisodeListModel::AvailableRole).toBool(), false);
        QCOMPARE(role(episodes, 0, EpisodeListModel::AvailableRole).toBool(), true);
        QVERIFY(episodes.load(show, 7)); // no such season
        QCOMPARE(episodes.rowCount(), 0);
    }

    // AC 6: several non-contiguous affected runs -> one dataChanged per run, only `available`; unrelated folder
    // changes emit nothing for unaffected rows.
    void availableDataChangedPerRun()
    {
        movie(u"A"_s, 2000, m_disk);
        movie(u"B"_s, 2000, m_disk);
        movie(u"C"_s, 2000);
        movie(u"D"_s, 2000, m_disk);
        movie(u"E"_s, 2000);
        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model->reload());
        QSignalSpy changed(model.get(), &QAbstractItemModel::dataChanged);
        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);
        QVERIFY(m_volumes->unmount(m_root + u"/disk"_s));
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changed.at(0).at(0).value<QModelIndex>().row(), 0);
        QCOMPARE(changed.at(0).at(1).value<QModelIndex>().row(), 1);
        QCOMPARE(changed.at(1).at(0).value<QModelIndex>().row(), 3);
        QCOMPARE(changed.at(1).at(1).value<QModelIndex>().row(), 3);
        for (const QList<QVariant> &args : changed) {
            QCOMPARE(args.at(2).value<QList<int>>(), QList<int>{GridModel::AvailableRole});
        }
        QCOMPARE(resets.count(), 0);
        const QList<bool> expected{false, false, true, false, true};
        for (int row = 0; row < expected.size(); ++row) {
            QCOMPARE(role(*model, row, GridModel::AvailableRole).toBool(), expected.at(row));
        }
        // The series grid and detail follow too.
        const qint64 show = fixture().addSeries(u"Dizi"_s, 2000);
        episodeFile(show, 1, 1, m_disk);
        SeriesDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(show));
        QCOMPARE(detail.available(), false);
        QSignalSpy availability(&detail, &SeriesDetailModel::availabilityChanged);
        m_volumes->mount(FakeVolumeSource::volume(kDiskUuid, m_root + u"/disk"_s, u"DISK"_s));
        QCOMPARE(availability.count(), 1);
        QCOMPARE(detail.available(), true);
        QCOMPARE(role(*model, 3, GridModel::AvailableRole).toBool(), true);
        // The offline grid rows were never removed (US-021).
        QCOMPARE(model->rowCount(), 5);
    }

    // Technical note: reload updates rows in place; a persistent index (focused / visible poster) follows its row.
    void reloadKeepsPersistentIndexes()
    {
        for (const QString &t : {u"Bal"_s, u"Dut"_s, u"Erik"_s, u"Fındık"_s, u"Hurma"_s, u"İncir"_s}) {
            movie(t, 2000);
        }
        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model->reload());
        const QPersistentModelIndex focus(model->index(3)); // Fındık
        QCOMPARE(focus.data(GridModel::TitleRole).toString(), u"Fındık"_s);
        QSignalSpy resets(model.get(), &QAbstractItemModel::modelReset);

        movie(u"Armut"_s, 2000); // inserted before
        QVERIFY(model->reload());
        QVERIFY(focus.isValid());
        QCOMPARE(focus.row(), 4);
        QCOMPARE(focus.data(GridModel::TitleRole).toString(), u"Fındık"_s);

        exec(u"UPDATE media_files SET presence = 'missing' WHERE rel_path = 'Bal.mkv'"_s); // removed before
        QVERIFY(model->reload());
        QCOMPARE(focus.row(), 3);
        exec(u"UPDATE movies SET poster_file = 'posters/f.jpg' WHERE title = 'Fındık'"_s); // its own data changes
        QVERIFY(model->reload());
        QCOMPARE(focus.row(), 3);
        QVERIFY(focus.data(GridModel::PosterUrlRole).toString().endsWith(u"posters/f.jpg"_s));
        QCOMPARE(resets.count(), 0);
        QCOMPARE(titles(*model), (QStringList{u"Armut"_s, u"Dut"_s, u"Erik"_s, u"Fındık"_s, u"Hurma"_s, u"İncir"_s}));
    }

    // Randomized library edits: the in-place reload always ends in the same rows as a fresh model, and the model
    // tester sees consistent signals.
    void randomizedReloadsMatchFreshModel()
    {
        QRandomGenerator random(20261213);
        QList<qint64> ids;
        for (int i = 0; i < 30; ++i) {
            ids.append(movie(u"Film %1"_s.arg(i), 1980 + (i % 7)));
        }
        auto model = grid(GridModel::Mode::Movies);
        QAbstractItemModelTester tester(model.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model->reload());
        for (int round = 0; round < 60; ++round) {
            const int edits = 1 + static_cast<int>(random.bounded(4));
            for (int e = 0; e < edits; ++e) {
                const qint64 id = ids.at(static_cast<int>(random.bounded(static_cast<int>(ids.size()))));
                switch (random.bounded(5)) {
                case 0:
                    exec(u"UPDATE movies SET title = 'Yeni %1-%2' WHERE id = %3"_s.arg(round).arg(e).arg(id));
                    break;
                case 1:
                    exec(u"UPDATE media_files SET presence = CASE presence WHEN 'present' THEN 'missing' ELSE "
                         u"'present' END WHERE movie_id = %1"_s.arg(id));
                    break;
                case 2:
                    ids.append(movie(u"Ek %1-%2"_s.arg(round).arg(e), 1990 + e));
                    break;
                case 3:
                    exec(u"UPDATE movies SET year = %1 WHERE id = %2"_s.arg(1950 + round).arg(id));
                    break;
                default:
                    exec(u"UPDATE movies SET poster_file = 'posters/%1.jpg' WHERE id = %2"_s.arg(round).arg(id));
                    break;
                }
            }
            if (round % 20 == 10) {
                model->setSort(round % 40 == 10 ? GridModel::Sort::ByYear : GridModel::Sort::ByRecent);
            }
            QVERIFY(model->reload());
            auto fresh = grid(GridModel::Mode::Movies);
            fresh->setSort(model->sort());
            QVERIFY(fresh->reload());
            QCOMPARE(model->rowCount(), fresh->rowCount());
            for (int row = 0; row < fresh->rowCount(); ++row) {
                for (const int r : {int(GridModel::ItemIdRole), int(GridModel::TitleRole), int(GridModel::YearRole),
                                    int(GridModel::PosterUrlRole)}) {
                    QCOMPARE(role(*model, row, r), role(*fresh, row, r));
                }
            }
        }
    }

    // AC 5: resolution stays empty; a movie whose only file is missing shows its data without a file; offline disk
    // keeps the remembered disk name.
    void movieDetailWithoutPlayableFile()
    {
        const qint64 id = fixture().addMovie(u"Yok"_s, 1999);
        exec(u"UPDATE movies SET rating = 6.5, runtime_min = 90 WHERE id = %1"_s.arg(id));
        fixture().addFile({.folderId = m_disk,
                           .relPath = u"Yok.mkv"_s,
                           .addedAt = m_nextAdded++,
                           .matchState = u"matched"_s,
                           .movieId = id,
                           .missing = true});
        MovieDetailModel detail(*m_database, *m_folders, imagesDir());
        QVERIFY(detail.load(id));
        QVERIFY(detail.valid());
        QCOMPARE(detail.title(), u"Yok"_s);
        QCOMPARE(detail.rating(), 6.5);
        QCOMPARE(detail.runtimeMin(), 90);
        QCOMPARE(detail.fileId(), 0);
        QCOMPARE(detail.resolution(), QString());
        QCOMPARE(detail.available(), false);

        const qint64 other = movie(u"Diskte"_s, 2001, m_disk);
        QVERIFY(detail.load(other));
        QCOMPARE(detail.resolution(), QString());
        QCOMPARE(detail.rating(), 0.0);
        QCOMPARE(detail.watched(), false);
        QCOMPARE(detail.savedPosition(), 0.0);
        QVERIFY(m_volumes->unmount(m_root + u"/disk"_s));
        QCOMPARE(detail.available(), false);
        QCOMPARE(detail.folderStatus(), u"offline"_s);
        QCOMPARE(detail.diskName(), u"DISK"_s);
        QVERIFY(detail.fileName().endsWith(u"Diskte.mkv"_s));
        QVERIFY(!detail.load(other + 1000) || !detail.valid());
    }

    // AC 8: the shipped migrations bring older databases to the newest version with their rows, and the grid works on
    // them.
    void shippedMigrationsReachLatest_data()
    {
        QTest::addColumn<QStringList>("shipped");
        QTest::newRow("v1") << QStringList{u"0001_initial.sql"_s};
        QTest::newRow("v2") << QStringList{u"0001_initial.sql"_s, u"0002_scan.sql"_s};
        QTest::newRow("v3") << QStringList{u"0001_initial.sql"_s, u"0002_scan.sql"_s, u"0003_parser_version.sql"_s};
    }
    void shippedMigrationsReachLatest()
    {
        QFETCH(QStringList, shipped);
        // Fresh DB of the class is the newest version.
        QCOMPARE(m_database->schemaVersion(), 5);
        const QString migrations = m_dir->path() + u"/mig-"_s + QString::number(shipped.size());
        QVERIFY(QDir().mkpath(migrations));
        for (const QString &name : shipped) {
            QVERIFY(QFile::copy(u":/migrations/"_s + name, QDir(migrations).filePath(name)));
        }
        const QString path = m_dir->path() + u"/old-"_s + QString::number(shipped.size()) + u".sqlite"_s;
        {
            auto old = Database::open(path, Database::Options{.migrationsDir = migrations});
            QVERIFY2(old, old ? "" : qPrintable(describe(old.error())));
            QCOMPARE((*old)->schemaVersion(), static_cast<int>(shipped.size()));
            QVERIFY((*old)->execute(u"INSERT INTO library_folders (id, identity_mode, rel_path, last_abs_path, "
                                    u"added_at) VALUES (1, 'path', '/x', '/x', 1)"_s));
            QVERIFY((*old)->execute(u"INSERT INTO movies (id, tmdb_id, title, year, meta_language) VALUES "
                                    u"(1, 11, 'Çember', 2001, 'tr')"_s));
            QVERIFY((*old)->execute(u"INSERT INTO media_files (id, folder_id, rel_path, added_at, parsed_kind, "
                                    u"parsed_title, parsed_year, match_state, movie_id) VALUES (1, 1, 'a.mkv', 5, "
                                    u"'movie', 'Cember', 2001, 'matched', 1)"_s));
        }
        auto db = Database::open(path);
        QVERIFY2(db, db ? "" : qPrintable(describe(db.error())));
        QCOMPARE((*db)->schemaVersion(), 5);
        auto indexes = (*db)->execute(u"SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name IN "
                                      u"('idx_files_parsed_movie', 'idx_files_series_group')"_s);
        QVERIFY(indexes && indexes->next());
        QCOMPARE(indexes->value(0).toInt(), 2);
        // A pending copy added after the upgrade joins the matched movie.
        QVERIFY((*db)->execute(u"INSERT INTO media_files (id, folder_id, rel_path, added_at, parsed_kind, "
                               u"parsed_title, parsed_year, match_state) VALUES (2, 1, 'b.mkv', 6, 'movie', 'Cember', "
                               u"2001, 'pending')"_s));
        auto items = LibraryQueries(**db).gridItems(ShelfItem::Kind::Movie);
        QVERIFY2(items, items ? "" : qPrintable(describe(items.error())));
        QCOMPARE(items->size(), 1);
        QCOMPARE(items->at(0).item.title, u"Çember"_s);
        QCOMPARE(items->at(0).item.pending, false);
        QCOMPARE(items->at(0).item.addedAt, 6);
    }
};

QTEST_GUILESS_MAIN(TestLibraryQueriesQa)
#include "tst_library_queries_qa.moc"
