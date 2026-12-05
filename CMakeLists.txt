# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(makara
    VERSION 0.1.0
    DESCRIPTION "Poster-shelf video player for local film and series archives"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# No C++20 modules: skip dependency scanning (faster builds, and keeps GCC-only module flags out of
# compile_commands.json so clang-tidy can read it).
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(MAKARA_WERROR "Treat compiler warnings as errors" OFF)
option(MAKARA_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(MAKARA_BUILD_TESTS "Build the test suite" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Qml Sql Network DBus Svg Test)

qt_standard_project_setup(REQUIRES 6.8)
qt_policy(SET QTP0001 NEW)

# All QML modules land in one predictable tree (build/<preset>/qml/<URI>/) so tests and tooling can import them.
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

# Warning policy (CLAUDE.md): -Wall -Wextra -Wpedantic everywhere, -Werror in the dev preset.
add_compile_options(-Wall -Wextra -Wpedantic)
if(MAKARA_WERROR)
    add_compile_options(-Werror)
endif()

if(MAKARA_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

# Application identity (name + version) is exposed to C++ through src/app/AppInfo.h.
add_library(makara_app_info INTERFACE)
target_include_directories(makara_app_info INTERFACE "${PROJECT_SOURCE_DIR}/src/app")
target_compile_definitions(makara_app_info INTERFACE MAKARA_VERSION="${PROJECT_VERSION}")

add_subdirectory(src)

# ---------------------------------------------------------------------------------------------------- QML module
# QML module URI "Makara" (qml/CMakeLists.txt): static backing library makara_qml + static plugin makara_qmlplugin.
add_subdirectory(qml)

# ---------------------------------------------------------------------------------------------------- Executable
qt_add_executable(makara src/app/main.cpp)

set_target_properties(makara PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    WIN32_EXECUTABLE OFF
    MACOSX_BUNDLE OFF
    # Qt is a shared distro build: QML imports resolve at run time, so the static-Qt import scan (which also
    # warns because Ubuntu does not auto-load Qt's QML plugin CMake targets) is not needed.
    QT_QML_MODULE_NO_IMPORT_SCAN TRUE
)

target_link_libraries(makara PRIVATE
    makara_app_info
    makara_core
    makara_data
    makara_services
    makara_qmlplugin
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
)

# ---------------------------------------------------------------------------------------------------- Tests
if(MAKARA_BUILD_TESTS AND EXISTS "${PROJECT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
endif()
