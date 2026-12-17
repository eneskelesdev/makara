# SPDX-License-Identifier: GPL-3.0-or-later
# Test infrastructure (ADR-005). Every test is its own executable (or script) registered with CTest through
# makara_add_test() / makara_add_qml_test(); see the helper documentation below.

find_package(Qt6 REQUIRED COMPONENTS QuickTest)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# Generated media fixtures (tools/make_fixtures.sh) live here, never in the source tree.
set(MAKARA_MEDIA_FIXTURES_DIR "${CMAKE_BINARY_DIR}/fixtures")
set(MAKARA_ALLOWED_TEST_LABELS unit integration qml perf gpu live)
set(MAKARA_RUN_ISOLATED "${CMAKE_CURRENT_SOURCE_DIR}/support/run_isolated.sh")

# ---------------------------------------------------------------------------------------------------- support code
# Core-only helpers usable from every C++ test: TempDataDir, LogCapture, MediaFixtures.
add_library(makara_test_support STATIC
    support/FutureWait.h
    support/LogCapture.cpp
    support/LogCapture.h
    support/MediaFixtures.cpp
    support/MediaFixtures.h
    support/TempDataDir.cpp
    support/TempDataDir.h
)
target_include_directories(makara_test_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/support")
target_link_libraries(makara_test_support PUBLIC Qt6::Core Qt6::Test)
target_compile_definitions(makara_test_support PRIVATE MAKARA_MEDIA_FIXTURES_DIR="${MAKARA_MEDIA_FIXTURES_DIR}")

# Sandbox for test executables started directly (./build/dev/tests/tst_x): an object file with a static initialiser,
# linked into every SOURCES test, so a direct run never touches the real profile (support/DirectRunIsolation.cpp).
add_library(makara_test_isolation OBJECT support/DirectRunIsolation.cpp)

# QML test hook: TestAppContext (isolated profile, LanguageManager, AppContext from fakes) and QmlTestEnvironment
# (`import MakaraTest` -> TestEnv: scripts FakeVolumeSource and scratch directories).
add_library(makara_qml_test_support STATIC
    support/QmlTestEnvironment.cpp
    support/QmlTestEnvironment.h
    support/AssumeFilesProbe.h
    support/TestAppContext.cpp
    support/TestAppContext.h
)
target_link_libraries(makara_qml_test_support PUBLIC makara_test_support makara_test_fakes makara_test_servers makara_qml
                                                     Qt6::Qml)

# Scriptable fakes of the service interfaces (FakePlayerEngine, ...); they need the service headers.
add_library(makara_test_fakes STATIC
    support/FakePlayerEngine.cpp
    support/FakePlayerEngine.h
    support/InMemorySecretStore.cpp
    support/InMemorySecretStore.h
    support/LibraryFixtureBuilder.cpp
    support/LibraryFixtureBuilder.h
)
target_link_libraries(makara_test_fakes PUBLIC makara_test_support makara_services)
target_compile_options(makara_test_fakes PRIVATE -Wno-missing-field-initializers)

# Fake TMDB server (QHttpServer) for the network tests and the fake_services demo executable (ADR-004, T-013).
# Qt HttpServer is linked by test targets only, never by the makara executable. Required: install qt6-httpserver-dev
# and qt6-websockets-dev (Ubuntu's httpserver package does not pull in the WebSockets one its CMake package needs).
set(MAKARA_TMDB_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/tmdb")
set(MAKARA_OPENSUBTITLES_FIXTURES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/opensubtitles")
find_package(Qt6 REQUIRED COMPONENTS HttpServer)
add_library(makara_test_servers STATIC
    support/FakeOpenSubtitlesServer.cpp
    support/FakeOpenSubtitlesServer.h
    support/FakeTmdbServer.cpp
    support/FakeTmdbServer.h
)
target_include_directories(makara_test_servers PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/support")
target_link_libraries(makara_test_servers PUBLIC Qt6::Core Qt6::Network Qt6::HttpServer)
target_compile_definitions(makara_test_servers PRIVATE
    MAKARA_TMDB_FIXTURES_DIR="${MAKARA_TMDB_FIXTURES_DIR}"
    MAKARA_OPENSUBTITLES_FIXTURES_DIR="${MAKARA_OPENSUBTITLES_FIXTURES_DIR}"
)

# build/<preset>/tests/fake_services --port 8099: fake TMDB and (on the next port) OpenSubtitles for demos without a key.
qt_add_executable(fake_services support/fake_services_main.cpp)
set_target_properties(fake_services PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
target_link_libraries(fake_services PRIVATE makara_test_servers)

# ---------------------------------------------------------------------------------------------------- helpers
# makara_add_test(NAME tst_x
#                 SOURCES a.cpp ...        | COMMAND <program> [args...]   (exactly one of the two)
#                 LABELS unit|integration|qml|perf|gpu|live ...
#                 [LIBS targets...] [DEFINES NAME=value ...] [ENV NAME=value ...]
#                 [FIXTURES fixtures_media ...] [TIMEOUT seconds])
#
# SOURCES builds build/<preset>/tests/<NAME> (linked with makara_test_isolation + makara_test_support + Qt6::Test +
# LIBS; run directly, the executable sandboxes itself the same way); COMMAND registers
# a script test (Python, shell). Every test runs through support/run_isolated.sh: a fresh temporary directory per
# run provides MAKARA_DATA_DIR, MAKARA_CONFIG_DIR, XDG_*_HOME and TMPDIR, and is deleted afterwards. Tests run with
# QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software, except `gpu` tests which use the real session.
# FIXTURES adds FIXTURES_REQUIRED (e.g. fixtures_media: generated media in build/<preset>/fixtures).
# A QSKIP in initTestCase() marks the whole test as "Skipped" in CTest (not passed, not failed). Caution: the skip
# pattern matches the output of any test, so a COMMAND script that relays other tests' output could hide a failure.
# Timeouts send SIGTERM first (TIMEOUT_SIGNAL_NAME), SIGKILL after a 5 s grace period.
function(makara_add_test)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "NAME;TIMEOUT" "SOURCES;COMMAND;LABELS;LIBS;DEFINES;ENV;FIXTURES")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "makara_add_test: unknown arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT arg_NAME MATCHES "^tst_")
        message(FATAL_ERROR "makara_add_test: NAME must start with tst_ (got '${arg_NAME}')")
    endif()
    if((arg_SOURCES AND arg_COMMAND) OR (NOT arg_SOURCES AND NOT arg_COMMAND))
        message(FATAL_ERROR "makara_add_test(${arg_NAME}): give exactly one of SOURCES or COMMAND")
    endif()
    if(NOT arg_LABELS)
        message(FATAL_ERROR "makara_add_test(${arg_NAME}): LABELS is required (${MAKARA_ALLOWED_TEST_LABELS})")
    endif()
    foreach(label IN LISTS arg_LABELS)
        if(NOT label IN_LIST MAKARA_ALLOWED_TEST_LABELS)
            message(FATAL_ERROR "makara_add_test(${arg_NAME}): unknown label '${label}' (${MAKARA_ALLOWED_TEST_LABELS})")
        endif()
    endforeach()

    if(arg_SOURCES)
        qt_add_executable(${arg_NAME} ${arg_SOURCES})
        # Shared distro Qt: QML imports resolve at run time; skip the static-Qt import scan (see CMakeLists.txt).
        set_target_properties(${arg_NAME} PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
        target_link_libraries(${arg_NAME} PRIVATE makara_test_isolation makara_test_support Qt6::Test ${arg_LIBS})
        if(arg_DEFINES)
            target_compile_definitions(${arg_NAME} PRIVATE ${arg_DEFINES})
        endif()
        set(command "$<TARGET_FILE:${arg_NAME}>")
    else()
        set(command ${arg_COMMAND})
    endif()

    add_test(NAME ${arg_NAME} COMMAND bash "${MAKARA_RUN_ISOLATED}" ${arg_NAME} ${command})

    set(env ${arg_ENV})
    if(NOT "gpu" IN_LIST arg_LABELS)
        list(PREPEND env "QT_QPA_PLATFORM=offscreen" "QT_QUICK_BACKEND=software")
    endif()
    if(NOT arg_TIMEOUT)
        set(arg_TIMEOUT 300)
    endif()
    set_tests_properties(${arg_NAME} PROPERTIES
        LABELS "${arg_LABELS}"
        ENVIRONMENT "${env}"
        TIMEOUT ${arg_TIMEOUT}
        # On timeout CTest sends SIGTERM (not the default SIGKILL) so run_isolated.sh can stop the test's process
        # group and remove the temporary directory; SIGKILL follows only after the grace period.
        TIMEOUT_SIGNAL_NAME SIGTERM
        TIMEOUT_SIGNAL_GRACE_PERIOD 5
        SKIP_REGULAR_EXPRESSION "SKIP   : [^\n]*::initTestCase\\(\\)"
    )
    if(arg_FIXTURES)
        set_tests_properties(${arg_NAME} PROPERTIES FIXTURES_REQUIRED "${arg_FIXTURES}")
    endif()
endfunction()

# makara_add_qml_test(NAME tst_X QML_FILE qml/tst_X.qml [LABELS ...] [LIBS ...] [FIXTURES ...] [TIMEOUT s])
# Builds a Qt Quick Test executable from qml/qml_test_main.cpp that runs exactly one QML file, with the Makara
# QML module (statically linked) and the TestAppContext hook. Label `qml` is always added.
function(makara_add_qml_test)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "NAME;QML_FILE;TIMEOUT" "LABELS;LIBS;FIXTURES;ENV")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "makara_add_qml_test: unknown arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    cmake_path(ABSOLUTE_PATH arg_QML_FILE BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE qml_file)
    if(NOT EXISTS "${qml_file}")
        message(FATAL_ERROR "makara_add_qml_test(${arg_NAME}): QML file not found: ${qml_file}")
    endif()
    set(labels qml ${arg_LABELS})
    list(REMOVE_DUPLICATES labels)
    set(extra)
    if(arg_TIMEOUT)
        list(APPEND extra TIMEOUT ${arg_TIMEOUT})
    endif()
    makara_add_test(NAME ${arg_NAME}
        SOURCES qml/qml_test_main.cpp
        LABELS ${labels}
        LIBS makara_qml_test_support makara_qmlplugin Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickTest ${arg_LIBS}
        DEFINES
            QUICK_TEST_SOURCE_DIR="${qml_file}"
            MAKARA_QML_IMPORT_DIR="${CMAKE_BINARY_DIR}/qml"
        ENV ${arg_ENV}
        FIXTURES ${arg_FIXTURES}
        ${extra}
    )
endfunction()

# ---------------------------------------------------------------------------------------------------- fixtures
# Media fixtures are generated once per build tree before any test that declares FIXTURES fixtures_media.
# Without ffmpeg this prints a warning and passes; the dependent tests then QSKIP("ffmpeg yok").
add_test(NAME fixtures_media
    COMMAND bash "${PROJECT_SOURCE_DIR}/tools/make_fixtures.sh" "${MAKARA_MEDIA_FIXTURES_DIR}")
set_tests_properties(fixtures_media PROPERTIES
    FIXTURES_SETUP fixtures_media
    LABELS "fixtures"
    TIMEOUT 300
)

# ---------------------------------------------------------------------------------------------------- unit
makara_add_test(NAME tst_smoke SOURCES unit/tst_smoke.cpp LABELS unit LIBS makara_core)
makara_add_test(NAME tst_temp_data_dir SOURCES unit/tst_temp_data_dir.cpp LABELS unit)
makara_add_test(NAME tst_log_capture SOURCES unit/tst_log_capture.cpp LABELS unit)

# AppInfo: name and version come from one place (CMake project(VERSION)).
makara_add_test(NAME tst_app_info
    SOURCES unit/tst_app_info.cpp
    LABELS unit
    LIBS makara_app_info
    DEFINES MAKARA_EXPECTED_VERSION="${PROJECT_VERSION}"
)

# ---------------------------------------------------------------------------------------------------- integration
# Main window + Theme singleton, loaded from the statically linked Makara QML module.
foreach(test_name IN ITEMS tst_main_window tst_theme_tokens)
    makara_add_test(NAME ${test_name}
        SOURCES integration/${test_name}.cpp
        LABELS integration
        LIBS makara_qmlplugin makara_qml Qt6::Gui Qt6::Qml Qt6::Quick
        DEFINES MAKARA_TOKENS_CSS="${PROJECT_SOURCE_DIR}/docs/design/tokens.css"
    )
endforeach()

# tools/make_fixtures.sh output: stream layout, broken/empty/text files, CP1254, idempotence and determinism.
makara_add_test(NAME tst_media_fixtures
    SOURCES integration/tst_media_fixtures.cpp
    LABELS integration
    FIXTURES fixtures_media
    DEFINES MAKARA_MAKE_FIXTURES_SCRIPT="${PROJECT_SOURCE_DIR}/tools/make_fixtures.sh"
)

# QA (T-001): scrim gradient stops, shadow blur, font fallbacks/weights (composite Theme tokens).
makara_add_test(NAME tst_theme_scrims
    SOURCES integration/tst_theme_scrims.cpp
    LABELS integration
    LIBS makara_qmlplugin Qt6::Gui Qt6::Qml Qt6::Quick
)

# QA (T-001): presets, target layering, main.cpp order, LICENSE / THIRD_PARTY / .gitignore / SPDX (static checks).
makara_add_test(NAME tst_project_config
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_project_config.py"
        "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}"
    LABELS integration
)

# QA (T-001): tools/lint.sh fails on deliberate format / qmllint / SPDX errors, tools/format.sh fixes formatting
# (scratch copy).
makara_add_test(NAME tst_lint_tools
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_lint_tools.sh" "${PROJECT_SOURCE_DIR}"
    LABELS integration
    TIMEOUT 600
)

# ---------------------------------------------------------------------------------------------------- qml
makara_add_qml_test(NAME tst_Theme QML_FILE qml/tst_Theme.qml)

# ---------------------------------------------------------------------------------------------------- T-003 (i18n)
# Test-only translation catalogs (tests/fixtures/i18n): an ID that exists only in English proves the TR -> EN fallback.
set(MAKARA_TEST_I18N_DIR "${CMAKE_CURRENT_BINARY_DIR}/i18n_fixture")
qt_add_lrelease(
    TS_FILES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/i18n/makara_en.ts" "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/i18n/makara_tr.ts"
    QM_OUTPUT_DIRECTORY "${MAKARA_TEST_I18N_DIR}"
    LRELEASE_TARGET tst_i18n_fixture_qm
    NO_GLOBAL_TARGET
)

makara_add_test(NAME tst_language_manager
    SOURCES unit/tst_language_manager.cpp
    LABELS unit
    LIBS makara_qml Qt6::Qml
    DEFINES
        MAKARA_TEST_I18N_DIR="${MAKARA_TEST_I18N_DIR}"
        MAKARA_EN_TS="${PROJECT_SOURCE_DIR}/i18n/makara_en.ts"
        MAKARA_TR_TS="${PROJECT_SOURCE_DIR}/i18n/makara_tr.ts"
)
add_dependencies(tst_language_manager tst_i18n_fixture_qm)

# QA (T-003): default settings path, persistence, plural forms of every numerus ID, missing Turkish catalog.
makara_add_test(NAME tst_i18n_acceptance
    SOURCES unit/tst_i18n_acceptance.cpp
    LABELS unit
    LIBS makara_qml Qt6::Qml
    DEFINES
        MAKARA_TEST_I18N_DIR="${MAKARA_TEST_I18N_DIR}"
        MAKARA_EN_TS="${PROJECT_SOURCE_DIR}/i18n/makara_en.ts"
        MAKARA_TR_TS="${PROJECT_SOURCE_DIR}/i18n/makara_tr.ts"
)
add_dependencies(tst_i18n_acceptance tst_i18n_fixture_qm)

# T-010: Settings > General language choice with a German system locale (main() sets LANG=de_DE.UTF-8 itself).
makara_add_test(NAME tst_settings_language
    SOURCES unit/tst_settings_language.cpp
    LABELS unit
    LIBS makara_qml Qt6::Qml
    ENV LANG=de_DE.UTF-8
)

makara_add_test(NAME tst_fmt SOURCES unit/tst_fmt.cpp LABELS unit LIBS makara_qml Qt6::Qml)
makara_add_test(NAME tst_command_line SOURCES unit/tst_command_line.cpp LABELS unit LIBS makara_app)

# Translation consistency over the real sources (ADR-008); also run by tools/lint.sh.
makara_add_test(NAME tst_i18n_check
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/i18n_check.py" --root "${PROJECT_SOURCE_DIR}"
    LABELS unit
)

# i18n_import.py (conversion, plurals, idempotence) and i18n_check.py (failure cases) on scratch copies.
makara_add_test(NAME tst_i18n_tools
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/unit/tst_i18n_tools.py" "${PROJECT_SOURCE_DIR}"
    LABELS unit
)

makara_add_qml_test(NAME tst_Retranslate QML_FILE qml/tst_Retranslate.qml)

# ---------------------------------------------------------------------------------------------------- T-004 (player engine)
makara_add_test(NAME tst_hwdec_config SOURCES unit/tst_hwdec_config.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_mpv_engine_mapping SOURCES unit/tst_mpv_engine_mapping.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_fake_player_engine SOURCES unit/tst_fake_player_engine.cpp LABELS unit LIBS makara_test_fakes)

# Real libmpv (MpvController thread, vo=null, ao=null) on the generated media.
makara_add_test(NAME tst_mpv_engine_headless
    SOURCES integration/tst_mpv_engine_headless.cpp
    LABELS integration
    LIBS makara_services
    FIXTURES fixtures_media
)

# QA (T-004): normal EOF vs Error edge cases, unplayable inputs, hwdec fallback, teardown under ASan.
makara_add_test(NAME tst_mpv_engine_qa
    SOURCES integration/tst_mpv_engine_qa.cpp
    LABELS integration
    LIBS makara_services
    FIXTURES fixtures_media
    TIMEOUT 120
)

# QA (T-004): QML VideoSurface (MpvVideoItem) destroyed while playing / during an error end-file (no hang, no crash).
makara_add_test(NAME tst_video_surface_teardown
    SOURCES integration/tst_video_surface_teardown.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml makara_services Qt6::Gui Qt6::Qml Qt6::Quick
    FIXTURES fixtures_media
    TIMEOUT 60
)

# VideoSurface from the Makara QML module (registration, engine property, startup options, hwdec priority).
makara_add_test(NAME tst_video_surface
    SOURCES integration/tst_video_surface.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml makara_services Qt6::Gui Qt6::Qml Qt6::Quick
)

# ---------------------------------------------------------------------------------------------------- T-005 (spike player)
makara_add_test(NAME tst_launch_context SOURCES unit/tst_launch_context.cpp LABELS unit LIBS makara_test_fakes)
makara_add_test(NAME tst_diag_run SOURCES unit/tst_diag_run.cpp LABELS unit LIBS makara_app makara_test_fakes)

# ---------------------------------------------------------------------------------------------------- T-023, T-024 (player page)
makara_add_qml_test(NAME tst_PlayerPage QML_FILE qml/tst_PlayerPage.qml)
makara_add_qml_test(NAME tst_PlayerPanels QML_FILE qml/tst_PlayerPanels.qml)
makara_add_qml_test(NAME tst_StandalonePlayer QML_FILE qml/tst_StandalonePlayer.qml)
makara_add_test(NAME tst_playback_errors
    SOURCES integration/tst_playback_errors.cpp
    LABELS integration
    LIBS makara_services
    FIXTURES fixtures_media
    TIMEOUT 60
)

# ---------------------------------------------------------------------------------------------------- T-022 (player rules)
makara_add_test(NAME tst_ab_loop_state SOURCES unit/tst_ab_loop_state.cpp LABELS unit LIBS makara_core)
# makara_qml: the embedded translations (":/i18n").
makara_add_test(NAME tst_player_controller
    SOURCES unit/tst_player_controller.cpp
    LABELS unit
    LIBS makara_test_fakes makara_qml Qt6::Qml
)
makara_add_test(NAME tst_ab_loop_mpv
    SOURCES integration/tst_ab_loop_mpv.cpp
    LABELS integration
    LIBS makara_services
    FIXTURES fixtures_media
    TIMEOUT 60
)

# ---------------------------------------------------------------------------------------------------- T-025 (external subtitles)
makara_add_test(NAME tst_subtitle_encoding SOURCES unit/tst_subtitle_encoding.cpp LABELS unit LIBS makara_core)
makara_add_test(NAME tst_external_subtitles
    SOURCES integration/tst_external_subtitles.cpp
    LABELS integration
    LIBS makara_services makara_test_fakes
    FIXTURES fixtures_media
    TIMEOUT 90
)

# ---------------------------------------------------------------------------------------------------- T-026 (progress)
makara_add_test(NAME tst_progress_policy SOURCES unit/tst_progress_policy.cpp LABELS unit LIBS makara_core)
makara_add_test(NAME tst_playback_session
    SOURCES unit/tst_playback_session.cpp
    LABELS unit
    LIBS makara_app makara_test_fakes
)
makara_add_test(NAME tst_playback_session_mpv
    SOURCES integration/tst_playback_session_mpv.cpp
    LABELS integration
    LIBS makara_services makara_test_fakes
    FIXTURES fixtures_media
    TIMEOUT 90
)

# --diag-run of the real application in the graphical session (first frame <= 1.5 s on short_5s.mp4).
makara_add_test(NAME tst_diag_run_gpu
    SOURCES integration/tst_diag_run_gpu.cpp
    LABELS gpu
    LIBS Qt6::Gui
    DEFINES MAKARA_EXECUTABLE="$<TARGET_FILE:makara>"
    FIXTURES fixtures_media
    TIMEOUT 60
)
add_dependencies(tst_diag_run_gpu makara)

# A load() before the MpvQt render context is ready waits for it; the player page on a real VideoSurface.
makara_add_test(NAME tst_player_page_gpu
    SOURCES integration/tst_player_page_gpu.cpp
    LABELS gpu
    LIBS makara_qmlplugin makara_qml makara_services Qt6::Gui Qt6::Qml Qt6::Quick
    FIXTURES fixtures_media
    TIMEOUT 60
)

# QA (T-008): Main.qml shell with a command-line file plays in the player; Esc / Alt+Left / mouse back return to Home
# (also from full screen, which must be left).
makara_add_test(NAME tst_shell_player_gpu
    SOURCES integration/tst_shell_player_gpu.cpp
    LABELS gpu
    LIBS makara_qmlplugin makara_qml makara_services Qt6::Gui Qt6::Qml Qt6::Quick
    FIXTURES fixtures_media
    TIMEOUT 90
)

# ---------------------------------------------------------------------------------------------------- T-046 (QML_FOREIGN)
# QML-exposed classes live in makara_services; makara_qml only holds QML_FOREIGN registration structs (ADR-010
# update). makara_services must never depend on the QML module, or services could not use each other without a cycle.
get_target_property(makara_services_links makara_services LINK_LIBRARIES)
foreach(qml_target IN ITEMS makara_qml makara_qmlplugin)
    if(qml_target IN_LIST makara_services_links)
        message(FATAL_ERROR "makara_services must not link ${qml_target} (ADR-010: QML_FOREIGN registration pattern)")
    endif()
endforeach()
makara_add_test(NAME tst_services_layering SOURCES unit/tst_services_layering.cpp LABELS unit LIBS makara_services)
# QA (T-046): LanguageManager / Fmt are still QML singletons of the Makara module (QML_FOREIGN registration).
makara_add_test(NAME tst_qml_platform_singletons
    SOURCES integration/tst_qml_platform_singletons.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml Qt6::Qml
)

# ---------------------------------------------------------------------------------------------------- gpu / live
# Excluded from the default run (ctest --preset dev = -LE "gpu|live"); run by hand, e.g.
#   ctest --test-dir build/dev -L gpu --output-on-failure
makara_add_test(NAME tst_gpu_opengl_context SOURCES integration/tst_gpu_opengl_context.cpp LABELS gpu LIBS Qt6::Gui)
makara_add_test(NAME tst_live_example SOURCES integration/tst_live_example.cpp LABELS live)

# ---------------------------------------------------------------------------------------------------- QA (T-002)
# QML test hook: TestAppContext current/engine/profile lifecycle.
makara_add_test(NAME tst_test_app_context
    SOURCES unit/tst_test_app_context.cpp
    LABELS unit
    LIBS makara_qml_test_support Qt6::Qml
)

# run_isolated.sh: per-run temporary profile, cleanup on success/failure/SIGTERM, exit status, KEEP flag.
makara_add_test(NAME tst_run_isolated
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_run_isolated.sh" "${PROJECT_SOURCE_DIR}"
    LABELS integration
)

# CTest registry follows the makara_add_test() contract; bad helper calls fail at configure time.
makara_add_test(NAME tst_test_registry
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_test_registry.py"
        "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}"
    LABELS integration
    TIMEOUT 600
)

# ---------------------------------------------------------------------------------------------------- T-006 (database)
# Test-only migrations (0002_test.sql, 0002_broken.sql) are copied next to the shipped ones by tst_database.
set(MAKARA_TEST_MIGRATIONS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/migrations")
makara_add_test(NAME tst_sql_script SOURCES unit/tst_sql_script.cpp LABELS unit LIBS makara_data)
makara_add_test(NAME tst_app_paths SOURCES unit/tst_app_paths.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_database
    SOURCES integration/tst_database.cpp
    LABELS integration
    LIBS makara_data
    DEFINES MAKARA_TEST_MIGRATIONS_DIR="${MAKARA_TEST_MIGRATIONS_DIR}"
)
makara_add_test(NAME tst_repositories SOURCES integration/tst_repositories.cpp LABELS integration LIBS makara_data)
# QA (T-006): independent acceptance checks (migration rollback, schema too new, cascades, NFR-08, direct run).
makara_add_test(NAME tst_database_qa
    SOURCES integration/tst_database_qa.cpp
    LABELS integration
    LIBS makara_services
    DEFINES MAKARA_TEST_MIGRATIONS_DIR="${MAKARA_TEST_MIGRATIONS_DIR}"
)
makara_add_test(NAME tst_database_perf SOURCES integration/tst_database_perf.cpp LABELS perf LIBS makara_data)
# The tests build records with partial designated initialisers (the omitted members keep their defaults on purpose);
# GCC's -Wextra would flag every one of them.
foreach(test_name IN ITEMS tst_database tst_repositories tst_database_qa)
    target_compile_options(${test_name} PRIVATE -Wno-missing-field-initializers)
endforeach()

# Review T-002: a test executable started directly sandboxes itself (support/DirectRunIsolation.cpp).
makara_add_test(NAME tst_direct_run_isolation
    SOURCES integration/tst_direct_run_isolation.cpp
    LABELS integration
    DEFINES MAKARA_SMOKE_EXECUTABLE="$<TARGET_FILE:tst_smoke>"
)
add_dependencies(tst_direct_run_isolation tst_smoke)

# ---------------------------------------------------------------------------------------------------- T-007 (volumes)
target_sources(makara_test_fakes PRIVATE support/FakeVolumeSource.cpp support/FakeVolumeSource.h)
makara_add_test(NAME tst_mountinfo_parser
    SOURCES unit/tst_mountinfo_parser.cpp
    LABELS unit
    LIBS makara_core
    DEFINES MAKARA_MOUNTINFO_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mountinfo"
)
makara_add_test(NAME tst_fake_volume_source SOURCES unit/tst_fake_volume_source.cpp LABELS unit LIBS makara_test_fakes)
# makara_qml: the embedded translations (":/i18n") for the "system_disk" name.
makara_add_test(NAME tst_folder_locator
    SOURCES unit/tst_folder_locator.cpp
    LABELS unit
    LIBS makara_test_fakes makara_qml Qt6::Qml
)
makara_add_test(NAME tst_linux_volume_source_refresh
    SOURCES unit/tst_linux_volume_source_refresh.cpp
    LABELS unit
    LIBS makara_services
)
# Real /proc/self/mountinfo + libudev; skips where "/" is not a block device (containers). The POLLPRI case runs
# itself again in a private user + mount namespace (unshare -rm) and skips where those are not allowed.
makara_add_test(NAME tst_linux_volume_source
    SOURCES integration/tst_linux_volume_source.cpp
    LABELS integration
    LIBS makara_services
    DEFINES MAKARA_SOURCE_DIR="${PROJECT_SOURCE_DIR}" MAKARA_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)
# QA (T-007): extra US-033 rule checks and a read-only comparison of the real volume list with lsblk.
makara_add_test(NAME tst_folder_locator_qa
    SOURCES unit/tst_folder_locator_qa.cpp
    LABELS unit
    LIBS makara_test_fakes makara_qml Qt6::Qml
)
makara_add_test(NAME tst_linux_volume_source_qa
    SOURCES integration/tst_linux_volume_source_qa.cpp
    LABELS integration
    LIBS makara_services
)

# ---------------------------------------------------------------------------------------------------- T-008 (app shell)
makara_add_test(NAME tst_router SOURCES unit/tst_router.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_window_geometry SOURCES unit/tst_window_geometry.cpp LABELS unit LIBS makara_services)
target_compile_options(tst_window_geometry PRIVATE -Wno-missing-field-initializers)
makara_add_qml_test(NAME tst_Components QML_FILE qml/tst_Components.qml)
makara_add_qml_test(NAME tst_Router QML_FILE qml/tst_Router.qml)
makara_add_qml_test(NAME tst_WindowGeometry QML_FILE qml/tst_WindowGeometry.qml)
# QA (T-008): shell acceptance (a11y names, Tab chain + focus ring on every page, 1024x640 fit TR/EN, elide, Esc in
# dialogs, mouse back button, toast hover restart).
makara_add_qml_test(NAME tst_ShellQa QML_FILE qml/tst_ShellQa.qml)

# ---------------------------------------------------------------------------------------------------- T-009 (folders)
makara_add_test(NAME tst_folder_service
    SOURCES integration/tst_folder_service.cpp
    LABELS integration
    LIBS makara_test_fakes
)
target_compile_options(tst_folder_service PRIVATE -Wno-missing-field-initializers)
makara_add_test(NAME tst_app_context
    SOURCES integration/tst_app_context.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml makara_app Qt6::Gui Qt6::Qml Qt6::Quick
)
makara_add_qml_test(NAME tst_LibrarySection QML_FILE qml/tst_LibrarySection.qml)
# QA (T-009): offline folders keep every record, prompt state change, remount chains, duplicate edge cases, NFR-08
# (read-only archive, metadata unchanged), subtitle copies of other folders kept, restart with a moved disk.
makara_add_test(NAME tst_folder_service_qa
    SOURCES integration/tst_folder_service_qa.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
    DEFINES MAKARA_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)
target_compile_options(tst_folder_service_qa PRIVATE -Wno-missing-field-initializers)
# QA (T-009): Library section in the shell at 1024x640: Tab order + scroll into view, keyboard activation, a11y names,
# long name / label / path, Turkish and English texts of every state.
makara_add_qml_test(NAME tst_LibrarySectionQa QML_FILE qml/tst_LibrarySectionQa.qml)

# ---------------------------------------------------------------------------------------------------- T-010 (settings)
makara_add_qml_test(NAME tst_SettingsLanguage QML_FILE qml/tst_SettingsLanguage.qml)

# QA (T-010): settings in the shell at 1024x640: back navigation after section switches, language switch follows Library
# rows / open dialog / Fmt / toast with page, focus and scroll kept, nothing cut off in TR and EN, language rows by keyboard.
makara_add_qml_test(NAME tst_SettingsQa QML_FILE qml/tst_SettingsQa.qml)
# QA (T-010): "system" choice re-resolved from the system locale on every start; stored choice wins; Fmt follows.
makara_add_test(NAME tst_settings_language_qa
    SOURCES unit/tst_settings_language_qa.cpp
    LABELS unit
    LIBS makara_qml Qt6::Qml
)

# ---------------------------------------------------------------------------------------------------- T-011 (name parser)
makara_add_test(NAME tst_text_normalize SOURCES unit/tst_text_normalize.cpp LABELS unit LIBS makara_core)
makara_add_test(NAME tst_media_name_parser SOURCES unit/tst_media_name_parser.cpp LABELS unit LIBS makara_core)
makara_add_test(NAME tst_media_name_parser_perf SOURCES unit/tst_media_name_parser_perf.cpp LABELS perf LIBS makara_core)
makara_add_test(NAME tst_media_name_parser_qa SOURCES unit/tst_media_name_parser_qa.cpp LABELS unit LIBS makara_core)
# QA (T-051): a parenthesised year after a quality tag (edge cases, group key, reentrancy).
makara_add_test(NAME tst_parser_folder_year_qa SOURCES unit/tst_parser_folder_year_qa.cpp LABELS unit LIBS makara_core)

# ---------------------------------------------------------------------------------------------------- T-012 (scan)
makara_add_test(NAME tst_file_walker SOURCES integration/tst_file_walker.cpp LABELS integration LIBS makara_services)
makara_add_test(NAME tst_scan_service
    SOURCES integration/tst_scan_service.cpp
    LABELS integration
    LIBS makara_test_fakes
)
makara_add_test(NAME tst_scan_perf SOURCES integration/tst_scan_perf.cpp LABELS perf LIBS makara_test_fakes)
foreach(test_name IN ITEMS tst_scan_service tst_scan_perf)
    target_compile_options(${test_name} PRIVATE -Wno-missing-field-initializers)
endforeach()
# QA (T-012): independent acceptance checks (unplug / shutdown mid-scan, deleted / renamed files, NFR-08 with ctime,
# unreadable folders, long / Unicode / non UTF-8 names, link loops, repeated requests, v1 -> v2 migration with data).
makara_add_test(NAME tst_scan_service_qa
    SOURCES integration/tst_scan_service_qa.cpp
    LABELS integration
    LIBS makara_test_fakes
)
target_compile_options(tst_scan_service_qa PRIVATE -Wno-missing-field-initializers)

# ---------------------------------------------------------------------------------------------------- network (T-013)
makara_add_test(NAME tst_redact SOURCES unit/tst_redact.cpp LABELS unit LIBS makara_core)

# ---------------------------------------------------------------------------------------------------- T-047 (start-up error)
# errorMessageId(ErrorCode): every code mapped, every ID translated in both catalogs.
makara_add_test(NAME tst_error_messages
    SOURCES unit/tst_error_messages.cpp
    LABELS unit
    LIBS makara_core
    DEFINES MAKARA_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
# Damaged database / uncreatable data directory / newer database: window texts (TR/EN), focus, keys, exit code 1,
# the makara.db line; the real executable with and without a video argument and with --diag-run.
makara_add_test(NAME tst_startup_error
    SOURCES integration/tst_startup_error.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml makara_app Qt6::Gui Qt6::Qml Qt6::Quick
    DEFINES MAKARA_EXECUTABLE="$<TARGET_FILE:makara>"
    TIMEOUT 120
)
add_dependencies(tst_startup_error makara)
# QA: saved language preference, unreadable / directory / truncated database, uncreatable sub directory, a newer
# rollback-journal database left byte-for-byte unchanged, no secret on stderr of the real executable.
makara_add_test(NAME tst_startup_error_qa
    SOURCES integration/tst_startup_error_qa.cpp
    LABELS integration
    LIBS makara_qmlplugin makara_qml makara_app Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Sql
    DEFINES MAKARA_EXECUTABLE="$<TARGET_FILE:makara>"
    TIMEOUT 120
)
add_dependencies(tst_startup_error_qa makara)
makara_add_test(NAME tst_rate_limiter SOURCES unit/tst_rate_limiter.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_tmdb_json
    SOURCES unit/tst_tmdb_json.cpp
    LABELS unit
    LIBS makara_services
    DEFINES MAKARA_TMDB_FIXTURES_DIR="${MAKARA_TMDB_FIXTURES_DIR}"
)
foreach(test_name IN ITEMS tst_http_client tst_tmdb_client)
    makara_add_test(NAME ${test_name}
        SOURCES integration/${test_name}.cpp
        LABELS integration
        LIBS makara_services makara_test_servers
    )
endforeach()
makara_add_test(NAME tst_fake_services
    SOURCES integration/tst_fake_services.cpp
    LABELS integration
    LIBS Qt6::Network
    DEFINES MAKARA_FAKE_SERVICES="$<TARGET_FILE:fake_services>"
)
add_dependencies(tst_fake_services fake_services)
# QA (T-013): scripted raw HTTP server (support/ScriptedHttpServer.h) + FakeTmdbServer + fake_services.
makara_add_test(NAME tst_tmdb_client_qa
    SOURCES integration/tst_tmdb_client_qa.cpp support/ScriptedHttpServer.h
    LABELS integration
    LIBS makara_services makara_test_servers
    DEFINES MAKARA_FAKE_SERVICES="$<TARGET_FILE:fake_services>"
)
add_dependencies(tst_tmdb_client_qa fake_services)
target_compile_options(tst_tmdb_client_qa PRIVATE -Wno-missing-field-initializers)
# QA (T-013): HttpClient against a scripted raw QTcpServer (support/ScriptedHttpServer.h); needs no Qt HttpServer.
makara_add_test(NAME tst_http_client_qa
    SOURCES integration/tst_http_client_qa.cpp support/ScriptedHttpServer.h
    LABELS integration
    LIBS makara_services Qt6::Network
)
target_compile_options(tst_http_client_qa PRIVATE -Wno-missing-field-initializers)
# Real TMDB (needs MAKARA_TMDB_API_KEY; skipped without it). Never in the default run.
makara_add_test(NAME tst_tmdb_live SOURCES integration/tst_tmdb_live.cpp LABELS live LIBS makara_services)

# ---------------------------------------------------------------------------------------------------- T-014 (TMDB key)
# Secrets never touch the real keychain in tests (no D-Bus session): InMemorySecretStore / FileSecretStore only.
makara_add_test(NAME tst_tmdb_key_provider SOURCES unit/tst_tmdb_key_provider.cpp LABELS unit LIBS makara_test_fakes)
makara_add_test(NAME tst_secret_store SOURCES integration/tst_secret_store.cpp LABELS integration LIBS makara_test_fakes)
makara_add_test(NAME tst_tmdb_key_settings
    SOURCES integration/tst_tmdb_key_settings.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers
)
makara_add_qml_test(NAME tst_TmdbSection QML_FILE qml/tst_TmdbSection.qml)
# QA (T-014): secret store edge cases (modes, bad files, symlinks, atomicity, concurrency, fallback) and key provider /
# settings view-model races, timeouts and secrecy; Settings > TMDB in the shell (races, language, page changes).
makara_add_test(NAME tst_secret_store_qa SOURCES integration/tst_secret_store_qa.cpp LABELS integration
    LIBS makara_test_fakes)
makara_add_test(NAME tst_tmdb_key_settings_qa
    SOURCES integration/tst_tmdb_key_settings_qa.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers
)
makara_add_qml_test(NAME tst_TmdbSectionQa QML_FILE qml/tst_TmdbSectionQa.qml)

# ---------------------------------------------------------------------------------------------------- T-015 (matching)
makara_add_test(NAME tst_tmdb_matcher
    SOURCES unit/tst_tmdb_matcher.cpp
    LABELS unit
    LIBS makara_core
    DEFINES MAKARA_TMDB_FIXTURES_DIR="${MAKARA_TMDB_FIXTURES_DIR}"
)
# MatchService + ImageCache against the fake TMDB server: US-003 examples end to end (scan -> match), language and
# poster rules, pending on network / key problems and the retry triggers, 429, offline restart, second scan.
makara_add_test(NAME tst_match_service
    SOURCES integration/tst_match_service.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers
)
target_compile_options(tst_match_service PRIVATE -Wno-missing-field-initializers)
# T-031: another interface language fetches the details again (AppContext + LanguageManager + fake TMDB server); 2,000
# movies with MatchService alone and canned answers.
makara_add_test(NAME tst_metadata_refresh
    SOURCES integration/tst_metadata_refresh.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers makara_app
)
target_compile_options(tst_metadata_refresh PRIVATE -Wno-missing-field-initializers)
# QA (T-015): strict AC 3 row ("Dizi Adı"), title fallback chain, unsafe image paths, image host failures, NFR-08
# tree snapshot, secrets in logs, extras, queued runs; fake TMDB server with extra fixtures + scripted image host.
makara_add_test(NAME tst_match_service_qa
    SOURCES integration/tst_match_service_qa.cpp support/ScriptedHttpServer.h
    LABELS integration
    LIBS makara_test_fakes makara_test_servers
)
target_compile_options(tst_match_service_qa PRIVATE -Wno-missing-field-initializers)

# ---------------------------------------------------------------------------------------------------- T-016 (Home)
# LibraryQueries "Recently added" + "Play" rules, RecentShelfModel updates, HomeViewModel modes / hero / navigation,
# scan -> match -> poster end to end against the fake TMDB server.
makara_add_test(NAME tst_library_home
    SOURCES integration/tst_library_home.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers makara_app
)
target_compile_options(tst_library_home PRIVATE -Wno-missing-field-initializers)
# Home opening on a 2,000-item / 5,000-file library (AppContext + HomePage.qml until the shelf is filled) <= 2 s.
makara_add_test(NAME tst_home_perf
    SOURCES integration/tst_home_perf.cpp
    LABELS perf
    LIBS makara_test_fakes makara_qmlplugin makara_qml makara_app Qt6::Gui Qt6::Qml Qt6::Quick
)
target_compile_options(tst_home_perf PRIVATE -Wno-missing-field-initializers)
# T-017: LibraryQueries grids / details, GridModel sorts and in-place reloads, SeriesDetailModel + EpisodeListModel,
# MovieDetailModel, `available` following folder state changes, pending files joining matched items, v4 indexes.
makara_add_test(NAME tst_library_queries
    SOURCES integration/tst_library_queries.cpp
    LABELS integration
    LIBS makara_test_fakes makara_services
)
target_compile_options(tst_library_queries PRIVATE -Wno-missing-field-initializers)
# QA (T-017): Turkish collation + LanguageManager switch, exclusions on grids and shelf, pending join boundaries,
# specials after season 10, episodes on disk only, `available` runs, persistent indexes over reloads, v1/v2/v3 -> v4.
makara_add_test(NAME tst_library_queries_qa
    SOURCES integration/tst_library_queries_qa.cpp
    LABELS integration
    LIBS makara_test_fakes makara_services
)
target_compile_options(tst_library_queries_qa PRIVATE -Wno-missing-field-initializers)
# 2,000 items / 5,000 files: movie grid first fill <= 1 s, Home's shelves <= 2 s, grid sort change <= 300 ms.
makara_add_test(NAME tst_library_perf
    SOURCES integration/tst_library_perf.cpp
    LABELS perf
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_library_perf PRIVATE -Wno-missing-field-initializers)
# Home in the shell at 1024 x 640: setup screen, add errors as toasts, preparing, hero, "Recently added", TR / EN fit.
makara_add_qml_test(NAME tst_HomePage QML_FILE qml/tst_HomePage.qml)
# QA (T-016): archive never written, main-thread reloads, pending hero "Play", unreachable folder, nothing displayable.
makara_add_test(NAME tst_library_home_qa
    SOURCES integration/tst_library_home_qa.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers makara_app
)
target_compile_options(tst_library_home_qa PRIVATE -Wno-missing-field-initializers)
# QA (T-016): preparing page fit TR / EN, rescan keeps Home, pending posters, accessible names, toast language.
makara_add_qml_test(NAME tst_HomeQa QML_FILE qml/tst_HomeQa.qml)

# ---------------------------------------------------------------------------------------------------- T-018 (shelves)
# Reduce-motion preference (portal values), in-place list updates (GridModel / RecentShelfModel), Poster / ContinueCard
# states, Shelf arrows / wheel / keyboard / sizes, ContextMenu.
makara_add_test(NAME tst_motion_preference SOURCES unit/tst_motion_preference.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_in_place_list_model SOURCES unit/tst_in_place_list_model.cpp LABELS unit
                LIBS makara_services)
makara_add_qml_test(NAME tst_Poster QML_FILE qml/tst_Poster.qml)
makara_add_qml_test(NAME tst_Shelf QML_FILE qml/tst_Shelf.qml)
# QA (T-018): random in-place edit rounds, Poster / ContinueCard edge cases, Shelf focus / wheel / empty / fit.
makara_add_test(NAME tst_in_place_list_model_qa SOURCES unit/tst_in_place_list_model_qa.cpp LABELS unit
                LIBS makara_services)
makara_add_qml_test(NAME tst_PosterQa QML_FILE qml/tst_PosterQa.qml)
makara_add_qml_test(NAME tst_ShelfQa QML_FILE qml/tst_ShelfQa.qml)

# ---------------------------------------------------------------------------------------------------- T-019 (grids)
# BrowseViewModel: queued first fill once per session, sort kept per page, filled grids follow the library, open().
makara_add_test(NAME tst_browse_view_model
    SOURCES integration/tst_browse_view_model.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_browse_view_model PRIVATE -Wno-missing-field-initializers)
# Movies / TV Shows grids in the shell: counts, sort menu (mouse / keyboard, remembered), columns and 2:3 at 1024 and
# 1920, watched / progress / offline / pending posters, skeleton, empty states, keyboard navigation, Back keeps the
# position, a tab change starts at the top, TR / EN fit.
makara_add_qml_test(NAME tst_BrowsePage QML_FILE qml/tst_BrowsePage.qml)
# 2,000 movies: Router.openBrowse -> grid filled and drawn <= 1 s; scrolling through the whole grid (delegate reuse).
makara_add_qml_test(NAME tst_BrowsePerf QML_FILE qml/tst_BrowsePerf.qml LABELS perf TIMEOUT 300)
# T-019 QA: columns vs the prototype CSS grid at six widths, resize, in-place reload keeps position / focus, empty <->
# filled, sort resets and survives Back, sort menu keyboard, Esc / Shift+Tab, accessible names, delegate reuse, offline
# series, fit at 1024 x 640 in TR / EN.
makara_add_qml_test(NAME tst_BrowsePageQa QML_FILE qml/tst_BrowsePageQa.qml)
# T-040: genre shelves (3 items at least, 8 x 20, order), their models over refreshes, the genre grid.
makara_add_test(NAME tst_genre_shelves
    SOURCES integration/tst_genre_shelves.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_genre_shelves PRIVATE -Wno-missing-field-initializers)
makara_add_qml_test(NAME tst_GenreShelves QML_FILE qml/tst_GenreShelves.qml)
# T-041: folding, original titles, the search of BrowseViewModel; the field, results and Esc in the shell.
makara_add_test(NAME tst_library_search
    SOURCES integration/tst_library_search.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_library_search PRIVATE -Wno-missing-field-initializers)
makara_add_qml_test(NAME tst_Search QML_FILE qml/tst_Search.qml)
# T-042: files gone from a connected disk are marked missing, come back, and are cleaned from Settings > Library.
makara_add_test(NAME tst_missing_files
    SOURCES integration/tst_missing_files.cpp
    LABELS integration
    LIBS makara_test_fakes makara_services
)
target_compile_options(tst_missing_files PRIVATE -Wno-missing-field-initializers)
makara_add_qml_test(NAME tst_MissingCleanup QML_FILE qml/tst_MissingCleanup.qml)
# T-020: movie details in the shell: facts, resume / start over / play, menu, offline, long titles, Back.
makara_add_qml_test(NAME tst_MovieDetailPage QML_FILE qml/tst_MovieDetailPage.qml)
# T-021: series details: next episode, rows, season selector, resume choice, menus, keyboard, offline, long texts.
makara_add_qml_test(NAME tst_SeriesDetailPage QML_FILE qml/tst_SeriesDetailPage.qml)
# T-027: marks set by hand: files, movies, seasons; the menus on the pages, shelf and grid badges.
makara_add_test(NAME tst_watch_state_service
    SOURCES integration/tst_watch_state_service.cpp
    LABELS integration
    LIBS makara_test_fakes makara_services
)
makara_add_qml_test(NAME tst_WatchedMarks QML_FILE qml/tst_WatchedMarks.qml)
# T-028: "Continue watching": the query, the shelf, its menu and the featured item.
makara_add_test(NAME tst_continue_watching
    SOURCES integration/tst_continue_watching.cpp
    LABELS integration
    LIBS makara_test_fakes makara_services
)
makara_add_qml_test(NAME tst_ContinueShelf QML_FILE qml/tst_ContinueShelf.qml)
# T-029: the Unmatched page: rows, reasons, extras, playing without a match, offline, badge, keyboard.
makara_add_test(NAME tst_unmatched_model
    SOURCES integration/tst_unmatched_model.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_unmatched_model PRIVATE -Wno-missing-field-initializers)
makara_add_qml_test(NAME tst_UnmatchedPage QML_FILE qml/tst_UnmatchedPage.qml)
# T-030: the "Fix match" dialog: form, search states, apply to a movie and a series group, cancel, keyboard, fit.
makara_add_qml_test(NAME tst_FixMatchDialog QML_FILE qml/tst_FixMatchDialog.qml)
# T-032: disks that are not connected or share their ID: Home's strips, veil and badges on every browsing surface.
makara_add_qml_test(NAME tst_OfflinePresentation QML_FILE qml/tst_OfflinePresentation.qml)
# T-033: "Play" of a file whose disk is not connected or that is gone: the gate, its two dialogs in the shell.
makara_add_test(NAME tst_play_gate
    SOURCES integration/tst_play_gate.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
makara_add_qml_test(NAME tst_InsertDiskDialog QML_FILE qml/tst_InsertDiskDialog.qml)
# T-034: a disk that comes back is scanned (same or another path, after a restart), no TMDB requests for known items.
makara_add_test(NAME tst_remount_scan
    SOURCES integration/tst_remount_scan.cpp
    LABELS integration
    LIBS makara_test_fakes makara_test_servers makara_app
)
# T-034: the disk goes away during playback: position and tracks stored, the dialog, "Resume" when it is back.
makara_add_test(NAME tst_disk_loss
    SOURCES integration/tst_disk_loss.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
makara_add_qml_test(NAME tst_DiskLostDialog QML_FILE qml/tst_DiskLostDialog.qml)
# T-043: the next episode after a countdown; the "Up next" card and the setting.
makara_add_test(NAME tst_next_episode
    SOURCES integration/tst_next_episode.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
makara_add_qml_test(NAME tst_NextEpisodeCard QML_FILE qml/tst_NextEpisodeCard.qml)
# T-044: videos from outside the library: what is remembered, library files, Ctrl+O and dropped files.
makara_add_test(NAME tst_external_file
    SOURCES integration/tst_external_file.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
makara_add_qml_test(NAME tst_OpenFile QML_FILE qml/tst_OpenFile.qml)
# T-045: cmake --install into an empty prefix, desktop-file-validate.
makara_add_test(NAME tst_install
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_install.sh" "${CMAKE_BINARY_DIR}" "${CMAKE_COMMAND}"
    LABELS integration
)
set_tests_properties(tst_install PROPERTIES SKIP_RETURN_CODE 77)
# T-035: Settings > About: the component list of THIRD_PARTY.md, TMDB's logo and sentence, version, licence, fit.
makara_add_test(NAME tst_about_info SOURCES unit/tst_about_info.cpp LABELS unit LIBS makara_services)
target_compile_definitions(tst_about_info PRIVATE MAKARA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
makara_add_qml_test(NAME tst_AboutSection QML_FILE qml/tst_AboutSection.qml)
# T-037: OpenSubtitles file hash; API client against the fake server.
makara_add_test(NAME tst_os_hash SOURCES unit/tst_os_hash.cpp LABELS unit LIBS makara_core Qt6::Concurrent)
makara_add_test(NAME tst_opensubtitles_client
    SOURCES integration/tst_opensubtitles_client.cpp
    LABELS integration
    LIBS makara_services makara_test_servers makara_test_fakes makara_app_info
)
# T-038: the stored OpenSubtitles account and the subtitle language order; Settings > Subtitles.
makara_add_test(NAME tst_opensubtitles_account
    SOURCES integration/tst_opensubtitles_account.cpp
    LABELS integration
    LIBS makara_services makara_test_servers makara_test_fakes
)
makara_add_qml_test(NAME tst_SubtitlesSection QML_FILE qml/tst_SubtitlesSection.qml)
# T-039: subtitles from OpenSubtitles in the player.
makara_add_test(NAME tst_subtitle_result_sort SOURCES unit/tst_subtitle_result_sort.cpp LABELS unit LIBS makara_services)
makara_add_test(NAME tst_online_subtitle_service
    SOURCES integration/tst_online_subtitle_service.cpp
    LABELS integration
    LIBS makara_services makara_test_servers makara_test_fakes
)
makara_add_qml_test(NAME tst_OnlineSubtitlePanel QML_FILE qml/tst_OnlineSubtitlePanel.qml)
# T-036: every screen, state and dialog in Turkish and English at 1024 x 640: nothing cut off, every text switches.
makara_add_qml_test(NAME tst_LayoutAudit QML_FILE qml/tst_LayoutAudit.qml)
# T-019 QA: scan / match signals reload in place, sort kept over reloads, open() follows the sorted row, removed folder.
makara_add_test(NAME tst_browse_view_model_qa
    SOURCES integration/tst_browse_view_model_qa.cpp
    LABELS integration
    LIBS makara_test_fakes makara_app
)
target_compile_options(tst_browse_view_model_qa PRIVATE -Wno-missing-field-initializers)
