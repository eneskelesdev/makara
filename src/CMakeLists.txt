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
add_library(makara_services STATIC
    platform/PlatformPlaceholder.cpp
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
