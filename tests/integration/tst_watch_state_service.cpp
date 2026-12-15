// SPDX-License-Identifier: GPL-3.0-or-later
// T-027 (US-017): marks set by hand on a real database, and what the shelf, grid and series queries say afterwards.
#include "Clock.h"
#include "Database.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/LibraryQueries.h"
#include "library/WatchStateService.h"
#include "repositories/PlaybackStateRepository.h"

#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestWatchStateService : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<PlaybackStateRepository> m_states;
    std::unique_ptr<WatchStateService> m_service;
    qint64 m_folder = 0;

    qint64 addFile(const QString &name, std::optional<qint64> movie, std::optional<qint64> episode,
                   bool missing = false)
    {
        LibraryFixtureBuilder::File file;
        file.folderId = m_folder;
        file.relPath = name;
        file.matchState = u"matched"_s;
        file.parsedKind = episode ? u"episode"_s : u"movie"_s;
        file.movieId = movie;
        file.episodeId = episode;
        file.missing = missing;
        return LibraryFixtureBuilder(*m_database).addFile(file);
    }

    [[nodiscard]] PlaybackState state(qint64 fileId) const
    {
        const auto stored = m_states->get(fileId);
        return stored && *stored ? **stored : PlaybackState{};
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_clock.set(1'700'000'000);
        auto database = Database::open(m_dir->dataFilePath(u"library.sqlite"_s));
        QVERIFY(database.has_value());
        m_database = std::move(*database);
        m_states = std::make_unique<PlaybackStateRepository>(*m_database, m_clock);
        m_service = std::make_unique<WatchStateService>(*m_database, m_clock);
        m_folder = LibraryFixtureBuilder(*m_database).addFolder(u"/arsiv"_s);
    }

    void cleanup()
    {
        m_service.reset();
        m_states.reset();
        m_database.reset();
        m_dir.reset();
    }

    void fileMark()
    {
        const qint64 movie = LibraryFixtureBuilder(*m_database).addMovie(u"Film"_s, 2020);
        const qint64 file = addFile(u"a.mkv"_s, movie, std::nullopt);
        QVERIFY(m_states->savePosition(file, 1200.0, 6000.0));
        QVERIFY(m_states->setTracks(file, u"aid:2"_s, {}));
        QSignalSpy changed(m_service.get(), &WatchStateService::changed);
        QVERIFY(m_service->markFile(file, true));
        QCOMPARE(changed.count(), 1);
        QVERIFY(state(file).watched);
        QCOMPARE(state(file).watchedAt, std::optional<qint64>(1'700'000'000));
        QCOMPARE(state(file).positionS, std::nullopt);
        QCOMPARE(state(file).audioTrack, u"aid:2"_s);
        QVERIFY(m_service->markFile(file, false));
        QVERIFY(!state(file).watched);
        QCOMPARE(state(file).watchedAt, std::nullopt);
        QCOMPARE(state(file).audioTrack, u"aid:2"_s);
        QCOMPARE(changed.count(), 2);
    }

    void movieMarkCoversEveryFile()
    {
        LibraryFixtureBuilder builder(*m_database);
        const qint64 movie = builder.addMovie(u"Film"_s, 2020);
        const qint64 other = builder.addMovie(u"Baska"_s, 2021);
        const qint64 a = addFile(u"a.mkv"_s, movie, std::nullopt);
        const qint64 b = addFile(u"b.mkv"_s, movie, std::nullopt);
        const qint64 c = addFile(u"c.mkv"_s, other, std::nullopt);
        QVERIFY(m_states->savePosition(b, 1500.0, 6000.0));
        const LibraryQueries queries(*m_database);
        const auto recent = [&](qint64 id) {
            const auto items = queries.recentlyAdded(20);
            for (const ShelfItem &item : items.value()) {
                if (item.itemId == id) {
                    return item;
                }
            }
            return ShelfItem{};
        };
        QCOMPARE(recent(movie).progress, 0.25);

        QVERIFY(m_service->markMovie(movie, true));
        QVERIFY(state(a).watched && state(b).watched && !state(c).watched);
        QVERIFY(recent(movie).watched);
        QCOMPARE(recent(movie).progress, 0.0);
        QVERIFY(!recent(other).watched);
        QVERIFY(queries.movieDetail(movie).value()->watched);

        QVERIFY(m_service->markMovie(movie, false));
        QVERIFY(!state(a).watched && !state(b).watched);
        QVERIFY(!queries.movieDetail(movie).value()->watched);
    }

    void seasonMark()
    {
        LibraryFixtureBuilder builder(*m_database);
        const qint64 series = builder.addSeries(u"Dizi"_s, 2020);
        const qint64 e1 = addFile(u"s1e1.mkv"_s, std::nullopt, builder.addEpisode(series, 1, 1));
        const qint64 e2 = addFile(u"s1e2.mkv"_s, std::nullopt, builder.addEpisode(series, 1, 2));
        const qint64 gone = addFile(u"s1e3.mkv"_s, std::nullopt, builder.addEpisode(series, 1, 3), true);
        const qint64 next = addFile(u"s2e1.mkv"_s, std::nullopt, builder.addEpisode(series, 2, 1));
        QVERIFY(m_service->markFile(e1, true));
        QVERIFY(m_states->savePosition(e2, 300.0, 3000.0));
        m_clock.advance(100);
        QVERIFY(m_service->markSeason(series, 1));
        QVERIFY(state(e1).watched && state(e2).watched);
        QCOMPARE(state(e1).watchedAt, std::optional<qint64>(1'700'000'000)); // it was watched already
        QCOMPARE(state(e2).watchedAt, std::optional<qint64>(1'700'000'100));
        QCOMPARE(state(e2).positionS, std::nullopt);
        QVERIFY(!state(gone).watched); // not on disk
        QVERIFY(!state(next).watched);

        // The poster is watched only with every episode on disk.
        const LibraryQueries queries(*m_database);
        auto items = queries.gridItems(ShelfItem::Kind::Series);
        QVERIFY(!items->constFirst().item.watched);
        QCOMPARE(items->constFirst().item.progress, 2.0 / 3.0);
        QVERIFY(m_service->markSeason(series, 2));
        items = queries.gridItems(ShelfItem::Kind::Series);
        QVERIFY(items->constFirst().item.watched);
    }
};

QTEST_GUILESS_MAIN(TestWatchStateService)
#include "tst_watch_state_service.moc"
