# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)

project(makara
    VERSION 0.1.1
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

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent Gui Quick QuickControls2 Qml Sql Network DBus Svg Test LinguistTools)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# libmpv + MpvQt (ADR-002); MpvQt::MpvQt brings Libmpv::Libmpv (mpv/client.h).
find_package(MpvQt 1.1 REQUIRED)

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
    makara_app
    makara_core
    makara_data
    makara_services
    makara_qmlplugin
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Qml
)

# ---------------------------------------------------------------------------------------------------- Install
# For this machine's user: cmake --install build/release --prefix ~/.local (T-045). Everything else is in the binary.
include(GNUInstallDirs)
install(TARGETS makara RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES packaging/makara.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES packaging/makara.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
# Settings > About says that the license texts come with the app.
install(FILES LICENSE THIRD_PARTY.md assets/icons/LICENSE-lucide.txt packaging/copyright
    DESTINATION "${CMAKE_INSTALL_DOCDIR}")
include(packaging/deb.cmake)

# ---------------------------------------------------------------------------------------------------- Translations
# ID-based translations (ADR-008): i18n/makara_<lang>.ts -> :/i18n/makara_<lang>.qm, embedded in makara_qml.
# `cmake --build --preset dev --target update_translations` runs lupdate over the application targets. lupdate would
# mark every ID that no source uses yet as "vanished" (and lrelease would drop it), so a catalog of all IDs already in
# the .ts files is regenerated right before lupdate and passed as an extra, never-compiled source.
set(MAKARA_TS_FILES "${PROJECT_SOURCE_DIR}/i18n/makara_en.ts" "${PROJECT_SOURCE_DIR}/i18n/makara_tr.ts")
set(MAKARA_LUPDATE_CATALOG "${CMAKE_BINARY_DIR}/i18n/lupdate_catalog.js")
qt_add_translations(
    TARGETS makara_qml
    SOURCE_TARGETS makara makara_qml makara_services makara_core makara_data makara_app
    TS_FILES ${MAKARA_TS_FILES}
    SOURCES "${MAKARA_LUPDATE_CATALOG}"
    RESOURCE_PREFIX /i18n
    LUPDATE_TARGET makara_lupdate
    LRELEASE_TARGET makara_lrelease
    LUPDATE_OPTIONS -locations none
    LRELEASE_OPTIONS -idbased
    NO_GENERATE_PLURALS_TS_FILE
)
add_custom_target(makara_lupdate_catalog
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/i18n_catalog.py"
        "${PROJECT_SOURCE_DIR}/i18n/makara_en.ts" "${MAKARA_LUPDATE_CATALOG}"
    BYPRODUCTS "${MAKARA_LUPDATE_CATALOG}"
    COMMENT "Generating the lupdate ID catalog from i18n/makara_en.ts"
    VERBATIM
)
add_dependencies(makara_lupdate makara_lupdate_catalog)

# ---------------------------------------------------------------------------------------------------- Tests
if(MAKARA_BUILD_TESTS AND EXISTS "${PROJECT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
endif()
