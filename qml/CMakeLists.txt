# SPDX-License-Identifier: GPL-3.0-or-later
# QML module "Makara". A static backing library (instead of attaching the module to the executable) lets tests
# link the very same module: link makara_qmlplugin and add Q_IMPORT_QML_PLUGIN(MakaraPlugin).

qt_add_library(makara_qml STATIC)

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

set(platform_dir "${PROJECT_SOURCE_DIR}/src/platform")

qt_add_qml_module(makara_qml
    URI Makara
    VERSION 1.0
    PLUGIN_TARGET makara_qmlplugin
    CLASS_NAME MakaraPlugin
    QML_FILES
        Main.qml
        Theme.qml
        player/DiagnosticsPanel.qml
        player/PlayerButton.qml
        player/PlayerPage.qml
    # C++ singletons exposed to QML (ADR-010): they must be sources of this target to be registered.
    SOURCES
        ${platform_dir}/Fmt.cpp
        ${platform_dir}/Fmt.h
        ${platform_dir}/LanguageManager.cpp
        ${platform_dir}/LanguageManager.h
        registration/PlayerRegistration.h
        registration/UiRegistration.h
)

target_include_directories(makara_qml PUBLIC "${platform_dir}")
# qmltyperegistrar includes registration headers by file name.
target_include_directories(makara_qml PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/registration")
target_link_libraries(makara_qml PUBLIC makara_services Qt6::Qml PRIVATE Qt6::Quick)
