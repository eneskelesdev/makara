// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "AbLoopState.h"
#include "PlayerEngine.h"
#include "platform/Fmt.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QString>
#include <QUrl>

#include <optional>

class ExternalSubtitleService;
class LanguageManager;
class SleepInhibitor;

// The player's rules (US-009, US-011 - US-014; QML singleton `Player`): what the keys and buttons do to the engine,
// and the on-screen messages they cause. It knows neither the window nor the database, and needs no AppContext (T-052):
// only the settings file (volume) and the LanguageManager (texts).
//
// The page owns the engine (VideoSurface) and hands it over with attachEngine(); open() asks for a file. Once both are
// there the file is loaded from the event loop, so other observers of the engine (Launch.attachPlayer -> --diag-run)
// are connected before its first signal. Late signals of a replaced file (see PlayerEngine::load) are ignored.
//
// Per file: speed 1.0 and no A-B points on every open(); tracks and subtitle delay as given by setFilePreferences()
// (PlaybackSession), otherwise the file's defaults and 0. Application-wide: volume (stored) and mute (this run).
class PlayerController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PlayerEngine *engine READ engine NOTIFY engineChanged FINAL)
    Q_PROPERTY(QString filePath READ filePath NOTIFY fileChanged FINAL)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged FINAL)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged FINAL)
    Q_PROPERTY(double position READ position NOTIFY positionChanged FINAL)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged FINAL)
    Q_PROPERTY(bool failed READ failed NOTIFY failedChanged FINAL)
    Q_PROPERTY(QString errorText READ errorText NOTIFY failedChanged FINAL)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged FINAL)
    Q_PROPERTY(bool speedChipVisible READ speedChipVisible NOTIFY speedChanged FINAL)
    Q_PROPERTY(int volume READ volume NOTIFY volumeChanged FINAL)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged FINAL)
    // A-B points in seconds, -1 = not set; abChipText is "", "A" or "A–B".
    Q_PROPERTY(double abA READ abA NOTIFY abLoopChanged FINAL)
    Q_PROPERTY(double abB READ abB NOTIFY abLoopChanged FINAL)
    Q_PROPERTY(QString abChipText READ abChipText NOTIFY abLoopChanged FINAL)
    Q_PROPERTY(double subDelay READ subDelay NOTIFY subDelayChanged FINAL)
    Q_PROPERTY(QList<TrackInfo> audioTracks READ audioTracks NOTIFY tracksChanged FINAL)
    Q_PROPERTY(QList<TrackInfo> subtitleTracks READ subtitleTracks NOTIFY tracksChanged FINAL)
    // Selected tracks (0 = none / subtitles off).
    Q_PROPERTY(int audioTrack READ audioTrack NOTIFY tracksChanged FINAL)
    Q_PROPERTY(int subtitleTrack READ subtitleTrack NOTIFY tracksChanged FINAL)
    Q_PROPERTY(PlaybackDiagnostics diagnostics READ diagnostics NOTIFY diagnosticsChanged FINAL)
    // QPA platform of this process ("wayland", "xcb", "offscreen").
    Q_PROPERTY(QString platform READ platform CONSTANT FINAL)
    // false: there is no profile (T-052), so nothing about a file is stored. Features that need the database check
    // this.
    Q_PROPERTY(bool persistent READ persistent CONSTANT FINAL)

