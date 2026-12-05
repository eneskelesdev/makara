#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Formats C++ (clang-format, .clang-format) and QML (qmlformat, .qmlformat.ini) sources in place.
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/common.sh

CLANG_FORMAT="${CLANG_FORMAT:-clang-format}"
QMLFORMAT="${QMLFORMAT:-$(find_qt_tool qmlformat)}"

mapfile -t cpp < <(cpp_files)
mapfile -t qml < <(qml_files)

if ((${#cpp[@]})); then
    "$CLANG_FORMAT" -i --style=file "${cpp[@]}"
fi
if ((${#qml[@]})); then
    "$QMLFORMAT" -s .qmlformat.ini -i "${qml[@]}"
fi
echo "Formatted ${#cpp[@]} C++ and ${#qml[@]} QML files."
