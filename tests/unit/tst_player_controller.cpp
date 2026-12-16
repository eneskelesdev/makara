// SPDX-License-Identifier: GPL-3.0-or-later
// T-022: the player's rules on a FakePlayerEngine (US-009, US-011 - US-014), with the on-screen messages in both
// languages. The load / error / stale-signal part replaces T-005's PlayerPageModel tests.
#include "FakePlayerEngine.h"
#include "FakeSleepInhibitor.h"
#include "TempDataDir.h"
#include "platform/LanguageManager.h"
#include "player/PlayerController.h"
#include "player/SubtitleLanguages.h"
#include "player/TrackNames.h"

#include <QSignalSpy>
#include <QtTest>

#include <limits>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

TrackInfo audio(int id, const QString &lang, const QString &codec, int channels, const QString &title = {})
{
    TrackInfo track;
    track.id = id;
    track.type = TrackInfo::Audio;
    track.lang = lang;
    track.codec = codec;
    track.channels = channels;
    track.title = title;
    return track;
}

TrackInfo subtitle(int id, const QString &lang, const QString &title = {})
{
    TrackInfo track;
    track.id = id;
    track.type = TrackInfo::Subtitle;
    track.lang = lang;
    track.codec = u"subrip"_s;
    track.title = title;
    return track;
}

TrackInfo selected(TrackInfo track)
{
    track.selected = true;
    return track;
}

} // namespace

class TestPlayerController : public QObject
{
    Q_OBJECT

private:
    void makeController()
    {
        m_player = std::make_unique<PlayerController>(m_dir->configFilePath(u"makara.conf"_s), m_languages.get());
        connect(m_player.get(), &PlayerController::osdRequested, this,
                [this](const QString &text, const QString &kind) {
                    m_osd = text;
                    m_osdKind = kind;
                });
    }

    // Opens a file on the fake engine up to fileLoaded, then forgets the calls so far.
    void play(double duration = 600.0)
    {
        m_player->attachEngine(m_engine.get());
        m_player->open(u"/x/film.mkv"_s);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        m_engine->emitDuration(duration);
        m_engine->emitFileLoaded();
        m_engine->emitPaused(false);
        m_engine->clearCalls();
        m_osd.clear();
        m_osdKind.clear();
    }

    [[nodiscard]] QVariantList args(const QString &method) const { return m_engine->lastCallArgs(method); }

    // Expected message in the test's language.
    [[nodiscard]] QString text(const QString &tr, const QString &en) const
    {
        return m_languages->effectiveLanguage() == u"tr" ? tr : en;
    }

    std::unique_ptr<TempDataDir> m_dir;
    std::unique_ptr<LanguageManager> m_languages;
    std::unique_ptr<FakePlayerEngine> m_engine;
    std::unique_ptr<PlayerController> m_player;
    QString m_osd;
    QString m_osdKind;

private slots:
    void init()
    {
        m_dir = std::make_unique<TempDataDir>();
        m_languages = std::make_unique<LanguageManager>(
            LanguageManager::Options{.settingsFile = m_dir->configFilePath(u"makara.conf"_s)});
        m_languages->setLanguage(u"tr"_s);
        m_engine = std::make_unique<FakePlayerEngine>();
        makeController();
    }

    void cleanup()
    {
        m_player.reset();
        m_engine.reset();
        m_languages.reset();
        m_dir.reset();
    }

    // ---------------------------------------------------------------- file
    void loadsOnceBothEngineAndFileAreThere()
    {
        m_player->open(u"/x/film.mkv"_s, 42.0);
        QCoreApplication::processEvents();
        m_player->attachEngine(m_engine.get());
        QVERIFY2(!m_engine->lastCall(u"load"_s), "queued: observers connect first");
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        QCOMPARE(args(u"load"_s), (QVariantList{u"/x/film.mkv"_s, 42.0}));
        QVERIFY(!m_player->loaded());
        m_engine->emitPosition(99.0); // late signal of an earlier file
        QCOMPARE(m_player->position(), 0.0);
        m_engine->emitDuration(600.0);
        m_engine->emitStopped(); // ditto
        m_engine->emitFileLoaded();
        QVERIFY(m_player->loaded() && !m_player->failed());
        QCOMPARE(m_player->duration(), 600.0);
        m_engine->emitPosition(43.0);
        QCOMPARE(m_player->position(), 43.0);
    }

