# SPDX-License-Identifier: GPL-3.0-or-later
# Layered static libraries (ADR-010). Dependency direction: services -> data -> core.

# core: pure logic, Qt Core only (no network, database, file system or mpv).
add_library(makara_core STATIC
    core/CorePlaceholder.cpp
)
target_include_directories(makara_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")
target_link_libraries(makara_core PUBLIC Qt6::Core)

# data: Database, migrations, repositories (Qt SQL).
add_library(makara_data STATIC
    data/DataPlaceholder.cpp
)
target_include_directories(makara_data PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/data")
target_link_libraries(makara_data PUBLIC makara_core Qt6::Sql)

# services: library/, player/, net/, platform/, ui/ (view-models and list models).
# QML-exposed classes (QML_ELEMENT / QML_SINGLETON, e.g. platform/LanguageManager, platform/Fmt) are compiled into
# makara_qml instead (qml/CMakeLists.txt): type registration only happens for sources of the QML module target.
add_library(makara_services STATIC
    platform/AppPaths.cpp
    platform/AppPaths.h
)
target_include_directories(makara_services PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(makara_services PUBLIC
    makara_core
    makara_data
    Qt6::Network
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::Svg
)

# app: command line parsing (main.cpp itself is the executable's only source).
add_library(makara_app STATIC
    app/CommandLine.cpp
    app/CommandLine.h
)
target_include_directories(makara_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/app")
target_link_libraries(makara_app PUBLIC Qt6::Core)
