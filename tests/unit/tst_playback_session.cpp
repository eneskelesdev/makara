// SPDX-License-Identifier: GPL-3.0-or-later
// T-026 (US-010, US-013 - US-017, US-019, US-033): PlaybackSession on a FakePlayerEngine and a real database: when the
// position is stored, what is restored on open, and that it belongs to the file, not to its path.
#include "AppContext.h"
#include "Clock.h"
#include "Database.h"
#include "FakePlayerEngine.h"
#include "FakeVolumeSource.h"
#include "InMemorySecretStore.h"
#include "LibraryFixtureBuilder.h"
#include "TempDataDir.h"
#include "library/FolderService.h"
#include "player/ExternalSubtitleService.h"
#include "player/PlaybackSession.h"
#include "player/PlayerController.h"
#include "repositories/PlaybackStateRepository.h"
#include "ui/DetailsViewModel.h"
#include "ui/Router.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace Qt::StringLiterals;

namespace {

constexpr double kDuration = 6000.0;

TrackInfo track(TrackInfo::Type type, int id, bool selected = false, const QString &externalPath = {})
{
    TrackInfo info;
    info.id = id;
    info.type = type;
    info.external = !externalPath.isEmpty();
    info.externalPath = externalPath;
    info.selected = selected;
    return info;
}

const QList<TrackInfo> kTracks{track(TrackInfo::Audio, 1, true), track(TrackInfo::Audio, 2),
                               track(TrackInfo::Subtitle, 1, true), track(TrackInfo::Subtitle, 2)};

} // namespace