    void errorAndEndOfFile()
    {
        play();
        QSignalSpy finished(m_player.get(), &PlayerController::finished);
        m_engine->emitStopped();
        QCOMPARE(finished.count(), 0);
        m_engine->emitEof();
        QCOMPARE(finished.count(), 1);
        m_engine->emitError(u"no"_s);
        QVERIFY(m_player->failed() && !m_player->loaded());
        QCOMPARE(m_player->errorText(), u"no"_s);
        m_engine->clearCalls();
        m_player->togglePause();
        m_player->seekBy(5);
        m_player->abPress();
        QVERIFY(m_engine->calls().isEmpty());
        m_player->open(u"/x/other.mkv"_s);
        QVERIFY(!m_player->failed());
    }

    void detachStopsOnlyTheCurrentEngine()
    {
        play();
        FakePlayerEngine next;
        m_player->attachEngine(&next);
        m_player->detachEngine(m_engine.get()); // the old page goes away after the new one came
        QCOMPARE(m_player->engine(), &next);
        m_player->detachEngine(&next);
        QVERIFY(next.lastCall(u"stop"_s).has_value());
        QCOMPARE(m_player->engine(), nullptr);
        QVERIFY(m_player->filePath().isEmpty());
        m_player->attachEngine(m_engine.get());
        m_engine.reset(); // destroyed without detach
        QCOMPARE(m_player->engine(), nullptr);
        m_player->togglePause();
        m_player->setSpeed(2.0);
    }

    void pauseAndSeek()
    {
        play(100.0);
        m_player->togglePause();
        QCOMPARE(args(u"setPaused"_s), QVariantList{true});
        QCOMPARE(m_osd, u"Duraklatıldı"_s);
        m_engine->emitPaused(true);
        m_player->togglePause();
        QCOMPARE(args(u"setPaused"_s), QVariantList{false});
        QCOMPARE(m_osd, u"Oynatılıyor"_s);
        m_player->seekToFraction(0.25);
        QCOMPARE(args(u"seek"_s).constFirst().toDouble(), 25.0);
        m_player->seekToFraction(7);
        QCOMPARE(args(u"seek"_s).constFirst().toDouble(), 100.0);
        m_player->seekBy(-30);
        QCOMPARE(args(u"seek"_s), (QVariantList{-30.0, QVariant::fromValue(PlayerEngine::SeekMode::Relative)}));
        QCOMPARE(m_osd, u"−30 sn"_s);
        m_player->seekBy(5);
        QCOMPARE(m_osd, u"+5 sn"_s);
    }

    // T-023: the system stays awake only while a file is really playing.
    void sleepIsInhibitedWhilePlaying()
    {
        FakeSleepInhibitor inhibitor;
        m_player->setSleepInhibitor(&inhibitor);
        m_player->attachEngine(m_engine.get());
        m_player->open(u"/x/film.mkv"_s);
        QVERIFY(!inhibitor.active);
        m_engine->emitFileLoaded();
        QVERIFY(inhibitor.active);
        m_engine->emitPaused(true);
        QVERIFY(!inhibitor.active);
        m_engine->emitPaused(false);
        QVERIFY(inhibitor.active);
        m_engine->emitError(u"no"_s);
        QVERIFY(!inhibitor.active);
        play();
        QVERIFY(inhibitor.active);
        m_player->detachEngine(m_engine.get());
        QVERIFY(!inhibitor.active);
        play();
        m_player.reset();
        QVERIFY(!inhibitor.active);
    }

