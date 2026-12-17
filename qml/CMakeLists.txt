# SPDX-License-Identifier: GPL-3.0-or-later
# QML module "Makara". A static backing library (instead of attaching the module to the executable) lets tests
# link the very same module: link makara_qmlplugin and add Q_IMPORT_QML_PLUGIN(MakaraPlugin).

qt_add_library(makara_qml STATIC)

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(makara_qml
    URI Makara
    VERSION 1.0
    PLUGIN_TARGET makara_qmlplugin
    CLASS_NAME MakaraPlugin
    QML_FILES
        AppShell.qml
        Main.qml
        StandalonePlayerWindow.qml
        StartupErrorWindow.qml
        Theme.qml
        components/AppButton.qml
        components/AppDialog.qml
        components/AppIcon.qml
        components/AppPage.qml
        components/AppScrollBar.qml
        components/AppText.qml
        components/AppTextField.qml
        components/AppToolTip.qml
        components/Badge.qml
        components/Banner.qml
        components/ContextMenu.qml
        components/ContinueCard.qml
        components/ControlBase.qml
        components/DetailHeader.qml
        components/ElevationShadow.qml
        components/EmptyState.qml
        components/EpisodeRow.qml
        components/FileDropArea.qml
        components/FileNotFoundDialog.qml
        components/FixMatchDialog.qml
        components/FocusRing.qml
        components/Hero.qml
        components/HoverShadow.qml
        components/IconButton.qml
        components/InsertDiskDialog.qml
        components/MetaRow.qml
        components/NavTab.qml
        components/OfflineBadge.qml
        components/OpenVideoDialog.qml
        components/Poster.qml
        components/PosterMask.qml
        components/ProfileErrorDetails.qml
        components/ProgressLine.qml
        components/RadioGroup.qml
        components/RadioRow.qml
        components/ResumeChoiceDialog.qml
        components/ScanProgressCard.qml
        components/ScanStatusPill.qml
        components/StatusPill.qml
        components/SearchField.qml
        components/SeasonSelector.qml
        components/Shelf.qml
        components/Skeleton.qml
        components/SortMenu.qml
        components/Spinner.qml
        components/TemporaryLocationDialog.qml
        components/Toast.qml
        components/ToggleRow.qml
        components/TopBar.qml
        components/UnmatchedRow.qml
        components/Wordmark.qml
        components/WatchProgress.qml
        pages/BrowsePage.qml
        pages/HomePage.qml
        pages/MovieDetailPage.qml
        pages/PlayerScreen.qml
        pages/SeriesDetailPage.qml
        pages/SettingsPage.qml
        pages/SetupView.qml
        pages/settings/AboutSection.qml
        pages/settings/GeneralSection.qml
        pages/settings/LibrarySection.qml
        pages/settings/SubtitlesSection.qml
        pages/settings/TmdbSection.qml
        pages/UnmatchedPage.qml
        player/DiagnosticsPanel.qml
        player/DiskLostDialog.qml
        player/NextEpisodeCard.qml
        player/OnlineSubtitlePanel.qml
        player/Osd.qml
        player/PlaybackErrorView.qml
        player/PlayerBottomBar.qml
        player/PlayerPage.qml
        player/PlayerShortcuts.qml
        player/PlayerTopBar.qml
        player/SeekBar.qml
        player/SpeedMenu.qml
        player/StatusChips.qml
        player/SubDelayControl.qml
        player/SubtitleDropOverlay.qml
        player/TrackPanel.qml
        player/VolumeSlider.qml
    # Only thin QML_FOREIGN registration structs (ADR-010 update, T-046); the classes live in makara_services.
    SOURCES
        registration/LibraryRegistration.h
        registration/PlatformRegistration.h
        registration/PlayerRegistration.h
        registration/UiRegistration.h
)

# Lucide icons (assets/icons, ISC): qrc:/icons/<name>.svg, used by components/AppIcon.qml.
qt_add_resources(makara_qml "makara_icons"
    PREFIX "/icons"
    BASE "${PROJECT_SOURCE_DIR}/assets/icons"
    FILES
        ${PROJECT_SOURCE_DIR}/assets/icons/arrow-left.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/captions.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/check.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/chevron-down.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/chevron-left.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/chevron-right.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/chevron-up.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/circle-check.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/circle-x.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/clock.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/download.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/ellipsis.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/eye-off.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/file-question-mark.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/file-up.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/film.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/folder-open.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/folder-plus.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/folder.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/gauge.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/globe.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/hard-drive.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/house.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/info.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/key.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/link.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/maximize.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/minus.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/pause.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/play.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/plus.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/repeat.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/rotate-ccw.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/search.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/settings-2.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/star.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/trash-2.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/triangle-alert.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/tv.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/unplug.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/user.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/volume-2.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/volume-x.svg
        ${PROJECT_SOURCE_DIR}/assets/icons/x.svg
)

# Settings > About (AboutInfo): the component list is THIRD_PARTY.md itself; TMDB's logo as TMDB publishes it.
set_source_files_properties(${PROJECT_SOURCE_DIR}/THIRD_PARTY.md PROPERTIES QT_RESOURCE_ALIAS THIRD_PARTY.md)
set_source_files_properties(${PROJECT_SOURCE_DIR}/assets/tmdb/tmdb-logo.svg PROPERTIES QT_RESOURCE_ALIAS tmdb-logo.svg)
qt_add_resources(makara_qml "makara_about"
    PREFIX "/about"
    FILES
        ${PROJECT_SOURCE_DIR}/THIRD_PARTY.md
        ${PROJECT_SOURCE_DIR}/assets/tmdb/tmdb-logo.svg
)

# qmltyperegistrar includes registration headers by file name.
target_include_directories(makara_qml PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/registration")
target_link_libraries(makara_qml PUBLIC makara_app makara_services Qt6::Qml PRIVATE Qt6::Quick)

# Bytecode only, no C++ from the bindings: the C++ generator drops a property read whose value is not used, and with it
# the dependency in `text: { Fmt.revision; return Fmt.speed(x); }` (ADR-008): such texts kept the old language (T-036).
set_target_properties(makara_qml PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")
