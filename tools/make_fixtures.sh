#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Generates deterministic media test fixtures with ffmpeg (no video files are committed to the repository).
#   tools/make_fixtures.sh [--with-4k] <output-dir>   (--with-4k: also the 60 s 4K HEVC 10-bit and 1080p H.264 clips)
# Files that already exist are kept (never regenerated); delete them to force regeneration.
# Without ffmpeg the text fixtures are still written, a warning is printed, the marker <output-dir>/.ffmpeg-missing
# is left behind and the exit status is 0: tests that need media then QSKIP("ffmpeg yok") instead of failing.
# On success the marker <output-dir>/.complete is written.
# Environment: FFMPEG (default ffmpeg), ICONV (default iconv).
set -euo pipefail

usage() { sed -n '3,9p' "$0" | sed 's/^# \{0,1\}//'; }

with_4k=0
out=""
for arg in "$@"; do
    case "$arg" in
    --with-4k) with_4k=1 ;;
    -h | --help)
        usage
        exit 0
        ;;
    -*)
        echo "unknown option: $arg" >&2
        exit 2
        ;;
    *)
        [[ -z "$out" ]] || {
            echo "only one output directory allowed" >&2
            exit 2
        }
        out="$arg"
        ;;
    esac
done
[[ -n "$out" ]] || {
    usage >&2
    exit 2
}

FFMPEG="${FFMPEG:-ffmpeg}"
ICONV="${ICONV:-iconv}"

mkdir -p "$out"
out="$(cd "$out" && pwd)"
# Scratch space inside $out: same file system, so the final `mv` is an atomic rename and an interrupted run never
# leaves a partial file under its final name (which the "exists" rule would then keep forever).
work="$(mktemp -d "$out/.work.XXXXXX")"
trap 'rm -rf "$work"' EXIT

have_ffmpeg=1
if ! command -v "$FFMPEG" >/dev/null 2>&1; then
    have_ffmpeg=0
fi

# Bit-exact output: no encoder version strings, no creation dates, no random Matroska segment UIDs.
BITEXACT=(-fflags +bitexact -flags:v +bitexact -flags:a +bitexact -map_metadata -1 -map_chapters -1)
X264=(-c:v libx264 -preset veryfast -pix_fmt yuv420p -threads 1)
AAC=(-c:a aac -b:a 64k)

ff() { "$FFMPEG" -nostdin -hide_banner -loglevel error -y "$@"; }

# ---------------------------------------------------------------------------------------------------- generators
# Each generator writes its result to "$1" (a temporary path); produce() moves it into place atomically.

TR_TEXT='Merhaba dünya! çğıİöşü ÇĞÖŞÜ'

gen_sub_utf8() {
    printf '1\n00:00:01,000 --> 00:00:04,000\n%s\n\n2\n00:00:05,000 --> 00:00:08,000\nIğdır, Şile, Çorum, Ödemiş, Ünye\n' \
        "$TR_TEXT" >"$1"
}

gen_sub_eng() {
    printf '1\n00:00:01,000 --> 00:00:04,000\nHello world!\n\n2\n00:00:05,000 --> 00:00:08,000\nSecond line\n' >"$1"
}

gen_sub_cp1254() {
    gen_sub_utf8 "$work/cp1254.utf8.srt"
    "$ICONV" -f UTF-8 -t CP1254 "$work/cp1254.utf8.srt" >"$1"
}

gen_empty() { : >"$1"; }

gen_not_video() { printf 'This is a plain text file with a .mkv extension, not a video.\n' >"$1"; }

gen_basic() {
    gen_sub_utf8 "$work/tur.srt"
    gen_sub_eng "$work/eng.srt"
    ff -f lavfi -i testsrc2=size=320x240:rate=24:duration=10 \
        -f lavfi -i sine=frequency=440:sample_rate=48000:duration=10 \
        -f lavfi -i sine=frequency=880:sample_rate=48000:duration=10 \
        -i "$work/tur.srt" -i "$work/eng.srt" \
        -map 0:v -map 1:a -map 2:a -map 3:s -map 4:s \
        "${X264[@]}" "${AAC[@]}" -c:s srt \
        -metadata:s:a:0 language=tur -metadata:s:a:0 title=Türkçe \
        -metadata:s:a:1 language=eng -metadata:s:a:1 title=English \
        -metadata:s:s:0 language=tur -metadata:s:s:0 title=Türkçe \
        -metadata:s:s:1 language=eng -metadata:s:s:1 title=English \
        "${BITEXACT[@]}" -f matroska "$1"
}