    // ---------------------------------------------------------------- speed (US-011)
    void speedPresetsStepsAndLimits()
    {
        play();
        for (const double preset : {0.5, 0.75, 1.0, 1.25, 1.5, 2.0}) {
            m_player->setSpeed(preset);
            QCOMPARE(args(u"setSpeed"_s), QVariantList{preset});
            QCOMPARE(m_player->speedChipVisible(), preset != 1.0);
        }
        m_player->resetSpeed();
        for (int i = 0; i < 3; ++i) {
            m_player->speedStep(1);
        }
        QVERIFY(m_player->speed() == 1.3); // exact: no accumulated rounding error
        QCOMPARE(m_osd, u"Hız: 1,3x"_s);
        QCOMPARE(m_osdKind, u"info"_s);
        for (int i = 0; i < 40; ++i) {
            m_player->speedStep(1);
        }
        QVERIFY(m_player->speed() == 4.0);
        QCOMPARE(m_osd, u"Hız: 4,0x"_s);
        for (int i = 0; i < 50; ++i) {
            m_player->speedStep(-1);
        }
        QVERIFY(m_player->speed() == 0.25);
        QCOMPARE(m_osd, u"Hız: 0,25x"_s);
        m_player->speedStep(1);
        QVERIFY(m_player->speed() == 0.3);
        m_player->setSpeed(1.25);
        m_player->speedStep(-1);
        QVERIFY(m_player->speed() == 1.2);

        m_player->open(u"/x/next.mkv"_s);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        QCOMPARE(m_player->speed(), 1.0);
        QCOMPARE(args(u"setSpeed"_s), QVariantList{1.0});
    }

    // ---------------------------------------------------------------- A-B (US-012)
    void abLoop()
    {
        play();
        m_engine->emitPosition(1675.2);
        m_player->abPress();
        QCOMPARE(m_osd, u"A: 00:27:55"_s);
        QCOMPARE(m_player->abChipText(), u"A"_s);
        QCOMPARE(m_player->abA(), 1675.2);
        QCOMPARE(m_player->abB(), -1.0);

        m_engine->clearCalls();
        m_engine->emitPosition(1675.6);
        m_player->abPress();
        QCOMPARE(m_osd, u"B, A’dan sonra olmalı"_s);
        QCOMPARE(m_osdKind, u"warning"_s);
        QVERIFY(m_engine->calls().isEmpty());

        m_engine->emitPosition(1732.0);
        m_player->abPress();
        QCOMPARE(args(u"setAbLoop"_s), (QVariantList{1675.2, 1732.0}));
        QCOMPARE(m_player->abChipText(), u"A–B"_s);
        QCOMPARE(m_osdKind, u"info"_s);

        m_engine->clearCalls();
        m_player->speedStep(1); // the loop goes on at the new speed
        m_player->seekBy(-100); // before A: stays
        QVERIFY(!m_engine->lastCall(u"setAbLoop"_s));
        QCOMPARE(m_player->abChipText(), u"A–B"_s);
        m_player->seekBy(5); // past B (from 1732)
        QCOMPARE(m_osd, u"Döngü kapandı"_s);
        QVERIFY(m_player->abChipText().isEmpty());
        QCOMPARE(args(u"setAbLoop"_s), (QVariantList{QVariant(), QVariant()}));

        m_player->abPress();
        m_engine->emitPosition(1800.0);
        m_player->abPress();
        m_player->abPress();
        QCOMPARE(m_osd, u"A-B döngüsü temizlendi"_s);
        m_player->abPress();
        QCOMPARE(m_player->abChipText(), u"A"_s);
        m_player->open(u"/x/next.mkv"_s);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        QVERIFY(m_player->abChipText().isEmpty());
    }

    // ---------------------------------------------------------------- tracks (US-013)
    void cyclesTracks_data()
    {
        QTest::addColumn<QString>("language");
        QTest::newRow("tr") << u"tr"_s;
        QTest::newRow("en") << u"en"_s;
    }

