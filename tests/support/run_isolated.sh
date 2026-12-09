#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# CTest launcher (makara_add_test): runs one test inside a fresh temporary directory that is removed afterwards.
#   run_isolated.sh <test-name> <program> [args...]
# Exports MAKARA_DATA_DIR, MAKARA_CONFIG_DIR, XDG_{DATA,CONFIG,CACHE,STATE}_HOME and TMPDIR below that directory so a
# test can never touch the real profile (~/.local/share/makara, ~/.config/makara) and tests never share state.
# MAKARA_TEST_ISOLATED=1 tells tests they run under this launcher. Set MAKARA_KEEP_TEST_DIRS=1 to keep the directory.
set -uo pipefail

if (($# < 2)); then
    echo "usage: $0 <test-name> <program> [args...]" >&2
    exit 2
fi
name="$1"
shift

root="$(mktemp -d "${TMPDIR:-/tmp}/makara-${name}.XXXXXX")" || exit 1
cleanup() {
    if [[ "${MAKARA_KEEP_TEST_DIRS:-0}" == 1 ]]; then
        echo "kept test directory: $root" >&2
    else
        rm -rf "$root"
    fi
}
trap cleanup EXIT

mkdir -p "$root"/{data,config,xdg-data,xdg-config,xdg-cache,xdg-state,tmp}
export MAKARA_TEST_ISOLATED=1
export MAKARA_TEST_ROOT="$root"
export MAKARA_DATA_DIR="$root/data"
export MAKARA_CONFIG_DIR="$root/config"
export XDG_DATA_HOME="$root/xdg-data"
export XDG_CONFIG_HOME="$root/xdg-config"
export XDG_CACHE_HOME="$root/xdg-cache"
export XDG_STATE_HOME="$root/xdg-state"
export TMPDIR="$root/tmp"

# Run the test in the background, in its own session/process group (setsid), so that a CTest timeout (SIGTERM, see
# TIMEOUT_SIGNAL_NAME in tests/CMakeLists.txt) or Ctrl-C reaches the test *and* every process it started, and the
# directory is still removed. In a non-interactive shell the background child is not a group leader, so setsid execs in
# place and $! is the new group's id.
setsid -- "$@" &
child=$!
terminate() {
    kill -TERM -- -"$child" 2>/dev/null
    # Escalate if the group ignores SIGTERM (CTest's own SIGKILL after the grace period would not reach it).
    for _ in $(seq 30); do
        kill -0 -- -"$child" 2>/dev/null || return 0
        sleep 0.1
    done
    kill -KILL -- -"$child" 2>/dev/null
}
trap terminate TERM INT
status=0
wait "$child" || status=$?
# wait returns early (status > 128) when a trapped signal arrives; collect the child's real exit status.
if kill -0 "$child" 2>/dev/null; then
    wait "$child"
    status=$?
fi
# Stray grandchildren of the test (left running in its group) must not outlive the directory.
kill -KILL -- -"$child" 2>/dev/null
exit "$status"
