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
)

target_link_libraries(makara_qml PRIVATE Qt6::Quick Qt6::Qml)