    void cyclesTracks()
    {
        QFETCH(QString, language);
        m_languages->setLanguage(language);
        play();
        m_player->cycleSubtitle();
        QCOMPARE(m_osd, text(u"Altyazı yok"_s, u"No subtitles"_s));
        QCOMPARE(m_osdKind, u"warning"_s);
        m_engine->setTracks({selected(audio(1, u"tur"_s, u"ac3"_s, 6)),
                             audio(2, u"eng"_s, u"aac"_s, 2, u"Commentary"_s), subtitle(1, u"tr"_s),
                             subtitle(2, u"eng"_s, u"SDH"_s)});
        QCOMPARE(m_player->audioTrack(), 1);
        QCOMPARE(m_player->subtitleTrack(), 0);
        QCOMPARE(m_player->subtitleTracks().size(), 2);

        m_player->cycleAudio();
        QCOMPARE(args(u"selectAudioTrack"_s), QVariantList{2});
        QCOMPARE(m_osd, text(u"Ses: İngilizce – AAC 2.0 · Commentary"_s, u"Audio: English – AAC 2.0 · Commentary"_s));
        m_player->cycleAudio(); // wraps around
        QCOMPARE(args(u"selectAudioTrack"_s), QVariantList{1});
        QCOMPARE(m_osd, text(u"Ses: Türkçe – AC3 5.1"_s, u"Audio: Turkish – AC3 5.1"_s));

        m_player->cycleSubtitle();
        QCOMPARE(args(u"selectSubtitleTrack"_s), QVariantList{1});
        QCOMPARE(m_osd, text(u"Altyazı: Türkçe – SRT"_s, u"Subtitles: Turkish – SRT"_s));
        m_player->cycleSubtitle();
        QCOMPARE(m_player->subtitleTrack(), 2);
        m_player->cycleSubtitle();
        QCOMPARE(args(u"selectSubtitleTrack"_s), QVariantList{0});
        QCOMPARE(m_osd, text(u"Altyazı: Kapalı"_s, u"Subtitles: Off"_s));

        // The other messages with a number or a name in them.
        m_player->setSpeed(1.3);
        QCOMPARE(m_osd, text(u"Hız: 1,3x"_s, u"Speed: 1.3x"_s));
        m_player->selectSubtitle(1);
        m_player->setSubDelay(0.3);
        QCOMPARE(m_osd, text(u"Altyazı gecikmesi: +0,3 sn"_s, u"Subtitle delay: +0.3 s"_s));
        m_player->volumeStep(-5);
        QCOMPARE(m_osd, text(u"Ses: %95"_s, u"Volume: 95%"_s));
    }

    // US-013, US-026: the order edited in Settings > Subtitles reaches mpv with the next file.
    void subtitleLanguageOrder()
    {
        const auto languagesOfNextFile = [this] {
            m_engine->clearCalls();
            m_player->open(u"/x/next.mkv"_s);
            return QTest::qWaitFor([this] { return m_engine->lastCall(u"load"_s).has_value(); })
                       ? args(u"setSubtitleLanguages"_s).value(0).toStringList()
                       : QStringList();
        };
        play();
        QCOMPARE(languagesOfNextFile(), (QStringList{u"tr"_s, u"en"_s}));

        // Another QSettings object on the same file, like the view-model's.
        QSettings settings(m_dir->configFilePath(u"makara.conf"_s), QSettings::IniFormat);
        SubtitleLanguages::save(settings, {u"en"_s, u"de"_s, u"tr"_s});
        QCOMPARE(languagesOfNextFile(), (QStringList{u"en"_s, u"de"_s, u"tr"_s}));
        m_languages->setLanguage(u"en"_s);
        QCOMPARE(languagesOfNextFile(), (QStringList{u"en"_s, u"de"_s, u"tr"_s}));

        // ISO 639-2 codes and regions are understood; what is no language is left out.
        SubtitleLanguages::save(settings, {u"tur"_s, u"tr"_s, u"qqz"_s, u"pt-BR"_s});
        QCOMPARE(languagesOfNextFile(), (QStringList{u"tr"_s, u"pt"_s}));
        SubtitleLanguages::save(settings, {});
        QCOMPARE(languagesOfNextFile(), SubtitleLanguages::defaults());
    }

