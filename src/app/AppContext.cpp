// SPDX-License-Identifier: GPL-3.0-or-later
#include "AppContext.h"

#include "Clock.h"
#include "Database.h"
#include "library/FolderService.h"
#include "library/MatchService.h"
#include "library/OpenSubtitlesAccountService.h"
#include "library/ScanService.h"
#include "library/TmdbKeyProvider.h"
#include "library/WatchStateService.h"
#include "net/HttpClient.h"
#include "net/ImageCache.h"
#include "net/OpenSubtitlesClient.h"
#include "platform/AppPaths.h"
#include "platform/FallbackSecretStore.h"
#include "platform/FileSecretStore.h"
#include "platform/FileSystemProbe.h"
#include "platform/KeychainSecretStore.h"
#include "platform/LanguageManager.h"
#include "platform/LinuxVolumeSource.h"
#include "platform/SecretStore.h"
#include "platform/SleepInhibitor.h"
#include "player/DiskLossWatch.h"
#include "player/ExternalSubtitleService.h"
#include "player/OnlineSubtitleService.h"
#include "player/PlaybackSession.h"
#include "player/PlayerController.h"
#include "ui/BrowseViewModel.h"
#include "ui/DetailsViewModel.h"
#include "ui/FileOpener.h"
#include "ui/FixMatchViewModel.h"
#include "ui/HomeViewModel.h"
#include "ui/NextEpisodeController.h"
#include "ui/PlayGate.h"
#include "ui/Router.h"
#include "ui/SubtitleSearchModel.h"
#include "ui/SubtitleSettingsViewModel.h"
#include "ui/TmdbSettingsViewModel.h"
#include "ui/UnmatchedModel.h"
#include "ui/WindowGeometry.h"

#include <QNetworkAccessManager>

#include <utility>

namespace {
AppContext *s_current = nullptr;
} // namespace

