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
        Main.qml
        Theme.qml
        player/DiagnosticsPanel.qml
        player/PlayerButton.qml
        player/PlayerPage.qml
    # Only thin QML_FOREIGN registration structs (ADR-010 update, T-046); the classes live in makara_services.
    SOURCES
        registration/PlatformRegistration.h
        registration/PlayerRegistration.h
        registration/UiRegistration.h
)

# qmltyperegistrar includes registration headers by file name.
target_include_directories(makara_qml PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/registration")
target_link_libraries(makara_qml PUBLIC makara_services Qt6::Qml PRIVATE Qt6::Quick)
