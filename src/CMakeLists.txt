# SPDX-License-Identifier: GPL-3.0-or-later
# Layered static libraries (ADR-010). Dependency direction: services -> data -> core.

# core: pure logic, Qt Core only (no network, database, file system or mpv).
add_library(makara_core STATIC
    core/AbLoopState.cpp
    core/AbLoopState.h
    core/Clock.h
    core/CorePlaceholder.cpp
    core/Error.h
    core/ErrorMessages.cpp
    core/ErrorMessages.h
    core/MediaNameParser.cpp
    core/MediaNameParser.h
    core/MountInfoParser.cpp
    core/MountInfoParser.h
    core/OsHash.cpp
    core/OsHash.h
    core/ProgressPolicy.cpp
    core/ProgressPolicy.h
    core/Redact.cpp
    core/Redact.h
    core/SubtitleEncoding.cpp
    core/SubtitleEncoding.h
    core/TextNormalize.cpp
    core/TextNormalize.h
    core/TmdbMatcher.cpp
    core/TmdbMatcher.h
    core/WindowGeometryPolicy.cpp
    core/WindowGeometryPolicy.h
)
target_include_directories(makara_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")
target_link_libraries(makara_core PUBLIC Qt6::Core)

# data: Database, migrations, repositories (Qt SQL).
# Single SQLite connection on the main thread (ADR-003); migrations are embedded as :/migrations/NNNN_<name>.sql.
add_library(makara_data STATIC
    data/Database.cpp
    data/Database.h
    data/DbLog.cpp
    data/DbLog.h
    data/SqlScript.cpp
    data/SqlScript.h
    data/repositories/ExternalPlaybackRepository.cpp
    data/repositories/ExternalPlaybackRepository.h
    data/repositories/FolderRepository.cpp
    data/repositories/FolderRepository.h
    data/repositories/MediaFileRepository.cpp
    data/repositories/MediaFileRepository.h
    data/repositories/MetadataRepository.cpp
    data/repositories/MetadataRepository.h
    data/repositories/PlaybackStateRepository.cpp
    data/repositories/PlaybackStateRepository.h
    data/repositories/SqlValues.h
    data/repositories/SubtitleRepository.cpp
    data/repositories/SubtitleRepository.h
)
target_include_directories(makara_data PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/data" "${CMAKE_CURRENT_SOURCE_DIR}/data/repositories")
target_link_libraries(makara_data PUBLIC makara_core Qt6::Sql)
# Every migration script must be listed here (Database applies them in NNNN order).
qt_add_resources(makara_data "makara_migrations"
    PREFIX "/migrations"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data/migrations"
    FILES
        data/migrations/0001_initial.sql
        data/migrations/0002_scan.sql
        data/migrations/0003_parser_version.sql
        data/migrations/0004_browse_indexes.sql
        data/migrations/0005_rematch_unmatched.sql
        data/migrations/0006_external_playback.sql
)

# libudev: file system UUID and label of block devices (ADR-006).
find_package(PkgConfig REQUIRED)
pkg_check_modules(UDEV REQUIRED IMPORTED_TARGET GLOBAL libudev)

# QtKeychain (Secret Service / GNOME Keyring): storage of the TMDB key and other secrets (ADR-007).
find_package(Qt6Keychain REQUIRED)

# services: library/, player/, net/, platform/, ui/ (view-models and list models).
# QML-exposed classes stay here and are registered by thin QML_FOREIGN structs in makara_qml (qml/registration,
# ADR-010 update T-046), so every service can use every other one without a target cycle.
add_library(makara_services STATIC
    library/ContinueWatching.cpp
    library/ContinueWatching.h
    library/FileWalker.cpp
    library/FileWalker.h
    library/FolderInfo.h
    library/FolderService.cpp
    library/FolderService.h
    library/LibraryQueries.cpp
    library/LibraryQueries.h
    library/MatchService.cpp
    library/MatchService.h
    library/OpenSubtitlesAccountService.cpp
    library/OpenSubtitlesAccountService.h
    library/ScanLog.cpp
    library/ScanLog.h
    library/MissingFiles.cpp
    library/MissingFiles.h
    library/ScanService.cpp
    library/ScanService.h
    library/TmdbKeyProvider.cpp
    library/TmdbKeyProvider.h
    library/WatchStateService.cpp
    library/WatchStateService.h
    net/HttpClient.cpp
    net/HttpClient.h
    net/ImageCache.cpp
    net/ImageCache.h
    net/NetLog.cpp
    net/NetLog.h
    net/OpenSubtitlesClient.cpp
    net/OpenSubtitlesClient.h
    net/RateLimiter.cpp
    net/RateLimiter.h
    net/TmdbClient.cpp
    net/TmdbClient.h
    net/TmdbJson.cpp
    net/TmdbJson.h
    net/TmdbTypes.h
    platform/AppPaths.cpp
    platform/AppPaths.h
    platform/FallbackSecretStore.cpp
    platform/FallbackSecretStore.h
    platform/FileSecretStore.cpp
    platform/FileSecretStore.h
    platform/FileSystemProbe.h
    platform/Fmt.cpp
    platform/Fmt.h
    platform/FolderLocator.cpp
    platform/FolderLocator.h
    platform/KeychainSecretStore.cpp
    platform/KeychainSecretStore.h
    platform/LanguageManager.cpp
    platform/LanguageManager.h
    platform/LinuxVolumeSource.cpp
    platform/LinuxVolumeSource.h
    platform/MotionPreference.cpp
    platform/MotionPreference.h
    platform/SecretLog.cpp
    platform/SecretLog.h
    platform/SecretStore.h
    platform/SleepInhibitor.cpp
    platform/SleepInhibitor.h
    platform/VolumeLog.cpp
    platform/VolumeLog.h
    platform/VolumeSource.h
    player/HwdecConfig.cpp
    player/HwdecConfig.h
    player/MpvEngine.cpp
    player/MpvEngine.h
    player/MpvVideoItem.cpp
    player/MpvVideoItem.h
    player/ExternalSubtitleService.cpp
    player/ExternalSubtitleService.h
    player/DiskLossWatch.cpp
    player/DiskLossWatch.h
    player/OnlineSubtitleService.cpp
    player/OnlineSubtitleService.h
    player/PlaybackSession.cpp
    player/PlaybackSession.h
    player/PlayerController.cpp
    player/PlayerController.h
    player/PlayerEngine.cpp
    player/PlayerEngine.h
    player/PlayerLog.cpp
    player/PlayerLog.h
    player/SubtitleLanguages.cpp
    player/SubtitleLanguages.h
    player/TrackNames.cpp
    player/TrackNames.h
    ui/AboutInfo.cpp
    ui/AboutInfo.h
    ui/BannerModel.cpp
    ui/BannerModel.h
    ui/BrowseViewModel.cpp
    ui/BrowseViewModel.h
    ui/ContinueShelfModel.cpp
    ui/ContinueShelfModel.h
    ui/DetailsViewModel.cpp
    ui/DetailsViewModel.h
    ui/EpisodeListModel.cpp
    ui/EpisodeListModel.h
    ui/FolderListModel.cpp
    ui/FolderListModel.h
    ui/GenreShelvesModel.cpp
    ui/GenreShelvesModel.h
    ui/GridModel.cpp
    ui/GridModel.h
    ui/HomeViewModel.cpp
    ui/HomeViewModel.h
    ui/InPlaceListModel.h
    ui/LaunchContext.cpp
    ui/LaunchContext.h
    ui/LibraryPresentation.cpp
    ui/LibraryPresentation.h
    ui/MovieDetailModel.cpp
    ui/MovieDetailModel.h
    ui/NextEpisodeController.cpp
    ui/NextEpisodeController.h
    ui/PlayGate.cpp
    ui/PlayGate.h
    ui/PlayRequest.h
    ui/RecentShelfModel.cpp
    ui/RecentShelfModel.h
    ui/Router.cpp
    ui/Router.h
    ui/SeriesDetailModel.cpp
    ui/SeriesDetailModel.h
    ui/SubtitleSearchModel.cpp
    ui/SubtitleSearchModel.h
    ui/SubtitleSettingsViewModel.cpp
    ui/SubtitleSettingsViewModel.h
    ui/TmdbSettingsViewModel.cpp
    ui/TmdbSettingsViewModel.h
    ui/TrackListModel.cpp
    ui/TrackListModel.h
    ui/UiLog.cpp
    ui/UiLog.h
    ui/FileOpener.cpp
    ui/FileOpener.h
    ui/FixMatchViewModel.cpp
    ui/FixMatchViewModel.h
    ui/UnmatchedModel.cpp
    ui/UnmatchedModel.h
    ui/WindowGeometry.cpp
    ui/WindowGeometry.h
)
target_include_directories(makara_services PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(makara_services PUBLIC
    makara_core
    makara_data
    Qt6::Concurrent
    Qt6::Gui
    Qt6::Network
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::Svg
    MpvQt::MpvQt
    PkgConfig::UDEV
    Qt6Keychain::Qt6Keychain
)
# HttpClient's User-Agent carries the application version (AppInfo.h).
target_link_libraries(makara_services PRIVATE makara_app_info)
# Metatypes (moc JSON) of the services, so makara_qml can register them with QML_FOREIGN. MpvQt ships no metatypes:
# moc's JSON for MpvAbstractItem is generated here so QML knows VideoSurface's base classes (QQuickItem properties).
get_target_property(mpvqt_include_dirs MpvQt::MpvQt INTERFACE_INCLUDE_DIRECTORIES)
find_file(MAKARA_MPVQT_ITEM_HEADER mpvabstractitem.h PATHS ${mpvqt_include_dirs} NO_DEFAULT_PATH REQUIRED)
set(mpvqt_item_moc "${CMAKE_CURRENT_BINARY_DIR}/mpvqt_metatypes/moc_mpvabstractitem.cpp")
add_custom_command(
    OUTPUT "${mpvqt_item_moc}.json"
    COMMAND Qt6::moc --output-json -o "${mpvqt_item_moc}" "${MAKARA_MPVQT_ITEM_HEADER}"
    DEPENDS "${MAKARA_MPVQT_ITEM_HEADER}"
    COMMENT "Generating QML metatypes for MpvQt's MpvAbstractItem"
    VERBATIM
)
qt_extract_metatypes(makara_services MANUAL_MOC_JSON_FILES "${mpvqt_item_moc}.json")

# app: composition root (AppContext), command line parsing, --diag-run (main.cpp itself is the executable's only
# source). The QML module links it: the singletons' create() functions return AppContext::current()'s objects.
add_library(makara_app STATIC
    app/AppContext.cpp
    app/AppContext.h
    app/CommandLine.cpp
    app/CommandLine.h
    app/DiagRun.cpp
    app/DiagRun.h
    app/StandalonePlayer.cpp
    app/StandalonePlayer.h
    app/StartupError.cpp
    app/StartupError.h
)
target_include_directories(makara_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/app")
target_link_libraries(makara_app PUBLIC Qt6::Core makara_services)