AppContext::AppContext(Parts parts)
    : m_parts(std::move(parts))
{
    Q_ASSERT(m_parts.database);
    Q_ASSERT(m_parts.volumes);
    Q_ASSERT(m_parts.secrets);
    if (!m_parts.clock) {
        m_parts.clock = &SystemClock::instance();
    }
    if (!m_parts.probe) {
        m_parts.probe = &RealFileSystemProbe::instance();
    }
    m_router = std::make_unique<Router>();
    m_windowGeometry = std::make_unique<WindowGeometry>(m_parts.settingsFile);
    // Resolves every folder against the first volume list right away (start-up order, step 2).
    m_folders = std::make_unique<FolderService>(*m_parts.database, *m_parts.volumes, *m_parts.clock, *m_parts.probe,
                                                FolderService::Options{.subtitlesDir = m_parts.subtitlesDir});
    m_scans = std::make_unique<ScanService>(
        *m_parts.database, *m_folders, *m_parts.clock,
        ScanService::Options{.batchSize = m_parts.scanBatchSize, .followScanRequests = m_parts.scanAddedFolders});
    m_network = std::make_unique<QNetworkAccessManager>();
    m_http = std::make_unique<HttpClient>(*m_network, HttpClient::Options{});
    m_tmdb = std::make_unique<TmdbClient>(*m_http, m_parts.tmdbEndpoints ? *m_parts.tmdbEndpoints
                                                                         : TmdbClient::Endpoints::fromEnvironment());
    m_tmdbKeys = std::make_unique<TmdbKeyProvider>(*m_parts.secrets, *m_tmdb,
                                                   m_parts.tmdbEnvironmentKey ? *m_parts.tmdbEnvironmentKey
                                                                              : TmdbKeyProvider::environmentKey());
    m_tmdbSettings = std::make_unique<TmdbSettingsViewModel>(*m_tmdbKeys);
    m_openSubtitles = std::make_unique<OpenSubtitlesClient>(
        *m_http, m_parts.openSubtitlesBase ? *m_parts.openSubtitlesBase : OpenSubtitlesClient::baseFromEnvironment());
    m_openSubtitlesAccount = std::make_unique<OpenSubtitlesAccountService>(*m_parts.secrets, *m_openSubtitles);
    m_subtitleSettings = std::make_unique<SubtitleSettingsViewModel>(*m_openSubtitlesAccount, m_parts.settingsFile);
    m_images = std::make_unique<ImageCache>(*m_http, *m_tmdb,
                                            m_parts.imagesDir.isEmpty() ? AppPaths::imagesDir() : m_parts.imagesDir);
    std::function<QString()> language = m_parts.metadataLanguage;
    if (!language) {
        language = [] {
            const LanguageManager *languages = LanguageManager::current();
            return languages ? languages->effectiveLanguage() : QStringLiteral("en");
        };
    }
    m_matches = std::make_unique<MatchService>(
        *m_parts.database, *m_tmdb, *m_images, *m_tmdbKeys, m_scans.get(), *m_parts.clock,
        MatchService::Options{.language = std::move(language), .followTriggers = m_parts.autoMatch});
    if (const LanguageManager *languages = LanguageManager::current(); languages && m_parts.autoMatch) {
        QObject::connect(languages, &LanguageManager::effectiveLanguageChanged, m_matches.get(),
                         &MatchService::retryPending);
    }
    m_watchState = std::make_unique<WatchStateService>(*m_parts.database, *m_parts.clock);
    m_playGate = std::make_unique<PlayGate>(*m_parts.database, *m_folders, *m_scans, *m_router, *m_parts.probe,
                                            PlayGate::Options{});
    m_fileOpener = std::make_unique<FileOpener>(*m_parts.database, *m_parts.clock, *m_folders, *m_router);
    m_home = std::make_unique<HomeViewModel>(*m_parts.database, *m_folders, *m_scans, *m_matches, *m_watchState,
                                             *m_router, *m_playGate, m_images->imagesDir(), HomeViewModel::Options{});
    m_browse = std::make_unique<BrowseViewModel>(*m_parts.database, *m_folders, *m_scans, *m_matches, *m_router,
                                                 m_images->imagesDir(), BrowseViewModel::Options{});
    m_unmatched = std::make_unique<UnmatchedModel>(*m_parts.database, *m_folders, *m_scans, *m_matches, *m_playGate);
    m_fixMatch = std::make_unique<FixMatchViewModel>(*m_matches, *m_tmdb, *m_tmdbKeys, *m_router);
    m_details = std::make_unique<DetailsViewModel>(*m_parts.database, *m_folders, *m_scans, *m_matches, *m_watchState,
                                                   *m_playGate, m_images->imagesDir());
    m_player = std::make_unique<PlayerController>(m_parts.settingsFile, LanguageManager::current());
    m_subtitles = std::make_unique<ExternalSubtitleService>(*m_parts.database, *m_parts.clock,
                                                            m_parts.subtitlesDir.isEmpty() ? AppPaths::subtitlesDir()
                                                                                           : m_parts.subtitlesDir);
    m_player->setSubtitleService(m_subtitles.get());
    m_player->setSleepInhibitor(m_parts.sleepInhibitor.get());
    m_playback = std::make_unique<PlaybackSession>(*m_parts.database, *m_parts.clock, *m_player, *m_subtitles,
                                                   PlaybackSession::Options{});
    m_onlineSubtitles = std::make_unique<OnlineSubtitleService>(*m_parts.database, *m_parts.clock, *m_openSubtitles,
                                                                *m_openSubtitlesAccount, *m_subtitles);
    m_subtitleSearch = std::make_unique<SubtitleSearchModel>(*m_onlineSubtitles, *m_openSubtitlesAccount, *m_subtitles,
                                                             *m_player, *m_parts.clock, m_parts.settingsFile);
    m_nextEpisode = std::make_unique<NextEpisodeController>(*m_parts.database, *m_folders, *m_parts.probe, *m_player,
                                                            *m_playGate, m_parts.settingsFile, m_images->imagesDir(),
                                                            NextEpisodeController::Options{});
    m_diskLoss = std::make_unique<DiskLossWatch>(*m_parts.database, *m_parts.clock, *m_folders, *m_player);
    QObject::connect(m_playback.get(), &PlaybackSession::progressChanged, m_details.get(), &DetailsViewModel::refresh);
    QObject::connect(m_playback.get(), &PlaybackSession::progressChanged, m_home.get(),
                     &HomeViewModel::scheduleRefresh);
    QObject::connect(m_playback.get(), &PlaybackSession::progressChanged, m_browse.get(),
                     &BrowseViewModel::scheduleRefresh);
    QObject::connect(m_playback.get(), &PlaybackSession::progressChanged, m_unmatched.get(),
                     &UnmatchedModel::scheduleRefresh);
    QObject::connect(m_watchState.get(), &WatchStateService::changed, m_home.get(), &HomeViewModel::scheduleRefresh);
    QObject::connect(m_watchState.get(), &WatchStateService::changed, m_browse.get(),
                     &BrowseViewModel::scheduleRefresh);
}

