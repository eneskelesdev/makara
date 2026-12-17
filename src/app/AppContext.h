// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Error.h"
#include "net/TmdbClient.h"
#include "platform/SleepInhibitor.h"

#include <QString>
#include <QUrl>

#include <functional>

#include <expected>
#include <memory>
#include <optional>

class BrowseViewModel;
class Clock;
class Database;
class ExternalSubtitleService;
class DetailsViewModel;
class FileSystemProbe;
class FileOpener;
class FolderService;
class HomeViewModel;
class DiskLossWatch;
class PlayGate;
class HttpClient;
class ImageCache;
class MatchService;
class NextEpisodeController;
class OnlineSubtitleService;
class OpenSubtitlesAccountService;
class OpenSubtitlesClient;
class PlaybackSession;
class PlayerController;
class QNetworkAccessManager;
class Router;
class ScanService;
class SecretStore;
class SubtitleSearchModel;
class SubtitleSettingsViewModel;
class TmdbKeyProvider;
class TmdbSettingsViewModel;
class FixMatchViewModel;
class UnmatchedModel;
class VolumeSource;
class WatchStateService;
class WindowGeometry;

// Composition root (ADR-010, architecture "Başlangıç sırası"): owns the database connection, the volume source and the
// services built on them, and is what the QML singletons' create() functions return objects from
// (qml/registration/*Registration.h -> AppContext::current()). main.cpp builds the real graph with createDefault();
// tests build one from fakes (TestAppContext: temporary database, FakeVolumeSource).
//
// Must outlive every QML engine that uses it (the singletons are C++-owned).
// Added folders are scanned on FolderService::scanRequested (ScanService); the start-up scan of every online folder
// is main.cpp's call (scans().rescanAll()), so a graph built for a test does not scan on its own.
class AppContext
{
public:
    struct Parts
    {
        std::unique_ptr<Database> database; // open and migrated
        std::unique_ptr<VolumeSource> volumes;
        const Clock *clock = nullptr;           // nullptr: SystemClock
        const FileSystemProbe *probe = nullptr; // nullptr: RealFileSystemProbe
        QString settingsFile;                   // QSettings INI file (WindowGeometry)
        QString subtitlesDir;                   // subtitle copies; empty: AppPaths::subtitlesDir()
        int scanBatchSize = 200;                // ScanService::Options::batchSize
        bool scanAddedFolders = true;           // ScanService::Options::followScanRequests (QML tests: false)
        // TMDB base URLs; nullopt: TmdbClient::Endpoints::fromEnvironment() (MAKARA_TMDB_BASE_URL, ...).
        std::optional<TmdbClient::Endpoints> tmdbEndpoints;
        // Secrets (ADR-007): createDefault() uses the keychain with the owner-only file as fallback; tests pass an
        // InMemorySecretStore or a FileSecretStore. Required.
        std::unique_ptr<SecretStore> secrets;
        // MAKARA_TMDB_API_KEY; nullopt: TmdbKeyProvider::environmentKey() (tests pass their own, usually empty).
        std::optional<QString> tmdbEnvironmentKey;
        // TMDB images (ImageCache); empty: AppPaths::imagesDir().
        QString imagesDir;
        // Interface language for metadata ("tr" | "en"); empty: LanguageManager::current()'s effective language
        // ("en" without one).
        std::function<QString()> metadataLanguage;
        // MatchService::Options::followTriggers: match pending files when the key is loaded / validated and after
        // every scan (QML tests that script rows themselves: false).
        bool autoMatch = true;
        // Keeps the system awake during playback; nullptr (tests): nothing does.
        std::unique_ptr<SleepInhibitor> sleepInhibitor{};
        // OpenSubtitles API base URL; nullopt: OpenSubtitlesClient::baseFromEnvironment().
        std::optional<QUrl> openSubtitlesBase{};
    };

    explicit AppContext(Parts parts);
    ~AppContext();

    AppContext(const AppContext &) = delete;
    AppContext &operator=(const AppContext &) = delete;
    AppContext(AppContext &&) = delete;
    AppContext &operator=(AppContext &&) = delete;

    // The application's graph: AppPaths data directories, Database at AppPaths::databaseFile() (migrated),
    // LinuxVolumeSource, system clock and file system. IoError / Database* errors if the profile cannot be opened.
    [[nodiscard]] static std::expected<std::unique_ptr<AppContext>, Error> createDefault();