public:
    // What the user chose for a file earlier. Tracks the file no longer has are ignored.
    struct FilePreferences
    {
        int audioTrack = 0;                 // 0 = none stored
        std::optional<int> subtitleTrack{}; // 0 = off; never one of the added subtitles, whose numbers change
        QString subtitlePath{};             // an added subtitle (ExternalSubtitleService) instead of a track
        double subDelay = 0.0;              // seconds
    };

    static constexpr double kMinSpeed = 0.25;
    static constexpr double kMaxSpeed = 4.0;
    static constexpr double kMaxSubDelay = 60.0;

    // `settingsFile`: INI file of the stored volume. `languages` may be nullptr (English texts and numbers).
    PlayerController(const QString &settingsFile, LanguageManager *languages, QObject *parent = nullptr);
    ~PlayerController() override;

    PlayerController(const PlayerController &) = delete;
    PlayerController &operator=(const PlayerController &) = delete;

    // The instance the QML singleton `Player` returns when there is no AppContext (T-052); nullptr until one is set.
    [[nodiscard]] static PlayerController *current();
    static void setCurrent(PlayerController *player);

    // Keeps the system awake while a file is playing (not paused); nullptr: nothing does. Must outlive the controller.
    void setSleepInhibitor(SleepInhibitor *inhibitor);

    // Copies of the subtitles added to files; nullptr (no profile): added files are used where they are, for
    // this playback only. Set once, before the first file. Must outlive the controller.
    void setSubtitleService(ExternalSubtitleService *subtitles);

    Q_INVOKABLE void attachEngine(PlayerEngine *engine);
    // The page of `engine` goes away: stops it. Ignored if another page's engine is attached by now.
    Q_INVOKABLE void detachEngine(PlayerEngine *engine);
    // `fileId`: the library file (media_files), negative: another file that is remembered (ExternalPlaybackRepository),
    // 0: nothing is.
    Q_INVOKABLE void open(const QString &filePath, double startSeconds = 0.0, qint64 fileId = 0);

    // For the file of the last open(), given before it is loaded (on fileChanged).
    void setFilePreferences(const FilePreferences &preferences);

    Q_INVOKABLE void togglePause();
    // Jumps to `fraction` (clamped to 0..1) of the duration; ignored until the duration is known.
    Q_INVOKABLE void seekToFraction(double fraction);
    Q_INVOKABLE void seekBy(double seconds); // with a "+5 s" message

    Q_INVOKABLE void setSpeed(double factor);
    Q_INVOKABLE void speedStep(int direction); // to the next / previous 0.1
    Q_INVOKABLE void resetSpeed();

    Q_INVOKABLE void abPress();

    Q_INVOKABLE void cycleAudio();
    Q_INVOKABLE void cycleSubtitle(); // "Off" is one of the choices
    Q_INVOKABLE void selectAudio(int id);
    Q_INVOKABLE void selectSubtitle(int id); // 0 = off

    // Adds a subtitle file to the playing video and shows it (US-015); subtitleLoadFailed() if that is not possible.
    Q_INVOKABLE void loadSubtitle(const QUrl &file);
    [[nodiscard]] Q_INVOKABLE static bool isSubtitleFile(const QUrl &file);
    // Shows a copy ExternalSubtitleService has made for the open file (US-027), with `message` on the screen once it is
    // there; one that is in the list already is selected.
    void showSubtitleCopy(const QString &path, const QString &message);
    // Whether the added subtitle at this path came from OpenSubtitles.
    [[nodiscard]] bool isDownloadedSubtitle(const QString &path) const;

    Q_INVOKABLE void setSubDelay(double seconds);
    // A typed value in seconds, with either decimal separator ("-1,5", "+0.3"); false if it is not a number.
    Q_INVOKABLE bool setSubDelayText(const QString &text);
    Q_INVOKABLE void subDelayStep(int direction); // 100 ms
    Q_INVOKABLE void resetSubDelay();

    // Layout of the page: see PlayerEngine::setSubtitleInsets.
    Q_INVOKABLE void setSubtitleInsets(double bottom, double side);

    Q_INVOKABLE void setVolume(int percent); // no message (slider)
    Q_INVOKABLE void volumeStep(int delta);
    Q_INVOKABLE void toggleMute();

    [[nodiscard]] PlayerEngine *engine() const;
    [[nodiscard]] QString filePath() const;
    [[nodiscard]] qint64 fileId() const; // see open()
    [[nodiscard]] bool loaded() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] double position() const;
    [[nodiscard]] double duration() const;
    [[nodiscard]] bool failed() const;
    [[nodiscard]] QString errorText() const;
    [[nodiscard]] double speed() const;
    [[nodiscard]] bool speedChipVisible() const;
    [[nodiscard]] int volume() const;
    [[nodiscard]] bool muted() const;
    [[nodiscard]] double abA() const;
    [[nodiscard]] double abB() const;
    [[nodiscard]] QString abChipText() const;
    [[nodiscard]] double subDelay() const;
    [[nodiscard]] QList<TrackInfo> audioTracks() const;
    [[nodiscard]] QList<TrackInfo> subtitleTracks() const;
    [[nodiscard]] int audioTrack() const;
    [[nodiscard]] int subtitleTrack() const;
    [[nodiscard]] PlaybackDiagnostics diagnostics() const;
    [[nodiscard]] static QString platform();
    [[nodiscard]] bool persistent() const;