# Small H.264 + AAC clip: gen_clip <output> <seconds> <container>
gen_clip() {
    ff -f lavfi -i "testsrc2=size=320x240:rate=24:duration=$2" \
        -f lavfi -i "sine=frequency=440:sample_rate=48000:duration=$2" \
        -map 0:v -map 1:a "${X264[@]}" "${AAC[@]}" "${BITEXACT[@]}" -f "$3" "$1"
}

gen_short_mp4() { gen_clip "$1" 5 mp4; }

# Long enough for a saved position (30 s) below the watched limit (54 s).
gen_long() { gen_clip "$1" 60 matroska; }

gen_film() { gen_clip "$1" 3 matroska; }

# Valid Matroska header followed by a truncated body (first 40 % of a 5 s clip).
gen_broken() {
    gen_clip "$work/whole.mkv" 5 matroska
    local size
    size="$(stat -c %s "$work/whole.mkv")"
    head -c "$((size * 2 / 5))" "$work/whole.mkv" >"$1"
}

gen_hevc10_4k() {
    ff -f lavfi -i testsrc2=size=3840x2160:rate=24:duration=60 \
        -f lavfi -i sine=frequency=440:sample_rate=48000:duration=60 \
        -map 0:v -map 1:a \
        -c:v libx265 -preset ultrafast -crf 28 -pix_fmt yuv420p10le -profile:v main10 \
        -x265-params log-level=error:frame-threads=1 \
        "${AAC[@]}" "${BITEXACT[@]}" -f matroska "$1"
}

# 1080p H.264 counterpart of the 4K clip (T-005 hwdec spike matrix, docs/spikes/S-001-hwdec.md).
gen_h264_1080p() {
    ff -f lavfi -i testsrc2=size=1920x1080:rate=24:duration=60 \
        -f lavfi -i sine=frequency=440:sample_rate=48000:duration=60 \
        -map 0:v -map 1:a \
        "${X264[@]}" -profile:v high \
        "${AAC[@]}" "${BITEXACT[@]}" -f matroska "$1"
}

# ---------------------------------------------------------------------------------------------------- driver

missing_media=()

# produce <file> <generator> [media]
produce() {
    local name="$1" generator="$2" kind="${3:-text}"
    if [[ -e "$out/$name" ]]; then
        echo "exists     $name"
        return 0
    fi
    if [[ "$kind" == media && $have_ffmpeg -eq 0 ]]; then
        missing_media+=("$name")
        echo "skipped    $name (no ffmpeg)"
        return 0
    fi
    local tmp="$work/gen.$name"
    "$generator" "$tmp"
    mv "$tmp" "$out/$name"
    echo "generated  $name"
}

produce sub_utf8.srt gen_sub_utf8
produce sub_cp1254.srt gen_sub_cp1254
produce Film.tr.srt gen_sub_utf8
produce empty.mkv gen_empty
produce not_video.mkv gen_not_video
produce basic_h264_2audio_sub.mkv gen_basic media
produce short_5s.mp4 gen_short_mp4 media
produce long_60s.mkv gen_long media
produce broken.mkv gen_broken media
produce Film.mkv gen_film media
if ((with_4k)); then
    produce hevc10_4k_60s.mkv gen_hevc10_4k media
    produce h264_1080p_60s.mkv gen_h264_1080p media
fi

if ((${#missing_media[@]})); then
    rm -f "$out/.complete"
    : >"$out/.ffmpeg-missing"
    echo "WARNING: '$FFMPEG' not found; media fixtures not generated: ${missing_media[*]}" >&2
    echo "WARNING: tests that need them will be skipped (QSKIP \"ffmpeg yok\"). Install with: sudo apt install ffmpeg" >&2
    exit 0
fi

rm -f "$out/.ffmpeg-missing"
: >"$out/.complete"
echo "fixtures ready in $out"
