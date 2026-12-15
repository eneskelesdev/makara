// SPDX-License-Identifier: GPL-3.0-or-later
// T-028 (US-018): what "Continue watching" holds, on a real database: half-watched movies and episodes, the next
// episode, order, limit, removal, and the series page's next episode following the same rule.
#include "Clock.h"
#include "Database.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/LibraryQueries.h"
#include "library/WatchStateService.h"
#include "repositories/PlaybackStateRepository.h"

#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

class TestContinueWatching : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<PlaybackStateRepository> m_states;
    std::unique_ptr<WatchStateService> m_watch;
    qint64 m_folder = 0;
    qint64 m_otherFolder = 0;
    int m_files = 0;

    qint64 addFile(std::optional<qint64> movie, std::optional<qint64> episode, qint64 folder = 0, bool missing = false)
    {
        LibraryFixtureBuilder::File file;
        file.folderId = folder > 0 ? folder : m_folder;
        file.relPath = u"%1.mkv"_s.arg(++m_files);
        file.matchState = u"matched"_s;
        file.parsedKind = episode ? u"episode"_s : u"movie"_s;
        file.movieId = movie;
        file.episodeId = episode;
        file.missing = missing;
        return LibraryFixtureBuilder(*m_database).addFile(file);
    }

    qint64 addEpisode(qint64 series, int season, int episode, bool missing = false)
    {
        return addFile(std::nullopt, LibraryFixtureBuilder(*m_database).addEpisode(series, season, episode), 0,
                       missing);
    }

    // Each a second later than the one before.
    void stopAt(qint64 file, double position)
    {
        m_clock.advance(1);
        QVERIFY(m_states->savePosition(file, position, 3000.0));
    }
    void finish(qint64 file)
    {
        m_clock.advance(1);
        QVERIFY(m_states->finish(file, 3000.0));
    }

    [[nodiscard]] QList<ContinueItem> items(int limit = 20) const
    {
        return LibraryQueries(*m_database).continueWatching(limit).value();
    }

    // "S2E6 next" / "S2E5 at 600" / "movie at 600", one per card.
    [[nodiscard]] QStringList cards() const
    {
        QStringList list;
        for (const ContinueItem &item : items()) {
            const QString name =
                item.kind == ShelfItem::Kind::Movie ? u"movie"_s : u"S%1E%2"_s.arg(item.season).arg(item.episode);
            list.append(item.upNext ? name + u" next"_s : name + u" at "_s + QString::number(item.positionS));
        }
        return list;
    }

    [[nodiscard]] QString seriesNext(qint64 series) const
    {
        const auto next = LibraryQueries(*m_database).nextEpisode(series).value();
        return next ? u"S%1E%2"_s.arg(next->season).arg(next->episode) : QString();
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
        m_watch = std::make_unique<WatchStateService>(*m_database, m_clock);
        m_folder = LibraryFixtureBuilder(*m_database).addFolder(u"/arsiv"_s);
        m_otherFolder = LibraryFixtureBuilder(*m_database).addFolder(u"/yedek"_s);
    }

    void cleanup()
    {
        m_watch.reset();
        m_states.reset();
        m_database.reset();
        m_dir.reset();
    }

    void movies()
    {
        LibraryFixtureBuilder builder(*m_database);
        const qint64 movie = builder.addMovie(u"Film"_s, 2020, {}, u"backdrops/f.jpg"_s, u"Özet."_s);
        const qint64 file = addFile(movie, std::nullopt);
        const qint64 copy = addFile(movie, std::nullopt);
        QVERIFY(cards().isEmpty());
        stopAt(file, 29.0); // not started
        QVERIFY(cards().isEmpty());
        stopAt(file, 2700.0); // 90 %
        QVERIFY(cards().isEmpty());
        stopAt(file, 600.0);
        QCOMPARE(cards(), QStringList{u"movie at 600"_s});
        const ContinueItem item = items().constFirst();
        QCOMPARE(item.itemId, movie);
        QCOMPARE(item.title, u"Film"_s);
        QCOMPARE(item.year, std::optional<int>(2020));
        QCOMPARE(item.overview, u"Özet."_s);
        QCOMPARE(item.backdropFile, u"backdrops/f.jpg"_s);
        QCOMPARE(item.file.fileId, file);
        QCOMPARE(item.durationS, 3000.0);
        stopAt(copy, 900.0); // one card, the file played last
        QCOMPARE(cards(), QStringList{u"movie at 900"_s});
        finish(copy);
        QVERIFY(cards().isEmpty());
    }

    void halfWatchedEpisode()
    {
        const qint64 series = LibraryFixtureBuilder(*m_database).addSeries(u"Dizi"_s, 2020);
        const qint64 e1 = addEpisode(series, 1, 1);
        const qint64 e2 = addEpisode(series, 1, 2);
        addEpisode(series, 1, 3);
        QVERIFY(cards().isEmpty());
        QCOMPARE(seriesNext(series), u"S1E1"_s);
        finish(e1);
        stopAt(e2, 600.0);
        QCOMPARE(cards(), QStringList{u"S1E2 at 600"_s});
        QCOMPARE(items().constFirst().title, u"Dizi"_s);
        QCOMPARE(seriesNext(series), u"S1E2"_s);
    }

    void nextEpisode()
    {
        const qint64 series = LibraryFixtureBuilder(*m_database).addSeries(u"Dizi"_s, 2020);
        const qint64 special = addEpisode(series, 0, 1);
        const qint64 s1e1 = addEpisode(series, 1, 1);
        addEpisode(series, 1, 2, true); // not on disk
        const qint64 s1e3 = addEpisode(series, 1, 3);
        const qint64 s2e1 = addEpisode(series, 2, 1);
        const qint64 s2e2 = addEpisode(series, 2, 2);

        finish(special); // specials have no next episode
        QVERIFY(cards().isEmpty());
        finish(s1e1);
        QCOMPARE(cards(), QStringList{u"S1E3 next"_s});
        QCOMPARE(items().constFirst().positionS, 0.0);
        finish(s1e3); // the last one of the season
        QCOMPARE(cards(), QStringList{u"S2E1 next"_s});
        QCOMPARE(seriesNext(series), u"S2E1"_s);
        // Watched out of order: the next one that is not watched yet.
        finish(s2e1);
        finish(s1e1);
        QCOMPARE(cards(), QStringList{u"S2E2 next"_s});
        finish(s2e2); // the series is over
        QVERIFY(cards().isEmpty());
        QCOMPARE(seriesNext(series), u"S1E1"_s); // "Play" starts over
        // A special left half-way is a card of its own right.
        QVERIFY(m_states->markFile(special, false));
        stopAt(special, 600.0);
        QCOMPARE(cards(), QStringList{u"S0E1 at 600"_s});
    }

    void seasonMarkedAtOnce()
    {
        const qint64 series = LibraryFixtureBuilder(*m_database).addSeries(u"Dizi"_s, 2020);
        for (int episode = 1; episode <= 3; ++episode) {
            addEpisode(series, 1, episode);
        }
        addEpisode(series, 2, 1);
        QVERIFY(m_watch->markSeason(series, 1));
        QCOMPARE(cards(), QStringList{u"S2E1 next"_s});
    }

    void nextEpisodePrefersAnOnlineFile()
    {
        LibraryFixtureBuilder builder(*m_database);
        const qint64 series = builder.addSeries(u"Dizi"_s, 2020);
        const qint64 first = addEpisode(series, 1, 1);
        const qint64 second = builder.addEpisode(series, 1, 2);
        const qint64 a = addFile(std::nullopt, second, m_folder);
        const qint64 b = addFile(std::nullopt, second, m_otherFolder);
        finish(first);
        const LibraryQueries queries(*m_database);
        QCOMPARE(queries.continueWatching(20, {m_folder})->constFirst().file.fileId, a);
        QCOMPARE(queries.continueWatching(20, {m_otherFolder})->constFirst().file.fileId, b);
    }

    void orderAndLimit()
    {
        LibraryFixtureBuilder builder(*m_database);
        QList<qint64> files;
        for (int i = 0; i < 25; ++i) {
            files.append(addFile(builder.addMovie(u"Film %1"_s.arg(i), 2000), std::nullopt));
            stopAt(files.constLast(), 100.0 + i);
        }
        QCOMPARE(items().size(), 20);
        QCOMPARE(items().constFirst().title, u"Film 24"_s);
        QCOMPARE(items().constLast().title, u"Film 5"_s);
        stopAt(files.constFirst(), 500.0);
        QCOMPARE(items().constFirst().title, u"Film 0"_s);
        const qint64 series = builder.addSeries(u"Dizi"_s, 2020);
        const qint64 episode = addEpisode(series, 1, 1);
        addEpisode(series, 1, 2);
        finish(episode);
        QCOMPARE(items().constFirst().title, u"Dizi"_s);
    }

    void removal()
    {
        LibraryFixtureBuilder builder(*m_database);
        const qint64 movie = builder.addMovie(u"Film"_s, 2020);
        const qint64 film = addFile(movie, std::nullopt);
        stopAt(film, 600.0);
        QVERIFY(m_watch->removeMovieFromContinue(movie));
        QVERIFY(cards().isEmpty());
        QCOMPARE(m_states->get(film).value()->positionS, std::nullopt);

        const qint64 series = builder.addSeries(u"Dizi"_s, 2020);
        const qint64 e1 = addEpisode(series, 1, 1);
        const qint64 e2 = addEpisode(series, 1, 2);
        addEpisode(series, 1, 3);
        finish(e1);
        stopAt(e2, 600.0);
        m_clock.advance(1);
        QVERIFY(m_watch->removeSeriesFromContinue(series));
        QVERIFY(cards().isEmpty());
        QCOMPARE(m_states->get(e2).value()->positionS, std::optional<double>(600.0)); // nothing is lost
        QCOMPARE(seriesNext(series), u"S1E2"_s);
        finish(e2);
        QCOMPARE(cards(), QStringList{u"S1E3 next"_s});
    }
};

QTEST_GUILESS_MAIN(TestContinueWatching)
#include "tst_continue_watching.moc"
