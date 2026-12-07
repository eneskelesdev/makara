#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a command on the NVIDIA GPU with PRIME render offload (hybrid Intel + NVIDIA laptops, prime-select on-demand).
#   tools/run-nvidia.sh <command> [args...]
#   tools/run-nvidia.sh ./build/dev/makara --diag-run=5 build/dev/fixtures/short_5s.mp4
# Makara does not pick a GPU itself (ADR-002); the diagnostics panel / --diag-run show the GL vendor that was used.
set -euo pipefail

if (($# == 0)); then
    sed -n '3,6p' "$0" | sed 's/^# \{0,1\}//' >&2
    exit 2
fi

nvidia_egl=/usr/share/glvnd/egl_vendor.d/10_nvidia.json
if [[ ! -f "$nvidia_egl" ]]; then
    echo "run-nvidia.sh: $nvidia_egl not found (is the NVIDIA driver installed?)" >&2
    exit 1
fi

export __NV_PRIME_RENDER_OFFLOAD=1
export __EGL_VENDOR_LIBRARY_FILENAMES="$nvidia_egl"
export __GLX_VENDOR_LIBRARY_NAME=nvidia
exec "$@"