signals:
    // A short message in the middle of the picture; kind: "info" | "warning".
    void osdRequested(const QString &text, const QString &kind);
    // The file played to its end.
    void finished();
    // The loaded file is about to be left (page closed, another file); position() and duration() are still its own.
    void fileClosing();
    // Choices of the user, unlike the engine's defaults and restored preferences. `externalPath`: see TrackInfo.
    void audioChosen(int id);
    void subtitleChosen(int id, const QString &externalPath);
    void subDelayChosen(double seconds);
    // A file given to loadSubtitle() is no readable subtitle; playback goes on.
    void subtitleLoadFailed(const QString &fileName);

    void engineChanged();
    void fileChanged();
    void loadedChanged();
    void pausedChanged();
    void positionChanged();
    void durationChanged();
    void failedChanged();
    void speedChanged();
    void volumeChanged();
    void mutedChanged();
    void abLoopChanged();
    void subDelayChanged();
    void tracksChanged();
    void diagnosticsChanged();

private:
    [[nodiscard]] bool ready() const; // an engine with a loaded file
    void scheduleLoad();
    void loadNow();
    void resetPlaybackState();
    void resetFileSettings();
    void onFileLoaded();
    void onEndOfFile(PlayerEngine::EndReason reason, const QString &error);
    void restoreTracks();
    void checkDefaultSubtitle();
    void addSubtitle(const QString &path, const QString &message);
    void onSubtitleFailed(const QString &path);
    void onTracks(const QList<TrackInfo> &tracks);
    void onDiagnostics(const PlaybackDiagnostics &diagnostics);
    void noteSeek(double target, const QString &message);
    void applyAbLoop();
    void updateInhibition();
    void changeSpeed(double factor);
    void changeSubDelay(double seconds);
    void changeVolume(int percent);
    void changeMuted(bool muted);
    void info(const QString &text);
    void warn(const QString &text);

    QSettings m_settings; // written from the event loop, so dragging the volume does not write on every step
    Fmt m_fmt;
    QPointer<PlayerEngine> m_engine;
    QString m_filePath;
    double m_startSeconds = 0.0;
    qint64 m_fileId = 0;
    bool m_loadPending = false;
    bool m_loaded = false;
    bool m_paused = false;
    double m_position = 0.0;
    double m_duration = 0.0;
    bool m_failed = false;
    QString m_errorText;
    double m_speed = 1.0;
    int m_volume = 100;
    bool m_muted = false;
    AbLoopState m_ab;
    double m_subDelay = 0.0;
    QList<TrackInfo> m_audio;
    QList<TrackInfo> m_subtitles;
    int m_audioTrack = 0;
    int m_subtitleTrack = 0;
    PlaybackDiagnostics m_diagnostics;
    SleepInhibitor *m_inhibitor = nullptr;
    ExternalSubtitleService *m_subtitleFiles = nullptr;
    QStringList m_subtitleLanguages; // order of preference, read when a file is loaded
    FilePreferences m_preferences;   // tracks are cleared once they are applied or the user chose another one
    QStringList m_storedSubtitles;   // copies added to the engine when the file was loaded
    bool m_defaultSubtitle = false;  // the shown subtitle is the engine's choice, not yet checked or changed
    QString m_addedSubtitle;         // path the engine got last from addSubtitle()
    QString m_addedMessage;          // shown when it is there
};
