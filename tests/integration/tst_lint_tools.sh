#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# QA (T-001): tools/lint.sh fails on a deliberately mis-formatted C++/QML file and on a qmllint warning,
# tools/format.sh fixes formatting, lint then passes. Runs on a scratch copy of the sources; never touches the repo.
# Usage: tst_lint_tools.sh <source-dir>
set -euo pipefail

src="$(cd "${1:-$(dirname "$0")/../..}" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

fail() {
    echo "FAIL: $*" >&2
    exit 1
}

# Copy without build output and without .git (exercises the find-based file listing; git listing is covered by
# running tools/lint.sh in the real checkout).
tar -C "$src" --exclude=./build --exclude=./.git --exclude=./.claude -cf - . | tar -C "$work" -xf -
cd "$work"
export MAKARA_BUILD_DIR="$work/build/dev"

echo "== baseline: lint passes on pristine sources"
tools/lint.sh >"$work/lint0.log" 2>&1 || {
    cat "$work/lint0.log"
    fail "lint fails on pristine sources"
}

echo "== lint is read-only"
before="$(find src qml tests tools -type f -exec md5sum {} + | sort)"

echo "== deliberate C++ format error"
printf '\nint   badlyFormatted( int x ){return x*2;}\n' >>src/core/CorePlaceholder.cpp
if tools/lint.sh >"$work/lint1.log" 2>&1; then fail "lint passed with a C++ format error"; fi
grep -q 'lint FAILED: .*clang-format' "$work/lint1.log" || fail "clang-format not reported"
tools/format.sh >/dev/null
tools/lint.sh >"$work/lint2.log" 2>&1 || {
    cat "$work/lint2.log"
    fail "lint still fails after format.sh (C++)"
}

echo "== deliberate QML format error"
sed -i 's/^    color: Theme.colorBgBase$/        color:Theme.colorBgBase/' qml/Main.qml
grep -q 'color:Theme.colorBgBase' qml/Main.qml || fail "could not inject QML error (Main.qml changed?)"
cp qml/Main.qml "$work/Main.qml.bad"
if tools/lint.sh >"$work/lint3.log" 2>&1; then fail "lint passed with a QML format error"; fi
grep -q 'lint FAILED: .*qmlformat' "$work/lint3.log" || fail "qmlformat not reported"
cmp -s qml/Main.qml "$work/Main.qml.bad" || fail "lint.sh modified a file"
tools/format.sh >/dev/null
tools/lint.sh >"$work/lint4.log" 2>&1 || {
    cat "$work/lint4.log"
    fail "lint still fails after format.sh (QML)"
}

echo "== format.sh restores the original formatting (idempotent on clean sources)"
after="$(find src qml tests tools -type f -exec md5sum {} + | sort)"
# CorePlaceholder.cpp legitimately differs (the injected function stays, now formatted).
diff <(grep -v CorePlaceholder <<<"$before") <(grep -v CorePlaceholder <<<"$after") || fail "format.sh changed other files"

echo "== qmllint warning fails lint (format cannot fix it)"
sed -i 's/^    color: Theme.colorBgBase$/    color: Theme.colorBgBase\n    opacity: undefinedThing/' qml/Main.qml
tools/format.sh >/dev/null
if tools/lint.sh >"$work/lint5.log" 2>&1; then fail "lint passed with a qmllint warning"; fi
grep -q 'lint FAILED: qmllint' "$work/lint5.log" || {
    cat "$work/lint5.log"
    fail "expected only qmllint to fail"
}

echo "== missing SPDX header fails lint"
sed -i '1d' src/data/SqlScript.cpp
sed -i 's/^    opacity: undefinedThing$//' qml/Main.qml
tools/format.sh >/dev/null
if tools/lint.sh >"$work/lint6.log" 2>&1; then fail "lint passed without SPDX header"; fi
grep -q 'missing SPDX header: src/data/SqlScript.cpp' "$work/lint6.log" || fail "SPDX not reported"

echo "== unknown option is rejected"
set +e
tools/lint.sh --bogus >/dev/null 2>&1
rc=$?
set -e
[[ $rc -ne 0 ]] || fail "unknown option accepted"

echo "PASS"