    void trackNames()
    {
        QCOMPARE(TrackNames::language(u"ger"_s), u"Almanca"_s);
        QCOMPARE(TrackNames::language(u"pt-BR"_s), u"Portekizce"_s);
        QCOMPARE(TrackNames::language(u"nob"_s), u"Norveççe"_s);
        QCOMPARE(TrackNames::language(u"und"_s), QString());
        QCOMPARE(TrackNames::languageCode(u"ger"_s), u"de"_s);
        QCOMPARE(TrackNames::languageCode(u"nob"_s), u"no"_s);
        QCOMPARE(TrackNames::languageCode(u"qqz"_s), QString());
        for (const QString &code : TrackNames::knownLanguages()) {
            QCOMPARE(TrackNames::languageCode(code), code);
        }
        QCOMPARE(TrackNames::language(u"qqz"_s), u"qqz"_s);
        QCOMPARE(TrackNames::name(audio(3, {}, u"dts"_s, 8)), u"İz 3 – DTS 7.1"_s);
        QCOMPARE(TrackNames::name(audio(3, {}, u"dts"_s, 8, u"Director"_s)), u"Director – DTS 7.1"_s);
        QCOMPARE(TrackNames::fullName(audio(1, u"tur"_s, u"aac"_s, 1, u"Türkçe"_s)), u"Türkçe – AAC 1.0"_s);
    }

    // ---------------------------------------------------------------- subtitle delay (US-014)
    void subtitleDelay()
    {
        play();
        m_player->subDelayStep(1);
        QCOMPARE(m_osd, u"Altyazı yok"_s);
        QCOMPARE(m_osdKind, u"warning"_s);
        QVERIFY(m_engine->calls().isEmpty());
        QCOMPARE(m_player->subDelay(), 0.0);

        m_engine->setTracks({selected(subtitle(1, u"tr"_s))});
        for (int i = 0; i < 3; ++i) {
            m_player->subDelayStep(1);
        }
        QVERIFY(m_player->subDelay() == 0.3);
        QCOMPARE(args(u"setSubDelay"_s), QVariantList{0.3});
        QCOMPARE(m_osd, u"Altyazı gecikmesi: +0,3 sn"_s);
        m_player->subDelayStep(-1);
        QVERIFY(m_player->subDelay() == 0.2);
        m_player->setSubDelay(1.26);
        QVERIFY(m_player->subDelay() == 1.3);
        QVERIFY(m_player->setSubDelayText(u" -1,5 "_s));
        QCOMPARE(m_player->subDelay(), -1.5);
        QVERIFY(m_player->setSubDelayText(u"+0.4"_s));
        QCOMPARE(m_player->subDelay(), 0.4);
        QVERIFY(!m_player->setSubDelayText(u"abc"_s));
        QVERIFY(!m_player->setSubDelayText(u"inf"_s));
        QCOMPARE(m_player->subDelay(), 0.4);
        m_player->setSubDelay(500);
        QCOMPARE(m_player->subDelay(), 60.0);
        m_player->subDelayStep(1);
        QCOMPARE(m_player->subDelay(), 60.0);
        m_player->setSubDelay(-500);
        QCOMPARE(m_player->subDelay(), -60.0);
        m_player->resetSubDelay();
        QCOMPARE(m_player->subDelay(), 0.0);
        QCOMPARE(m_osd, u"Altyazı gecikmesi: 0,0 sn"_s);
    }

    // ---------------------------------------------------------------- volume (US-009)
    void volumeIsKeptForTheNextPlayback()
    {
        play();
        m_player->volumeStep(5);
        QCOMPARE(m_player->volume(), 100);
        m_player->volumeStep(-5);
        QCOMPARE(args(u"setVolume"_s), QVariantList{95});
        m_player->setVolume(35);
        m_player->toggleMute();
        QCOMPARE(args(u"setMuted"_s), QVariantList{true});
        QCOMPARE(m_osd, u"Ses kapalı"_s);
        m_player->volumeStep(-5); // changing the volume turns the sound on again
        QVERIFY(!m_player->muted());
        QCOMPARE(m_osd, u"Ses: %30"_s);

        m_player.reset();
        makeController();
        QCOMPARE(m_player->volume(), 30);
        m_engine->clearCalls();
        m_player->attachEngine(m_engine.get());
        m_player->open(u"/x/next.mkv"_s);
        QTRY_VERIFY(m_engine->lastCall(u"load"_s).has_value());
        QCOMPARE(args(u"setVolume"_s), QVariantList{30});
        for (int i = 0; i < 10; ++i) {
            m_player->volumeStep(-5);
        }
        QCOMPARE(m_player->volume(), 0);
    }
};

QTEST_MAIN(TestPlayerController)
#include "tst_player_controller.moc"
