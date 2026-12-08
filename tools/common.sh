#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Shared helpers for tools/lint.sh and tools/format.sh. Source it after `cd` to the repository root.

# Locate a Qt host tool (qmlformat, qmllint, ...). Override with e.g. QMLFORMAT=/path/to/qmlformat.
find_qt_tool() {
    local tool="$1" bins
    if command -v "$tool" >/dev/null 2>&1; then
        command -v "$tool"
        return 0
    fi
    for query in "qtpaths6 --query QT_HOST_BINS" "qmake6 -query QT_HOST_BINS"; do
        if bins="$($query 2>/dev/null)" && [[ -x "$bins/$tool" ]]; then
            echo "$bins/$tool"
            return 0
        fi
    done
    if [[ -x "/usr/lib/qt6/bin/$tool" ]]; then
        echo "/usr/lib/qt6/bin/$tool"
        return 0
    fi
    echo "error: $tool not found (install qt6-declarative-dev-tools)" >&2
    return 1
}

# List repository files matching the given globs: tracked + untracked-but-not-ignored when inside git (files deleted in
# the working tree but still in the index are left out), otherwise a filesystem walk that skips build output and docs.
list_files() {
    if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        git ls-files --cached --others --exclude-standard -- "$@" | grep -v '^docs/' | sort -u |
            while IFS= read -r file; do [[ -e "$file" ]] && printf '%s\n' "$file"; done || true
    else
        local args=() first=1
        for pattern in "$@"; do
            [[ $first -eq 1 ]] || args+=(-o)
            args+=(-name "${pattern##*/}")
            first=0
        done
        find . \( -path ./build -o -path ./docs -o -path ./.git \) -prune -o -type f \( "${args[@]}" \) -print |
            sed 's|^\./||' | sort
    fi
}

cpp_files() { list_files '*.cpp' '*.h'; }
qml_files() { list_files '*.qml'; }
