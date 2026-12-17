#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# T-045: `cmake --install` into an empty prefix puts every file where GNOME looks for it; the desktop entry is valid.
#   tst_install.sh <build-dir> <cmake>
set -euo pipefail

build_dir=$1
cmake=$2
prefix=$(mktemp -d "${TMPDIR:-/tmp}/makara-install.XXXXXX")
trap 'rm -rf "$prefix"' EXIT

"$cmake" --install "$build_dir" --prefix "$prefix" >/dev/null

expected="bin/makara
share/applications/makara.desktop
share/doc/makara/LICENSE
share/doc/makara/LICENSE-lucide.txt
share/doc/makara/THIRD_PARTY.md
share/doc/makara/copyright
share/icons/hicolor/scalable/apps/makara.svg"
actual=$(cd "$prefix" && find . -type f -printf '%P\n' | LC_ALL=C sort)
if [[ "$actual" != "$expected" ]]; then
    printf 'FAIL: installed files\n--- expected\n%s\n--- actual\n%s\n' "$expected" "$actual" >&2
    exit 1
fi
[[ -x "$prefix/bin/makara" ]] || { echo "FAIL: bin/makara is not executable" >&2; exit 1; }
if ldd "$prefix/bin/makara" | grep "not found"; then
    echo "FAIL: bin/makara misses libraries" >&2
    exit 1
fi

if ! command -v desktop-file-validate >/dev/null; then
    echo "SKIP: desktop-file-validate not found (package desktop-file-utils)"
    exit 77
fi
output=$(desktop-file-validate "$prefix/share/applications/makara.desktop" 2>&1) || true
if [[ -n "$output" ]]; then
    printf 'FAIL: desktop-file-validate\n%s\n' "$output" >&2
    exit 1
fi
echo "PASS"
