#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# QA (T-002): tests/support/run_isolated.sh gives every test run its own temporary profile (MAKARA_DATA_DIR,
# MAKARA_CONFIG_DIR, XDG_*_HOME, TMPDIR), never the real ~/.local/share/makara or ~/.config/makara, removes it
# afterwards (also on failure and on SIGTERM), propagates the exit status and honours MAKARA_KEEP_TEST_DIRS=1.
# Usage: tst_run_isolated.sh <source-dir>
set -euo pipefail

src="$(cd "${1:-$(dirname "$0")/../..}" && pwd)"
launcher="$src/tests/support/run_isolated.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export TMPDIR="$work" # the launcher creates its directories below $TMPDIR

fail() {
    echo "FAIL: $*" >&2
    exit 1
}

# Probe program: prints the environment it sees and writes a file into each directory.
cat >"$work/probe.sh" <<'EOF'
#!/usr/bin/env bash
set -eu
for v in MAKARA_TEST_ISOLATED MAKARA_TEST_ROOT MAKARA_DATA_DIR MAKARA_CONFIG_DIR XDG_DATA_HOME XDG_CONFIG_HOME \
         XDG_CACHE_HOME XDG_STATE_HOME TMPDIR; do
    printf '%s=%s\n' "$v" "${!v-<unset>}"
done
for d in "$MAKARA_DATA_DIR" "$MAKARA_CONFIG_DIR" "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" \
         "$XDG_STATE_HOME" "$TMPDIR"; do
    [[ -d "$d" && -w "$d" ]] || { echo "not a writable dir: $d" >&2; exit 3; }
    echo probe >"$d/probe.txt"
done
exit "${PROBE_EXIT:-0}"
EOF
chmod +x "$work/probe.sh"

value() { sed -n "s/^$1=//p" "$2"; }

echo "== environment points into one fresh directory per run"
bash "$launcher" tst_probe "$work/probe.sh" >"$work/run1.out"
bash "$launcher" tst_probe "$work/probe.sh" >"$work/run2.out"
root1="$(value MAKARA_TEST_ROOT "$work/run1.out")"
root2="$(value MAKARA_TEST_ROOT "$work/run2.out")"
[[ "$(value MAKARA_TEST_ISOLATED "$work/run1.out")" == 1 ]] || fail "MAKARA_TEST_ISOLATED not 1"
[[ "$root1" == "$work"/makara-tst_probe.* ]] || fail "root not below TMPDIR with test name: $root1"
[[ "$root1" != "$root2" ]] || fail "two runs share the same directory: $root1"
for v in MAKARA_DATA_DIR MAKARA_CONFIG_DIR XDG_DATA_HOME XDG_CONFIG_HOME XDG_CACHE_HOME XDG_STATE_HOME TMPDIR; do
    val="$(value "$v" "$work/run1.out")"
    [[ "$val" == "$root1"/* ]] || fail "$v=$val is not inside $root1"
    [[ "$val" != "$HOME/.local/share"* && "$val" != "$HOME/.config"* ]] || fail "$v points at the real profile"
done
[[ "$(value MAKARA_DATA_DIR "$work/run1.out")" != "$(value MAKARA_CONFIG_DIR "$work/run1.out")" ]] ||
    fail "data and config directories are the same"

echo "== directory is removed after success"
[[ ! -e "$root1" && ! -e "$root2" ]] || fail "test directory left behind"

echo "== exit status is propagated and the directory is removed after failure"
status=0
PROBE_EXIT=7 bash "$launcher" tst_probe "$work/probe.sh" >"$work/run3.out" || status=$?
[[ $status -eq 7 ]] || fail "exit status $status, expected 7"
[[ ! -e "$(value MAKARA_TEST_ROOT "$work/run3.out")" ]] || fail "directory left behind after failure"

echo "== missing program fails (non-zero), directory removed"
status=0
bash "$launcher" tst_probe "$work/does-not-exist" 2>/dev/null || status=$?
[[ $status -ne 0 ]] || fail "missing program reported success"
[[ -z "$(find "$work" -maxdepth 1 -name 'makara-tst_probe.*')" ]] || fail "directory left behind (missing program)"

echo "== usage error"
status=0
bash "$launcher" only-a-name 2>/dev/null || status=$?
[[ $status -eq 2 ]] || fail "usage error exit $status, expected 2"

echo "== MAKARA_KEEP_TEST_DIRS=1 keeps the directory"
MAKARA_KEEP_TEST_DIRS=1 bash "$launcher" tst_probe "$work/probe.sh" >"$work/run4.out" 2>"$work/run4.err"
root4="$(value MAKARA_TEST_ROOT "$work/run4.out")"
[[ -f "$root4/data/probe.txt" ]] || fail "kept directory missing its files"
grep -q "kept test directory: $root4" "$work/run4.err" || fail "kept directory not reported"
rm -rf "$root4"

echo "== SIGTERM (CTest timeout) is forwarded to the test and the directory is removed"
cat >"$work/sleeper.sh" <<'EOF'
#!/usr/bin/env bash
echo "$MAKARA_TEST_ROOT" >"$1"
sleep 60 >/dev/null 2>&1 &
sleeper=$!
trap 'kill "$sleeper"; echo terminated >"$2"; exit 143' TERM
wait
EOF
chmod +x "$work/sleeper.sh"
bash "$launcher" tst_sleeper "$work/sleeper.sh" "$work/sleeper.root" "$work/sleeper.term" &
launcher_pid=$!
for _ in $(seq 100); do
    [[ -s "$work/sleeper.root" ]] && break
    sleep 0.05
done
[[ -s "$work/sleeper.root" ]] || fail "sleeper did not start"
kill -TERM "$launcher_pid"
status=0
wait "$launcher_pid" || status=$?
[[ $status -ne 0 ]] || fail "terminated test reported success"
[[ "$(cat "$work/sleeper.term" 2>/dev/null)" == terminated ]] || fail "SIGTERM not forwarded to the test"
[[ ! -e "$(cat "$work/sleeper.root")" ]] || fail "directory left behind after SIGTERM"

echo "PASS"