    [[nodiscard]] Database &database() const;
    [[nodiscard]] VolumeSource &volumes() const;
    [[nodiscard]] Router &router() const;
    [[nodiscard]] WindowGeometry &windowGeometry() const;
    [[nodiscard]] FolderService &folders() const;
    [[nodiscard]] ScanService &scans() const;
    // The one QNetworkAccessManager of the process (ADR-004) and the clients built on it. The TMDB key is set by its
    // TmdbKeyProvider below; until it has one, TMDB calls fail with Unauthorized without sending a request.
    [[nodiscard]] HttpClient &http() const;
    [[nodiscard]] TmdbClient &tmdb() const;
    // Secret storage and the TMDB key (T-014). Nothing reads the store on construction: the owner starts it with
    // tmdbKeys().load() (main.cpp; TestAppContext), so a graph built in a test never touches the real keychain.
    // TMDB work that needs the key waits for tmdbKeys().isLoaded() (T-015).
    [[nodiscard]] SecretStore &secrets() const;
    [[nodiscard]] TmdbKeyProvider &tmdbKeys() const;
    [[nodiscard]] TmdbSettingsViewModel &tmdbSettings() const;
    // The OpenSubtitles client and its stored account (T-038), read with openSubtitlesAccount().load() like the TMDB
    // key; Settings > Subtitles (QML singleton `SubtitleSettings`).
    [[nodiscard]] OpenSubtitlesClient &openSubtitles() const;
    [[nodiscard]] OpenSubtitlesAccountService &openSubtitlesAccount() const;
    [[nodiscard]] SubtitleSettingsViewModel &subtitleSettings() const;
    // TMDB images below imagesDir and the matching of pending files (T-015). Matching starts by itself once the key
    // is loaded (tmdbKeys().load()) and there is one, on keyBecameValid and after every completed scan.
    [[nodiscard]] ImageCache &images() const;
    [[nodiscard]] MatchService &matches() const;
    // Watched marks set by hand (T-027). The pages, shelves and grids follow it and playback().
    [[nodiscard]] WatchStateService &watchState() const;
    // Home's view-model (T-016; QML singleton `Library`): setup / preparing / home, featured item, "Recently added".
    [[nodiscard]] HomeViewModel &home() const;
    // What every "Play" of a library file goes through (T-033; QML singleton `PlayGate`).
    [[nodiscard]] PlayGate &playGate() const;
    // Files opened from outside the library pages (T-044; QML singleton `FileOpener`).
    [[nodiscard]] FileOpener &fileOpener() const;
    // The Movies / TV Shows grids (T-019; QML singleton `Browse`).
    [[nodiscard]] BrowseViewModel &browse() const;
    // The "Fix match" dialog (T-030; QML singleton `FixMatch`).
    [[nodiscard]] FixMatchViewModel &fixMatch() const;
    // The Unmatched page (T-029; QML singleton `Unmatched`).
    [[nodiscard]] UnmatchedModel &unmatched() const;
    // The movie / series detail pages (T-020, T-021; QML singleton `Details`).
    [[nodiscard]] DetailsViewModel &details() const;
    // The player's rules (T-022; QML singleton `Player`).
    [[nodiscard]] PlayerController &player() const;
    // Stores and restores the progress, tracks and subtitle delay of the files `player` plays (T-026).
    [[nodiscard]] PlaybackSession &playback() const;

    // The player's online subtitle search (T-039; QML singleton `SubtitleSearch`).
    [[nodiscard]] SubtitleSearchModel &subtitleSearch() const;

    // The episode after the one `player` has finished (T-043; QML singleton `NextEpisode`).
    [[nodiscard]] NextEpisodeController &nextEpisode() const;

    // Ends `player`'s file when its disk goes away (T-034; QML singleton `DiskLoss`).
    [[nodiscard]] DiskLossWatch &diskLoss() const;

    // The instance the QML singletons use; nullptr until one is installed.
    [[nodiscard]] static AppContext *current();
    static void setCurrent(AppContext *context);

private:
    Parts m_parts;
    std::unique_ptr<Router> m_router;
    std::unique_ptr<WindowGeometry> m_windowGeometry;
    std::unique_ptr<FolderService> m_folders;
    std::unique_ptr<ScanService> m_scans;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<HttpClient> m_http;
    std::unique_ptr<TmdbClient> m_tmdb;
    std::unique_ptr<TmdbKeyProvider> m_tmdbKeys;
    std::unique_ptr<TmdbSettingsViewModel> m_tmdbSettings;
    std::unique_ptr<OpenSubtitlesClient> m_openSubtitles;
    std::unique_ptr<OpenSubtitlesAccountService> m_openSubtitlesAccount;
    std::unique_ptr<SubtitleSettingsViewModel> m_subtitleSettings;
    std::unique_ptr<ImageCache> m_images;
    std::unique_ptr<MatchService> m_matches;
    std::unique_ptr<WatchStateService> m_watchState;
    std::unique_ptr<PlayGate> m_playGate;
    std::unique_ptr<FileOpener> m_fileOpener;
    std::unique_ptr<HomeViewModel> m_home;
    std::unique_ptr<BrowseViewModel> m_browse;
    std::unique_ptr<UnmatchedModel> m_unmatched;
    std::unique_ptr<FixMatchViewModel> m_fixMatch;
    std::unique_ptr<DetailsViewModel> m_details;
    std::unique_ptr<ExternalSubtitleService> m_subtitles;
    std::unique_ptr<PlayerController> m_player;
    std::unique_ptr<PlaybackSession> m_playback;
    std::unique_ptr<OnlineSubtitleService> m_onlineSubtitles;
    std::unique_ptr<SubtitleSearchModel> m_subtitleSearch;
    std::unique_ptr<NextEpisodeController> m_nextEpisode;
    std::unique_ptr<DiskLossWatch> m_diskLoss;
};
