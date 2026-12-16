// SPDX-License-Identifier: GPL-3.0-or-later
// T-016 (US-002 - US-005): Home's data. LibraryQueries' "Recently added" rules (newest first, a series by its latest
// episode, grouping, pending items with the parsed title, no unmatched / extra / missing files, limit 20) and "Play"
// file choice; RecentShelfModel row updates; HomeViewModel modes (setup -> preparing -> home), featured item,
// navigation and the end-to-end path scan -> TMDB match -> poster on the shelf against the fake TMDB server.
#include "AppContext.h"
#include "AssumeFilesProbe.h"
#include "Clock.h"
#include "Database.h"
#include "FakeTmdbServer.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QUrl>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr int kWaitMs = 30'000;

} // namespace

class TestLibraryHome : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    AssumeFilesProbe m_files;
    std::unique_ptr<FakeTmdbServer> m_server;
    std::unique_ptr<AppContext> m_context;
    qint64 m_folderId = 0;
    QString m_folderPath;

    QString fsPath(const QString &relative) const { return QDir::cleanPath(m_dir->path() + u"/fs/"_s + relative); }
    QString imagesDir() const { return m_dir->dataFilePath(u"images"_s); }

    void touch(const QString &relative) const
    {
        QDir().mkpath(QFileInfo(fsPath(relative)).absolutePath());
        QFile file(fsPath(relative));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(5));
    }

    // The application graph (AppContext) on a temporary profile; `follow`: added folders are scanned and pending files
    // matched against the fake TMDB server.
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
    LibraryQueries queries() const { return LibraryQueries(database()); }

    // A folder row the FolderService knows (path mode, online).
    void addFolderRow()
    {
        m_folderPath = QFileInfo(fsPath(u"Filmler"_s)).absoluteFilePath();
        QDir().mkpath(m_folderPath);
        m_folderPath = QFileInfo(m_folderPath).canonicalFilePath();
        m_folderId = LibraryFixtureBuilder(database()).addFolder(m_folderPath);
        QVERIFY(m_folderId > 0);
        m_context->folders().refresh();
    }

    LibraryFixtureBuilder::File movieFile(qint64 movieId, const QString &relPath, qint64 addedAt) const
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = relPath;
        file.addedAt = addedAt;
        file.matchState = u"matched"_s;
        file.parsedKind = u"movie"_s;
        file.parsedTitle = relPath;
        file.movieId = movieId;
        return file;
    }

    LibraryFixtureBuilder::File episodeFile(qint64 episodeId, const QString &relPath, qint64 addedAt) const
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = relPath;
        file.addedAt = addedAt;
        file.matchState = u"matched"_s;
        file.parsedKind = u"episode"_s;
        file.parsedTitle = u"Show"_s;
        file.seriesGroupKey = u"show"_s;
        file.episodeId = episodeId;
        return file;
    }

    LibraryFixtureBuilder::File pendingFile(const QString &kind, const QString &title, std::optional<int> year,
                                            const QString &relPath, qint64 addedAt) const
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folderId;
        file.relPath = relPath;
        file.addedAt = addedAt;
        file.parsedKind = kind;
        file.parsedTitle = title;
        file.parsedYear = year;
        if (kind == u"episode"_s) {
            file.seriesGroupKey = title.toLower();
        }
        return file;
    }

    static QStringList titles(const QList<ShelfItem> &items)
    {
        QStringList out;
        for (const ShelfItem &item : items) {
            out.append(item.title);
        }
        return out;
    }

    bool settle()
    {
        return QTest::qWaitFor(
            [this] {
                if (!m_context->scans().isIdle() || !m_context->matches().isIdle()) {
                    return false;
                }
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                return m_context->scans().isIdle() && m_context->matches().isIdle();
            },
            kWaitMs);
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        build(false);
        addFolderRow();
    }

    void cleanup()
    {
        m_context.reset();
        m_server.reset();
        m_dir.reset();
    }

    // ------------------------------------------------------------------ LibraryQueries
    void recentIsNewestFirstAndSeriesByLatestEpisode()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 a = fx.addMovie(u"Alpha"_s, 2001);
        const qint64 b = fx.addMovie(u"Beta"_s, 2002);
        const qint64 show = fx.addSeries(u"Show"_s, 2010);
        QVERIFY(fx.addFile(movieFile(a, u"a1.mkv"_s, 100)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 1), u"s1.mkv"_s, 200)) > 0);
        QVERIFY(fx.addFile(movieFile(b, u"b.mkv"_s, 300)) > 0);
        QVERIFY(fx.addFile(movieFile(a, u"a2.mkv"_s, 500)) > 0); // a second file of Alpha: still one item
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Pending"_s, 2020, u"p.mkv"_s, 400)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 2), u"s2.mkv"_s, 600)) > 0); // newest episode

        auto recent = queries().recentlyAdded(20);
        QVERIFY(recent.has_value());
        QCOMPARE(titles(*recent), (QStringList{u"Show"_s, u"Alpha"_s, u"Pending"_s, u"Beta"_s}));
        QCOMPARE(recent->at(0).kind, ShelfItem::Kind::Series);
        QCOMPARE(recent->at(0).itemId, show);
        QCOMPARE(recent->at(0).addedAt, 600);
        QCOMPARE(recent->at(1).itemId, a);
        QVERIFY(recent->at(2).pending);
        QCOMPARE(recent->at(2).itemId, 0);
        QCOMPARE(recent->at(2).year, std::optional<int>(2020));
        QCOMPARE(queries().shelfItemCount().value_or(-1), 4);
    }

    void unmatchedExtrasAndMissingAreNotOnTheShelf()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 kept = fx.addMovie(u"Kept"_s, 1999);
        QVERIFY(fx.addFile(movieFile(kept, u"kept.mkv"_s, 10)) > 0);
        LibraryFixtureBuilder::File unmatched = pendingFile(u"movie"_s, u"Unmatched"_s, {}, u"u.mkv"_s, 90);
        unmatched.matchState = u"unmatched"_s;
        QVERIFY(fx.addFile(unmatched) > 0);
        LibraryFixtureBuilder::File unknown = pendingFile(u"unknown"_s, u"Unknown"_s, {}, u"x.mkv"_s, 91);
        unknown.matchState = u"unmatched"_s;
        QVERIFY(fx.addFile(unknown) > 0);
        LibraryFixtureBuilder::File extra = movieFile(fx.addMovie(u"Extra"_s, 2000), u"trailer.mkv"_s, 92);
        extra.isExtra = true;
        QVERIFY(fx.addFile(extra) > 0);
        LibraryFixtureBuilder::File missing = movieFile(fx.addMovie(u"Missing"_s, 2000), u"gone.mkv"_s, 93);
        missing.missing = true;
        QVERIFY(fx.addFile(missing) > 0);
        LibraryFixtureBuilder::File pendingExtra = pendingFile(u"movie"_s, u"Bonus"_s, {}, u"bonus.mkv"_s, 94);
        pendingExtra.isExtra = true;
        QVERIFY(fx.addFile(pendingExtra) > 0);

        auto recent = queries().recentlyAdded(20);
        QVERIFY(recent.has_value());
        QCOMPARE(titles(*recent), QStringList{u"Kept"_s});
        QCOMPARE(queries().shelfItemCount().value_or(-1), 1);
    }

    void pendingFilesAreGroupedLikeMatching()
    {
        LibraryFixtureBuilder fx(database());
        // Two episodes of one series group: one poster with the parsed title.
        QVERIFY(fx.addFile(pendingFile(u"episode"_s, u"Dark"_s, {}, u"dark1.mkv"_s, 10)) > 0);
        LibraryFixtureBuilder::File second = pendingFile(u"episode"_s, u"Dark"_s, {}, u"dark2.mkv"_s, 20);
        second.parsedSeason = 1;
        second.parsedEpisode = 2;
        QVERIFY(fx.addFile(second) > 0);
        // Same title, different years: two movies; same title and year in two files: one.
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Dune"_s, 1984, u"dune84.mkv"_s, 30)) > 0);
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Dune"_s, 2021, u"dune21.mkv"_s, 40)) > 0);
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Dune"_s, 2021, u"dune21-cd2.mkv"_s, 50)) > 0);
        // A movie without a year.
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Nameless"_s, {}, u"nameless.mkv"_s, 5)) > 0);

        auto recent = queries().recentlyAdded(20);
        QVERIFY(recent.has_value());
        QCOMPARE(recent->size(), 4);
        QCOMPARE(recent->at(0).title, u"Dune"_s);
        QCOMPARE(recent->at(0).year, std::optional<int>(2021));
        QCOMPARE(recent->at(0).addedAt, 50);
        QCOMPARE(recent->at(1).year, std::optional<int>(1984));
        QCOMPARE(recent->at(2).kind, ShelfItem::Kind::Series);
        QCOMPARE(recent->at(2).title, u"Dark"_s);
        QCOMPARE(recent->at(2).groupKey, u"dark"_s);
        QVERIFY(recent->at(2).pending);
        QCOMPARE(recent->at(3).title, u"Nameless"_s);
        QCOMPARE(recent->at(3).year, std::nullopt);
        for (const ShelfItem &item : *recent) {
            QVERIFY(item.pending);
            QVERIFY(item.posterFile.isEmpty());
        }
    }

    void recentIsLimitedToTwenty()
    {
        LibraryFixtureBuilder fx(database());
        for (int i = 0; i < 25; ++i) {
            QVERIFY(fx.addFile(movieFile(fx.addMovie(u"M%1"_s.arg(i), 2000), u"m%1.mkv"_s.arg(i), 1000 + i)) > 0);
        }
        auto recent = queries().recentlyAdded(20);
        QVERIFY(recent.has_value());
        QCOMPARE(recent->size(), 20);
        QCOMPARE(recent->constFirst().title, u"M24"_s);
        QCOMPARE(recent->constLast().title, u"M5"_s);
        QCOMPARE(queries().shelfItemCount().value_or(-1), 25);
        // Same added_at: the newer row first.
        QVERIFY(fx.addFile(movieFile(fx.addMovie(u"Tie A"_s, 2000), u"ta.mkv"_s, 5000)) > 0);
        QVERIFY(fx.addFile(movieFile(fx.addMovie(u"Tie B"_s, 2000), u"tb.mkv"_s, 5000)) > 0);
        QCOMPARE(titles(queries().recentlyAdded(2).value()), (QStringList{u"Tie B"_s, u"Tie A"_s}));
    }

    void firstPlayableFile()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 movie = fx.addMovie(u"Big"_s, 2000);
        LibraryFixtureBuilder::File small = movieFile(movie, u"small.mkv"_s, 1);
        small.sizeBytes = 100;
        LibraryFixtureBuilder::File big = movieFile(movie, u"big.mkv"_s, 2);
        big.sizeBytes = 900;
        LibraryFixtureBuilder::File gone = movieFile(movie, u"gone.mkv"_s, 3);
        gone.sizeBytes = 5000;
        gone.missing = true;
        QVERIFY(fx.addFile(small) > 0);
        const qint64 bigId = fx.addFile(big);
        QVERIFY(fx.addFile(gone) > 0);
        ShelfItem movieItem{.kind = ShelfItem::Kind::Movie, .itemId = movie};
        auto file = queries().firstPlayable(movieItem);
        QVERIFY(file.has_value() && file->has_value());
        QCOMPARE((*file)->fileId, bigId);
        QCOMPARE((*file)->relPath, u"big.mkv"_s);
        QCOMPARE((*file)->folderId, m_folderId);

        const qint64 show = fx.addSeries(u"Show"_s, 2010);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 0, 1), u"special.mkv"_s, 1)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 2, 1), u"s2e1.mkv"_s, 2)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 3), u"s1e3.mkv"_s, 3)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 2), u"s1e2.mkv"_s, 4)) > 0);
        ShelfItem seriesItem{.kind = ShelfItem::Kind::Series, .itemId = show};
        QCOMPARE(queries().firstPlayable(seriesItem).value()->relPath, u"s1e2.mkv"_s);

        // Pending: by the parsed season / episode (specials last), and a movie by title + year.
        LibraryFixtureBuilder::File p1 = pendingFile(u"episode"_s, u"Dark"_s, {}, u"dark-s2e1.mkv"_s, 1);
        p1.parsedSeason = 2;
        p1.parsedEpisode = 1;
        LibraryFixtureBuilder::File p2 = pendingFile(u"episode"_s, u"Dark"_s, {}, u"dark-s1e4.mkv"_s, 2);
        p2.parsedSeason = 1;
        p2.parsedEpisode = 4;
        LibraryFixtureBuilder::File p0 = pendingFile(u"episode"_s, u"Dark"_s, {}, u"dark-s0e1.mkv"_s, 3);
        p0.parsedSeason = 0;
        p0.parsedEpisode = 1;
        QVERIFY(fx.addFile(p1) > 0 && fx.addFile(p2) > 0 && fx.addFile(p0) > 0);
        ShelfItem pendingSeries{
            .kind = ShelfItem::Kind::Series, .pending = true, .title = u"Dark"_s, .groupKey = u"dark"_s};
        QCOMPARE(queries().firstPlayable(pendingSeries).value()->relPath, u"dark-s1e4.mkv"_s);
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Dune"_s, 2021, u"dune21.mkv"_s, 1)) > 0);
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Dune"_s, 1984, u"dune84.mkv"_s, 1)) > 0);
        ShelfItem pendingMovie{.kind = ShelfItem::Kind::Movie, .pending = true, .title = u"Dune"_s, .year = 1984};
        QCOMPARE(queries().firstPlayable(pendingMovie).value()->relPath, u"dune84.mkv"_s);
        // T-022: a copy in a preferred (online) folder first; a series still starts with its first episode.
        const qint64 other = fx.addFolder(m_dir->path() + u"/other"_s);
        QVERIFY(other > 0);
        small.relPath = u"small-online.mkv"_s;
        small.folderId = other;
        const qint64 smallId = fx.addFile(small);
        QCOMPARE(queries().firstPlayable(movieItem, {other}).value()->fileId, smallId);
        QCOMPARE(queries().firstPlayable(movieItem, {m_folderId}).value()->fileId, bigId);
        LibraryFixtureBuilder::File later = episodeFile(fx.addEpisode(show, 3, 1), u"s3e1.mkv"_s, 9);
        later.folderId = other;
        QVERIFY(fx.addFile(later) > 0);
        QCOMPARE(queries().firstPlayable(seriesItem, {other}).value()->relPath, u"s1e2.mkv"_s);

        // The player's title line.
        QCOMPARE(queries().playTitle(bigId).value(), u"Big"_s);
        QCOMPARE(queries().playTitle(queries().firstPlayable(pendingSeries).value()->fileId).value(),
                 u"Dark – S01E04"_s);
        QCOMPARE(queries().playTitle(queries().firstPlayable(pendingMovie).value()->fileId).value(), u"Dune"_s);
        QCOMPARE(queries().playTitle(9999).value(), QString());

        ShelfItem none{.kind = ShelfItem::Kind::Movie, .itemId = 9999};
        QCOMPARE(queries().firstPlayable(none).value(), std::nullopt);
    }

    // ------------------------------------------------------------------ RecentShelfModel
    void shelfModelRolesAndUpdates()
    {
        RecentShelfModel model(u"/data/images"_s);
        const QList<ShelfItem> first{
            {.kind = ShelfItem::Kind::Movie,
             .itemId = 1,
             .title = u"A"_s,
             .year = 2001,
             .posterFile = u"posters/a.jpg"_s},
            {.kind = ShelfItem::Kind::Series, .pending = true, .title = u"B"_s, .groupKey = u"b"_s},
        };
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy count(&model, &RecentShelfModel::countChanged);
        model.setItems(first);
        QCOMPARE(reset.size(), 1);
        QCOMPARE(count.size(), 1);
        QCOMPARE(model.rowCount(), 2);
        const QHash<int, QByteArray> roles = model.roleNames();
        QCOMPARE(roles.value(RecentShelfModel::ItemIdRole), "itemId");
        QCOMPARE(roles.value(RecentShelfModel::PosterUrlRole), "posterUrl");
        QCOMPARE(roles.value(RecentShelfModel::MatchPendingRole), "matchPending");
        QCOMPARE(model.data(model.index(0), RecentShelfModel::PosterUrlRole).toString(),
                 QUrl::fromLocalFile(u"/data/images/posters/a.jpg"_s).toString());
        QCOMPARE(model.data(model.index(0), RecentShelfModel::KindRole).toString(), u"movie"_s);
        QCOMPARE(model.data(model.index(0), RecentShelfModel::YearRole).toInt(), 2001);
        QCOMPARE(model.data(model.index(1), RecentShelfModel::PosterUrlRole).toString(), QString());
        QCOMPARE(model.data(model.index(1), RecentShelfModel::KindRole).toString(), u"series"_s);
        QCOMPARE(model.data(model.index(1), RecentShelfModel::MatchPendingRole).toBool(), true);
        QCOMPARE(model.data(model.index(1), RecentShelfModel::YearRole).toInt(), 0);

        // The same posters with a new image: dataChanged only (scroll position and focus stay).
        QList<ShelfItem> second = first;
        second[0].posterFile = u"posters/a2.jpg"_s;
        model.setItems(second);
        QCOMPARE(reset.size(), 1);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.constFirst().at(0).toModelIndex().row(), 0);
        model.setItems(second);
        QCOMPARE(changed.size(), 1);
        // A new poster in front: one inserted row, no reset (T-018: the shelf keeps its scroll position and focus).
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);
        second.prepend({.kind = ShelfItem::Kind::Movie, .itemId = 7, .title = u"New"_s});
        model.setItems(second);
        QCOMPARE(reset.size(), 1);
        QCOMPARE(inserted.size(), 1);
        QCOMPARE(inserted.constFirst().at(1).toInt(), 0);
        QCOMPARE(count.size(), 2);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0), RecentShelfModel::TitleRole).toString(), u"New"_s);
        // The oldest one leaves the shelf and the pending series moves to the front: removed + moved rows.
        QList<ShelfItem> third{second.at(2), second.at(0)};
        model.setItems(third);
        QCOMPARE(reset.size(), 1);
        QCOMPARE(removed.size(), 1);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.items(), third);
        QCOMPARE(model.data(model.index(0), RecentShelfModel::MatchPendingRole).toBool(), true);
        // Most rows replaced: reset.
        const QList<ShelfItem> fourth{{.kind = ShelfItem::Kind::Movie, .itemId = 20, .title = u"X"_s},
                                      {.kind = ShelfItem::Kind::Movie, .itemId = 21, .title = u"Y"_s}};
        model.setItems(fourth);
        QCOMPARE(reset.size(), 2);
        QCOMPARE(model.items(), fourth);
    }

    // ------------------------------------------------------------------ HomeViewModel
    void emptyLibraryShowsSetup()
    {
        QCOMPARE(home().mode(), u"setup"_s);
        QVERIFY(!home().homeHero().valid);
        QCOMPARE(home().itemCount(), 0);
        QCOMPARE(home().recentModel()->rowCount(), 0);
        QVERIFY(!home().scanning());
        QVERIFY(!home().playHero());
        QVERIFY(!home().openHeroDetails());
    }

    void heroIsTheNewestItem()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 old = fx.addMovie(u"Old"_s, 1990, u"posters/old.jpg"_s, u"backdrops/old.jpg"_s);
        const qint64 show =
            fx.addSeries(u"New Show"_s, 2019, u"posters/new.jpg"_s, u"backdrops/new.jpg"_s, u"A new show."_s);
        QVERIFY(fx.addFile(movieFile(old, u"old.mkv"_s, 10)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 1), u"new.mkv"_s, 20)) > 0);
        QSignalSpy mode(&home(), &HomeViewModel::modeChanged);
        QSignalSpy hero(&home(), &HomeViewModel::homeHeroChanged);
        home().refresh();
        QCOMPARE(home().mode(), u"home"_s);
        QCOMPARE(mode.size(), 1);
        QCOMPARE(hero.size(), 1);
        const HomeHero h = home().homeHero();
        QVERIFY(h.valid);
        QCOMPARE(h.kind, u"series"_s);
        QCOMPARE(h.itemId, show);
        QCOMPARE(h.title, u"New Show"_s);
        QCOMPARE(h.year, 2019);
        QCOMPARE(h.overview, u"A new show."_s);
        QCOMPARE(h.backdropUrl, QUrl::fromLocalFile(QDir(imagesDir()).filePath(u"backdrops/new.jpg"_s)).toString());
        QVERIFY(!h.pending);
        QCOMPARE(home().itemCount(), 2);
        // Nothing changed: no signals.
        home().refresh();
        QCOMPARE(hero.size(), 1);
        QCOMPARE(mode.size(), 1);
    }

    void libraryChangesReloadOnTheNextTurn()
    {
        LibraryFixtureBuilder fx(database());
        QVERIFY(fx.addFile(movieFile(fx.addMovie(u"One"_s, 2000), u"one.mkv"_s, 10)) > 0);
        // Folder changes (the count of the folder list) reload Home once, after the current turn.
        m_context->folders().refresh();
        m_context->folders().refresh();
        QVERIFY(home().refreshPending());
        QCOMPARE(home().itemCount(), 0);
        QTRY_COMPARE(home().itemCount(), 1);
        QVERIFY(!home().refreshPending());
        QCOMPARE(home().mode(), u"home"_s);
        // Removing the folder removes its items: back to setup.
        QVERIFY(m_context->folders().removeFolder(m_folderId).has_value());
        QTRY_COMPARE(home().mode(), u"setup"_s);
        QCOMPARE(home().recentModel()->rowCount(), 0);
        QVERIFY(!home().homeHero().valid);
    }

    void openRecentGoesToDetailPages()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 movie = fx.addMovie(u"Movie"_s, 2000);
        const qint64 show = fx.addSeries(u"Show"_s, 2001);
        QVERIFY(fx.addFile(movieFile(movie, u"movie.mkv"_s, 10)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 1), u"show.mkv"_s, 20)) > 0);
        QVERIFY(fx.addFile(pendingFile(u"movie"_s, u"Pending"_s, {}, u"pending.mkv"_s, 30)) > 0);
        home().refresh();
        Router &router = m_context->router();
        router.start();
        QVERIFY(!home().openRecent(0)); // pending: no detail page
        QVERIFY(!home().openHeroDetails());
        QCOMPARE(router.currentPage(), Router::Page::Home);
        QVERIFY(home().openRecent(1));
        QCOMPARE(router.currentPage(), Router::Page::Series);
        QCOMPARE(router.currentProperties().value(u"itemId"_s).toLongLong(), show);
        router.back();
        QVERIFY(home().openRecent(2));
        QCOMPARE(router.currentPage(), Router::Page::Movie);
        QCOMPARE(router.currentProperties().value(u"itemId"_s).toLongLong(), movie);
        QVERIFY(!home().openRecent(3));
        QVERIFY(!home().openRecent(-1));
    }

    void playHeroOpensThePlayerWithTheFile()
    {
        LibraryFixtureBuilder fx(database());
        const qint64 show = fx.addSeries(u"Show"_s, 2001);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 2), u"Show/S01E02.mkv"_s, 20)) > 0);
        QVERIFY(fx.addFile(episodeFile(fx.addEpisode(show, 1, 1), u"Show/S01E01.mkv"_s, 10)) > 0);
        home().refresh();
        Router &router = m_context->router();
        router.start();
        QVERIFY(home().playHero());
        QCOMPARE(router.currentPage(), Router::Page::Player);
        QCOMPARE(router.currentProperties().value(u"filePath"_s).toString(),
                 QDir(m_folderPath).filePath(u"Show/S01E01.mkv"_s));

        // A movie hero plays its (largest) file.
        router.start();
        const qint64 movie = fx.addMovie(u"Movie"_s, 2000);
        QVERIFY(fx.addFile(movieFile(movie, u"Movie (2000).mkv"_s, 30)) > 0);
        home().refresh();
        QCOMPARE(home().homeHero().itemId, movie);
        QVERIFY(home().playHero());
        QCOMPARE(router.currentProperties().value(u"filePath"_s).toString(),
                 QDir(m_folderPath).filePath(u"Movie (2000).mkv"_s));
    }

    // US-003 + US-004 end to end: adding a folder to an empty library shows "preparing" while it is scanned, then
    // Home with the matched items and their posters downloaded below images/.
    void firstScanPreparesThenMatchesWithPosters()
    {
        cleanup();
        m_dir = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        build(true);
        touch(u"arsiv/Inception (2010)/Inception (2010).mkv"_s);
        touch(u"arsiv/Breaking.Bad.S01E02.720p.mkv"_s);
        touch(u"arsiv/Breaking.Bad.S01E01.720p.mkv"_s);
        touch(u"arsiv/Trailer.mkv"_s);
        QCOMPARE(home().mode(), u"setup"_s);

        QStringList modes;
        connect(&home(), &HomeViewModel::modeChanged, this, [&] { modes.append(home().mode()); });
        const auto added = m_context->folders().addFolder(QFileInfo(fsPath(u"arsiv"_s)).canonicalFilePath());
        QVERIFY(added.has_value());
        QCOMPARE(home().mode(), u"preparing"_s); // the scan started synchronously
        QVERIFY(home().scanning());
        QVERIFY(settle());
        QTRY_VERIFY(!home().refreshPending());
        // Straight from "preparing" to "home": no "setup" in between when the last batch lands.
        QCOMPARE(modes, (QStringList{u"preparing"_s, u"home"_s}));
        QVERIFY(!home().scanning());

        const RecentShelfModel *model = home().recentModel();
        QCOMPARE(model->rowCount(), 2);
        QStringList shown;
        for (int row = 0; row < model->rowCount(); ++row) {
            const QModelIndex index = model->index(row);
            QVERIFY(!model->data(index, RecentShelfModel::MatchPendingRole).toBool());
            shown.append(model->data(index, RecentShelfModel::TitleRole).toString());
            const QUrl poster(model->data(index, RecentShelfModel::PosterUrlRole).toString());
            QVERIFY2(poster.isLocalFile(), qPrintable(poster.toString()));
            QVERIFY2(poster.toLocalFile().startsWith(imagesDir() + u"/posters/"_s), qPrintable(poster.toString()));
            QVERIFY2(QFileInfo::exists(poster.toLocalFile()), qPrintable(poster.toLocalFile()));
        }
        shown.sort();
        QCOMPARE(shown, (QStringList{u"Breaking Bad"_s, u"Inception"_s}));
        QCOMPARE(home().itemCount(), 2);
        QVERIFY(home().homeHero().valid);
        QVERIFY(!home().homeHero().title.isEmpty());
    }

    // A scan of a library that already has items keeps Home as it is (only the top bar's pill shows it).
    void rescanOfAFilledLibraryIsNotPreparing()
    {
        cleanup();
        m_dir = std::make_unique<TempDataDir>();
        m_server = std::make_unique<FakeTmdbServer>();
        QVERIFY(m_server->listen());
        build(true);
        touch(u"arsiv/The.Matrix.1999.1080p.BluRay.x264.mkv"_s);
        QVERIFY(m_context->folders().addFolder(QFileInfo(fsPath(u"arsiv"_s)).canonicalFilePath()).has_value());
        QVERIFY(settle());
        QTRY_COMPARE(home().mode(), u"home"_s);
        touch(u"arsiv/2001.A.Space.Odyssey.1968.mkv"_s);
        QSignalSpy mode(&home(), &HomeViewModel::modeChanged);
        QSignalSpy scan(&home(), &HomeViewModel::scanStateChanged);
        m_context->scans().rescanAll();
        QVERIFY(home().scanning());
        QVERIFY(settle());
        QTRY_COMPARE(home().itemCount(), 2);
        QVERIFY(!scan.isEmpty());
        QCOMPARE(mode.size(), 0);
        QCOMPARE(home().mode(), u"home"_s);
    }
};

QTEST_MAIN(TestLibraryHome)
#include "tst_library_home.moc"
