# SPDX-License-Identifier: GPL-3.0-or-later
# Minimal test wiring for the project skeleton (T-001). T-002 replaces this with the makara_add_test() helper,
# shared test support code and media fixtures.

set(MAKARA_TEST_ENV
    "QT_QPA_PLATFORM=offscreen"
    "QT_QUICK_BACKEND=software"
)

# AppInfo: name and version come from one place (CMake project(VERSION)).
qt_add_executable(tst_app_info unit/tst_app_info.cpp)
target_link_libraries(tst_app_info PRIVATE makara_app_info Qt6::Core Qt6::Test)
target_compile_definitions(tst_app_info PRIVATE MAKARA_EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tst_app_info COMMAND tst_app_info)
set_tests_properties(tst_app_info PROPERTIES LABELS "unit" ENVIRONMENT "${MAKARA_TEST_ENV}")

# Main window + Theme singleton, loaded from the statically linked Makara QML module.
foreach(test_name IN ITEMS tst_main_window tst_theme_tokens)
    qt_add_executable(${test_name} integration/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE makara_qmlplugin Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test)
    target_compile_definitions(${test_name} PRIVATE
        MAKARA_TOKENS_CSS="${PROJECT_SOURCE_DIR}/docs/design/tokens.css"
    )
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES LABELS "integration" ENVIRONMENT "${MAKARA_TEST_ENV}")
endforeach()

# ---------------------------------------------------------------------------------------------------- QA (T-001)
# Scrim gradient stops, shadow blur, font fallbacks/weights (composite Theme tokens).
qt_add_executable(tst_theme_scrims integration/tst_theme_scrims.cpp)
target_link_libraries(tst_theme_scrims PRIVATE makara_qmlplugin Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Test)
add_test(NAME tst_theme_scrims COMMAND tst_theme_scrims)
set_tests_properties(tst_theme_scrims PROPERTIES LABELS "integration" ENVIRONMENT "${MAKARA_TEST_ENV}")

# Presets, target layering, main.cpp order, LICENSE / THIRD_PARTY / .gitignore / SPDX (static checks).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME tst_project_config
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_project_config.py"
        "${PROJECT_SOURCE_DIR}" "${PROJECT_BINARY_DIR}")
set_tests_properties(tst_project_config PROPERTIES LABELS "integration")

# tools/lint.sh fails on deliberate format / qmllint / SPDX errors, tools/format.sh fixes formatting (scratch copy).
add_test(NAME tst_lint_tools
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/integration/tst_lint_tools.sh" "${PROJECT_SOURCE_DIR}")
set_tests_properties(tst_lint_tools PROPERTIES LABELS "integration" TIMEOUT 600)
