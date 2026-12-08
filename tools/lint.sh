#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Read-only checks; exits non-zero if any check fails. Never modifies files (use tools/format.sh to fix formatting).
#   tools/lint.sh          clang-format check, qmlformat check, qmllint (all_qmllint), SPDX headers, i18n_check
#   tools/lint.sh --tidy   additionally runs clang-tidy (.clang-tidy) using build/dev/compile_commands.json
# Environment: MAKARA_BUILD_DIR (default build/dev; made with the dev preset), CLANG_FORMAT, CLANG_TIDY, QMLFORMAT.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/common.sh

run_tidy=0
for arg in "$@"; do
    case "$arg" in
    --tidy) run_tidy=1 ;;
    -h | --help)
        sed -n '3,6p' "$0"
        exit 0
        ;;
    *)
        echo "unknown option: $arg" >&2
        exit 2
        ;;
    esac
done

BUILD_DIR="${MAKARA_BUILD_DIR:-build/dev}"
CLANG_FORMAT="${CLANG_FORMAT:-clang-format}"
CLANG_TIDY="${CLANG_TIDY:-clang-tidy}"
QMLFORMAT="${QMLFORMAT:-$(find_qt_tool qmlformat)}"

failed=()
section() { printf '\n== %s\n' "$1"; }

mapfile -t cpp < <(cpp_files)
mapfile -t qml < <(qml_files)

section "clang-format (${#cpp[@]} files)"
if ((${#cpp[@]})) && ! "$CLANG_FORMAT" --style=file --dry-run --Werror "${cpp[@]}"; then
    failed+=("clang-format")
else
    echo "ok"
fi

section "qmlformat (${#qml[@]} files)"
qml_bad=0
for file in "${qml[@]}"; do
    if ! diff -u --label "$file" --label "$file (qmlformat)" "$file" <("$QMLFORMAT" -s .qmlformat.ini "$file"); then
        qml_bad=1
    fi
done
if ((qml_bad)); then failed+=("qmlformat"); else echo "ok"; fi

section "SPDX headers"
spdx_bad=0
while IFS= read -r file; do
    if ! head -n 3 "$file" | grep -q 'SPDX-License-Identifier: GPL-3.0-or-later'; then
        echo "missing SPDX header: $file"
        spdx_bad=1
    fi
done < <(list_files '*.cpp' '*.h' '*.qml' '*.sh' '*.py' '*.cmake' 'CMakeLists.txt' '*/CMakeLists.txt')
if ((spdx_bad)); then failed+=("spdx"); else echo "ok"; fi

section "qmllint (all_qmllint)"
if [[ ! -f "$BUILD_DIR/build.ninja" ]]; then
    cmake --preset dev -B "$BUILD_DIR" >/dev/null
fi
if ! cmake --build "$BUILD_DIR" --target all_qmllint; then
    failed+=("qmllint")
fi

if [[ -f tools/i18n_check.py ]]; then
    section "i18n_check"
    if ! python3 tools/i18n_check.py; then
        failed+=("i18n_check")
    fi
fi

if ((run_tidy)); then
    section "clang-tidy (informational; findings do not fail, errors do)"
    if [[ ! -f "$BUILD_DIR/compile_commands.json" ]]; then
        cmake --preset dev -B "$BUILD_DIR" >/dev/null
    fi
    mapfile -t tidy_sources < <(list_files '*.cpp')
    # One clang-tidy process per file, in parallel; xargs exits non-zero if any run reports an error.
    if ((${#tidy_sources[@]})) &&
        ! printf '%s\0' "${tidy_sources[@]}" |
        xargs -0 -n 1 -P "$(nproc)" "$CLANG_TIDY" -p "$BUILD_DIR" --quiet; then
        failed+=("clang-tidy")
    fi
fi

echo
if ((${#failed[@]})); then
    echo "lint FAILED: ${failed[*]}"
    exit 1
fi
echo "lint passed"