AppContext::~AppContext()
{
    if (s_current == this) {
        s_current = nullptr;
    }
    // Home, the grids and the detail pages follow the services below.
    m_diskLoss.reset();
    m_nextEpisode.reset();
    m_subtitleSearch.reset();
    m_onlineSubtitles.reset();
    m_playback.reset();
    m_player.reset();
    m_subtitles.reset();
    m_details.reset();
    m_fixMatch.reset();
    m_unmatched.reset();
    m_browse.reset();
    m_home.reset();
    m_fileOpener.reset();
    m_playGate.reset();
    m_watchState.reset();
    // Matching before everything it uses (its pending continuations are dropped with it); the image cache waits for
    // its file writes.
    m_matches.reset();
    m_images.reset();
    m_subtitleSettings.reset();
    m_openSubtitlesAccount.reset();
    m_openSubtitles.reset();
    // The key owner and its view-model before the client and the store they use.
    m_tmdbSettings.reset();
    m_tmdbKeys.reset();
    // Network clients first (pending requests are cancelled), the manager they use after them.
    m_tmdb.reset();
    m_http.reset();
    m_network.reset();
    // Services go before the database and the volume source they use; the scan (waits for its worker) first.
    m_scans.reset();
    m_folders.reset();
    m_windowGeometry.reset();
    m_router.reset();
}

std::expected<std::unique_ptr<AppContext>, Error> AppContext::createDefault()
{
    if (auto dirs = AppPaths::ensureDataDirs(); !dirs) {
        return std::unexpected(dirs.error());
    }
    auto database = Database::open(AppPaths::databaseFile());
    if (!database) {
        return std::unexpected(database.error());
    }
    return std::make_unique<AppContext>(Parts{
        .database = std::move(*database),
        .volumes = std::make_unique<LinuxVolumeSource>(),
        .clock = nullptr,
        .probe = nullptr,
        .settingsFile = AppPaths::settingsFile(),
        .subtitlesDir = AppPaths::subtitlesDir(),
        .scanBatchSize = 200,
        .scanAddedFolders = true,
        .tmdbEndpoints = std::nullopt,
        .secrets = std::make_unique<FallbackSecretStore>(std::make_unique<KeychainSecretStore>(),
                                                         std::make_unique<FileSecretStore>(AppPaths::secretsFile())),
        .tmdbEnvironmentKey = std::nullopt,
        .imagesDir = AppPaths::imagesDir(),
        .metadataLanguage = {},
        .autoMatch = true,
        .sleepInhibitor = std::make_unique<DBusSleepInhibitor>(),
        .openSubtitlesBase = std::nullopt,
    });
}

Database &AppContext::database() const
{
    return *m_parts.database;
}

VolumeSource &AppContext::volumes() const
{
    return *m_parts.volumes;
}

Router &AppContext::router() const
{
    return *m_router;
}

WindowGeometry &AppContext::windowGeometry() const
{
    return *m_windowGeometry;
}

FolderService &AppContext::folders() const
{
    return *m_folders;
}

ScanService &AppContext::scans() const
{
    return *m_scans;
}

HttpClient &AppContext::http() const
{
    return *m_http;
}

TmdbClient &AppContext::tmdb() const
{
    return *m_tmdb;
}

SecretStore &AppContext::secrets() const
{
    return *m_parts.secrets;
}

TmdbKeyProvider &AppContext::tmdbKeys() const
{
    return *m_tmdbKeys;
}

TmdbSettingsViewModel &AppContext::tmdbSettings() const
{
    return *m_tmdbSettings;
}

OpenSubtitlesClient &AppContext::openSubtitles() const
{
    return *m_openSubtitles;
}

OpenSubtitlesAccountService &AppContext::openSubtitlesAccount() const
{
    return *m_openSubtitlesAccount;
}

SubtitleSettingsViewModel &AppContext::subtitleSettings() const
{
    return *m_subtitleSettings;
}

ImageCache &AppContext::images() const
{
    return *m_images;
}

MatchService &AppContext::matches() const
{
    return *m_matches;
}

WatchStateService &AppContext::watchState() const
{
    return *m_watchState;
}

DiskLossWatch &AppContext::diskLoss() const
{
    return *m_diskLoss;
}

NextEpisodeController &AppContext::nextEpisode() const
{
    return *m_nextEpisode;
}

PlayGate &AppContext::playGate() const
{
    return *m_playGate;
}

FileOpener &AppContext::fileOpener() const
{
    return *m_fileOpener;
}

HomeViewModel &AppContext::home() const
{
    return *m_home;
}

BrowseViewModel &AppContext::browse() const
{
    return *m_browse;
}

FixMatchViewModel &AppContext::fixMatch() const
{
    return *m_fixMatch;
}

UnmatchedModel &AppContext::unmatched() const
{
    return *m_unmatched;
}

DetailsViewModel &AppContext::details() const
{
    return *m_details;
}

PlayerController &AppContext::player() const
{
    return *m_player;
}

PlaybackSession &AppContext::playback() const
{
    return *m_playback;
}

SubtitleSearchModel &AppContext::subtitleSearch() const
{
    return *m_subtitleSearch;
}

AppContext *AppContext::current()
{
    return s_current;
}

void AppContext::setCurrent(AppContext *context)
{
    s_current = context;
}