class TestPlaybackSession : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<TempDataDir> m_dir;
    ManualClock m_clock;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<PlaybackStateRepository> m_states;
    std::unique_ptr<ExternalSubtitleService> m_subtitles;
    std::unique_ptr<FakePlayerEngine> m_engine;
    std::unique_ptr<PlayerController> m_player;
    std::unique_ptr<PlaybackSession> m_session;
    qint64 m_film = 0;
    qint64 m_other = 0;

    void makeSession(int saveIntervalMs)
    {
        m_session.reset();
        m_session = std::make_unique<PlaybackSession>(*m_database, m_clock, *m_player, *m_subtitles,
                                                      PlaybackSession::Options{.saveIntervalMs = saveIntervalMs});
    }

    // Opens a file up to fileLoaded; the calls of the load stay recorded.
    void open(qint64 fileId, double start = 0.0, const QList<TrackInfo> &tracks = kTracks)
    {
        m_player->attachEngine(m_engine.get());
        m_engine->clearCalls();
        m_player->open(u"/x/film.mkv"_s, start, fileId);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        m_engine->emitDuration(kDuration);
        m_engine->emitFileLoaded();
        m_engine->setTracks(tracks);
    }

    // Plays up to `seconds`: a jump there and a little playback.
    void playTo(double seconds)
    {
        m_engine->emitPosition(seconds - 0.5);
        m_engine->emitPosition(seconds);
    }

    void close() { m_player->detachEngine(m_engine.get()); }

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
        LibraryFixtureBuilder builder(*m_database);
        LibraryFixtureBuilder::File file;
        file.folderId = builder.addFolder(u"/x"_s);
        file.relPath = u"film.mkv"_s;
        file.matchState = u"unmatched"_s; // US-019: progress needs no match
        m_film = builder.addFile(file);
        file.relPath = u"other.mkv"_s;
        m_other = builder.addFile(file);
        QVERIFY(m_film > 0 && m_other > 0);
        m_states = std::make_unique<PlaybackStateRepository>(*m_database, m_clock);
        m_subtitles =
            std::make_unique<ExternalSubtitleService>(*m_database, m_clock, m_dir->dataFilePath(u"subtitles"_s));
        m_engine = std::make_unique<FakePlayerEngine>();
        m_player = std::make_unique<PlayerController>(m_dir->configFilePath(u"makara.conf"_s), nullptr);
        m_player->setSubtitleService(m_subtitles.get());
        makeSession(1'000'000);
    }

    void cleanup()
    {
        m_session.reset();
        m_player.reset();
        m_engine.reset();
        m_subtitles.reset();
        m_states.reset();
        m_database.reset();
        m_dir.reset();
    }

    void defaultIntervalKeepsTheLimit() { QVERIFY(PlaybackSession::Options{}.saveIntervalMs <= 9000); }

    void savesWhilePlaying()
    {
        makeSession(20);
        open(m_film);
        playTo(100.0);
        QTRY_COMPARE(state(m_film).positionS, std::optional<double>(100.0));
        QCOMPARE(state(m_film).durationS, std::optional<double>(kDuration));
        QCOMPARE(state(m_film).lastPlayedAt, std::optional<qint64>(1'700'000'000));
        m_clock.advance(10);
        playTo(110.0);
        QTRY_COMPARE(state(m_film).positionS, std::optional<double>(110.0));
        QCOMPARE(state(m_film).lastPlayedAt, std::optional<qint64>(1'700'000'010));
    }

    void savesWhenTheFileIsLeft()
    {
        QSignalSpy changed(m_session.get(), &PlaybackSession::progressChanged);
        open(m_film);
        playTo(100.0);
        close(); // the page closes
        QCOMPARE(state(m_film).positionS, std::optional<double>(100.0));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toLongLong(), m_film);

        open(m_film, 100.0);
        playTo(200.0);
        open(m_other); // replaced by another file
        QCOMPARE(state(m_film).positionS, std::optional<double>(200.0));
        playTo(300.0);
        QMetaObject::invokeMethod(qApp, "aboutToQuit", Qt::DirectConnection);
        QCOMPARE(state(m_other).positionS, std::optional<double>(300.0));
        playTo(400.0);
        m_engine.reset(); // the engine goes away without a goodbye
        QCOMPARE(state(m_other).positionS, std::optional<double>(400.0));
    }

    void shortVisitChangesNothing()
    {
        open(m_film);
        playTo(29.9);
        close();
        QVERIFY(!m_states->get(m_film)->has_value());

        QVERIFY(m_states->savePosition(m_film, 1200.0, kDuration));
        open(m_film); // "Start over", left after 20 s
        playTo(20.0);
        m_session->save();
        close();
        QCOMPARE(state(m_film).positionS, std::optional<double>(1200.0));
    }

    void watchedAtNinetyPercent()
    {
        QVERIFY(m_states->savePosition(m_film, 1200.0, kDuration));
        QVERIFY(m_states->setHiddenFromContinue(m_film, true));
        open(m_film, 1200.0);
        playTo(5394.0);
        m_session->save();
        QVERIFY(!state(m_film).watched);
        QVERIFY(!state(m_film).hiddenFromContinue);
        playTo(5400.0);
        m_session->save();
        QVERIFY(state(m_film).watched);
        QCOMPARE(state(m_film).watchedAt, std::optional<qint64>(1'700'000'000));
        QCOMPARE(state(m_film).positionS, std::nullopt);
        m_clock.advance(100);
        playTo(5990.0);
        m_engine->emitEof();
        close();
        QCOMPARE(state(m_film).watchedAt, std::optional<qint64>(1'700'000'000)); // marked once
        QCOMPARE(state(m_film).positionS, std::nullopt);

        // Watched again: the mark stays.
        open(m_film);
        QCOMPARE(m_engine->lastCallArgs(u"load"_s).at(1).toDouble(), 0.0);
        playTo(100.0);
        close();
        QVERIFY(state(m_film).watched);
    }

    // A truncated file: the user jumps past its last picture and the engine reports a normal end.
    void jumpToTheEndIsNotWatched()
    {
        open(m_film);
        playTo(1000.0);
        m_engine->emitPosition(5700.0);
        m_engine->emitEof();
        close();
        QVERIFY(!state(m_film).watched);
        QCOMPARE(state(m_film).positionS, std::optional<double>(1000.0));
    }

    void failedPlaybackChangesNothing()
    {
        QVERIFY(m_states->savePosition(m_film, 1200.0, kDuration));
        m_clock.advance(10);
        open(m_film, 1200.0);
        playTo(1300.0);
        m_engine->emitError(u"broken"_s);
        close();
        QCOMPARE(state(m_film).positionS, std::optional<double>(1200.0));
        QCOMPARE(state(m_film).lastPlayedAt, std::optional<qint64>(1'700'000'000));
    }

    void choicesAreStoredPerFile()
    {
        open(m_film);
        QVERIFY(!m_states->get(m_film)->has_value()); // the engine's defaults are no choice
        m_player->selectAudio(2);
        QCOMPARE(state(m_film).audioTrack, u"aid:2"_s);
        QVERIFY(state(m_film).subtitleTrack.isEmpty());
        m_player->selectSubtitle(2);
        QCOMPARE(state(m_film).subtitleTrack, u"sid:2"_s);
        m_player->setSubDelay(-1.5);
        QCOMPARE(state(m_film).subDelayMs, -1500);

        open(m_other);
        QCOMPARE(m_player->subDelay(), 0.0);
        QCOMPARE(m_engine->lastCallArgs(u"setSubDelay"_s), QVariantList{0.0});
        QVERIFY(!m_engine->lastCall(u"selectAudioTrack"_s));
        QVERIFY(!m_engine->lastCall(u"selectSubtitleTrack"_s));
        QCOMPARE(state(m_film).subDelayMs, -1500);

        open(m_film);
        m_player->selectSubtitle(0);
        QCOMPARE(state(m_film).subtitleTrack, u"off"_s);
        QCOMPARE(state(m_film).audioTrack, u"aid:2"_s);
        open(m_film);
        QCOMPARE(m_engine->lastCallArgs(u"selectSubtitleTrack"_s), QVariantList{0});
    }

    void restoresOnResumeAndStartOver_data()
    {
        QTest::addColumn<double>("start");
        QTest::newRow("resume") << 1200.0;
        QTest::newRow("start over") << 0.0;
    }

    void restoresOnResumeAndStartOver()
    {
        QFETCH(double, start);
        QVERIFY(m_states->savePosition(m_film, 1200.0, kDuration));
        QVERIFY(m_states->setTracks(m_film, u"aid:2"_s, u"sid:2"_s));
        QVERIFY(m_states->setSubDelay(m_film, 300));
        open(m_film, start);
        QCOMPARE(m_engine->lastCallArgs(u"load"_s).at(1).toDouble(), start);
        QCOMPARE(m_engine->lastCallArgs(u"setSubDelay"_s), QVariantList{0.3});
        QCOMPARE(m_player->subDelay(), 0.3);
        QCOMPARE(m_engine->lastCallArgs(u"selectAudioTrack"_s), QVariantList{2});
        QCOMPARE(m_engine->lastCallArgs(u"selectSubtitleTrack"_s), QVariantList{2});
        const QStringList calls = m_engine->callNames();
        QVERIFY(calls.lastIndexOf(u"setSubDelay"_s) < calls.indexOf(u"load"_s));
        QVERIFY(calls.indexOf(u"load"_s) < calls.indexOf(u"selectAudioTrack"_s));
        // Applied once: a later list does not undo what the user chose since.
        m_player->selectAudio(1);
        m_engine->clearCalls();
        m_engine->setTracks({track(TrackInfo::Audio, 1), track(TrackInfo::Audio, 2, true)});
        QVERIFY(!m_engine->lastCall(u"selectAudioTrack"_s));
    }

    void missingTracksAreIgnored()
    {
        QVERIFY(m_states->setTracks(m_film, u"aid:7"_s, u"ext:99"_s));
        open(m_film);
        QVERIFY(!m_engine->lastCall(u"selectAudioTrack"_s));
        QVERIFY(!m_engine->lastCall(u"selectSubtitleTrack"_s));
        QVERIFY(!m_engine->lastCall(u"addExternalSubtitle"_s));
    }

    void addedSubtitle()
    {
        const QString source = m_dir->dataFilePath(u"film.tr.srt"_s);
        QFile srt(source);
        QVERIFY(srt.open(QIODevice::WriteOnly));
        srt.write("1\n00:00:01,000 --> 00:00:02,000\nMerhaba\n");
        srt.close();
        open(m_film);
        m_player->loadSubtitle(QUrl::fromLocalFile(source));
        const QString copy = m_engine->lastCallArgs(u"addExternalSubtitle"_s).at(0).toString();
        QVERIFY(state(m_film).subtitleTrack.isEmpty()); // not before the engine shows it
        m_engine->setTracks({track(TrackInfo::Subtitle, 1), track(TrackInfo::Subtitle, 3, true, copy)});
        const auto id = m_subtitles->idOf(m_film, copy);
        QVERIFY(id.has_value());
        QCOMPARE(state(m_film).subtitleTrack, u"ext:%1"_s.arg(*id));

        open(m_film);
        QCOMPARE(m_engine->lastCallArgs(u"addExternalSubtitle"_s), (QVariantList{copy, true}));
    }

    void filesOutsideTheLibrary()
    {
        open(0);
        playTo(100.0);
        m_player->selectAudio(2);
        close();
        QVERIFY(!m_states->get(m_film)->has_value());
    }

    // US-033: the disk comes back at another mount point; "Resume" uses the new path and the stored position.
    void resumesAfterARemount()
    {
        const QString first = m_dir->dataFilePath(u"mnt-a"_s);
        const QString second = m_dir->dataFilePath(u"mnt-b"_s);
        for (const QString &mount : {first, second}) {
            QVERIFY(QDir().mkpath(mount + u"/Filmler"_s));
            QFile video(mount + u"/Filmler/Film.mkv"_s);
            QVERIFY(video.open(QIODevice::WriteOnly));
        }
        auto database = Database::open(m_dir->dataFilePath(u"app.sqlite"_s));
        QVERIFY(database.has_value());
        auto volumeSource = std::make_unique<FakeVolumeSource>();
        FakeVolumeSource &volumes = *volumeSource;
        volumes.mount(FakeVolumeSource::volume(u"1111-AAAA"_s, first));
        AppContext::Parts parts;
        parts.database = std::move(*database);
        parts.volumes = std::move(volumeSource);
        parts.clock = &m_clock;
        parts.settingsFile = m_dir->configFilePath(u"app.conf"_s);
        parts.subtitlesDir = m_dir->dataFilePath(u"app-subtitles"_s);
        parts.imagesDir = m_dir->dataFilePath(u"images"_s);
        parts.scanAddedFolders = false;
        parts.secrets = std::make_unique<InMemorySecretStore>();
        parts.tmdbEnvironmentKey = QString();
        parts.autoMatch = false;
        AppContext context(std::move(parts));
        const auto folder = context.folders().addFolder(first + u"/Filmler"_s);
        QVERIFY(folder.has_value());
        LibraryFixtureBuilder builder(context.database());
        const qint64 movie = builder.addMovie(u"Film"_s, 2020);
        LibraryFixtureBuilder::File file;
        file.folderId = folder->id;
        file.relPath = u"Film.mkv"_s;
        file.matchState = u"matched"_s;
        file.movieId = movie;
        const qint64 fileId = builder.addFile(file);

        const auto playRequested = [&] {
            const QVariantMap page = context.router().currentProperties();
            m_engine->clearCalls();
            context.player().attachEngine(m_engine.get());
            context.player().open(page.value(u"filePath"_s).toString(), page.value(u"startPosition"_s).toDouble(),
                                  page.value(u"fileId"_s).toLongLong());
            QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
            m_engine->emitDuration(kDuration);
            m_engine->emitFileLoaded();
            m_engine->setTracks(kTracks);
        };
        context.router().start();
        context.details().movie()->load(movie);
        QVERIFY(context.details().playMovie(false));
        playRequested();
        playTo(1234.0);
        context.player().selectAudio(2);
        context.player().detachEngine(m_engine.get());
        context.router().back();
        // The detail page below knows the new position at once.
        QCOMPARE(context.details().movie()->detail()->positionS, std::optional<double>(1234.0));

        QVERIFY(volumes.unmount(first));
        volumes.mount(FakeVolumeSource::volume(u"1111-AAAA"_s, second));
        context.details().refresh();
        QVERIFY(context.details().playMovie(true));
        playRequested();
        QCOMPARE(context.player().fileId(), fileId);
        QCOMPARE(m_engine->lastCallArgs(u"load"_s), (QVariantList{second + u"/Filmler/Film.mkv"_s, 1234.0}));
        QCOMPARE(m_engine->lastCallArgs(u"selectAudioTrack"_s), QVariantList{2});
        context.player().detachEngine(m_engine.get());
    }
};

QTEST_GUILESS_MAIN(TestPlaybackSession)
#include "tst_playback_session.moc"
