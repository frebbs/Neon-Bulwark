#!/usr/bin/env bash
# =============================================================================
# tools/capture_media.sh: records the README's animations and screenshots
#
# Uses the game's frame capture (NEON_CAPTURE, see src/core/capture.h): each
# scene is played by the demo bot with fixed seeds, so every run gives the
# same footage. Raw frames (about 8 MB each) go to a temporary folder and are
# deleted as soon as they are encoded.
#
#   tools/capture_media.sh [game binary] [output folder]
#   defaults:                build/neon_bulwark  docs/media
#
# Environment: NEON_DISPLAY picks the monitor the capture window opens on;
# CAPTURE_TMP the folder for the raw frames (default ~/.cache/neon_capture).
# Needs ffmpeg.
# =============================================================================
set -euo pipefail

GAME=${1:-build/neon_bulwark}
OUT=${2:-docs/media}
TMP=${CAPTURE_TMP:-$HOME/.cache/neon_capture}
FPS=25                      # must match CAPTURE_FPS in src/core/capture.h
ANIM_W=800                  # animation width in pixels (README column is ~830)
STILL_W=1280                # screenshot width
mkdir -p "$OUT" "$TMP"

# record <scene> <raw file> [VAR=value ...]: one capture run.
record() {
    local scene=$1 raw=$2; shift 2
    echo "== recording $scene $*" >&2
    env "$@" NEON_CAPTURE="$scene" NEON_CAPTURE_OUT="$raw" "$GAME" 2>&1 | grep -E 'CAPTURE: (done|no)' >&2
}

# The raw format the game writes (the log names it too).
RAWIN=(-f rawvideo -pixel_format bgra -video_size 1920x1080 -framerate $FPS)

# Animated WebP (lossy, quality 75): a third of a GIF's size here with full
# colour; the drifting nebula changes almost every pixel, which GIF can't
# compress. GitHub shows animated WebP like a GIF.
WEBP=(-c:v libwebp -lossless 0 -quality 75 -compression_level 6 -loop 0 -an)

# anim <raw> <start s> <seconds> <out.webp>
anim() {
    ffmpeg -y -v error "${RAWIN[@]}" -i "$1" \
        -vf "trim=start=$2:duration=$3,setpts=PTS-STARTPTS,scale=$ANIM_W:-1:flags=lanczos" "${WEBP[@]}" "$4"
}

# still <raw> <time s> <out.jpg>
still() {
    ffmpeg -y -v error "${RAWIN[@]}" -i "$1" -ss "$2" -frames:v 1 \
        -vf "scale=$STILL_W:-1:flags=lanczos" -q:v 3 "$3"
}

# clip <name> <scene> <start> <seconds> [still time] [VAR=value ...]
clip() {
    local name=$1 scene=$2 start=$3 dur=$4 at=$5; shift 5
    local raw="$TMP/$name.raw"
    record "$scene" "$raw" "$@"
    anim "$raw" "$start" "$dur" "$OUT/$name.webp"
    [ "$at" != "-" ] && still "$raw" "$at" "$OUT/$name.jpg"
    rm -f "$raw"
}

# shot <name> <scene> <time s> [VAR=value ...]: a screenshot only
shot() {
    local name=$1 scene=$2 at=$3; shift 3
    local raw="$TMP/$name.raw"
    record "$scene" "$raw" "$@"
    still "$raw" "$at" "$OUT/$name.jpg"
    rm -f "$raw"
}

# compare <name> <scene> <start> <seconds>: sprites | vectors, side by side.
# The same seeds give the same game in both, frame for frame.
compare() {
    local name=$1 scene=$2 start=$3 dur=$4
    record "$scene" "$TMP/$name-s.raw"
    record "$scene" "$TMP/$name-v.raw" NEON_CAPTURE_VECTORS=1
    local half=$((ANIM_W * 5 / 8))  # two halves: 1000 wide in all
    ffmpeg -y -v error "${RAWIN[@]}" -i "$TMP/$name-s.raw" "${RAWIN[@]}" -i "$TMP/$name-v.raw" \
        -filter_complex "[0]trim=start=$start:duration=$dur,setpts=PTS-STARTPTS,scale=$half:-1:flags=lanczos[s];[1]trim=start=$start:duration=$dur,setpts=PTS-STARTPTS,scale=$half:-1:flags=lanczos[v];[s][v]hstack" \
        "${WEBP[@]}" "$OUT/$name.webp"
    still "$TMP/$name-s.raw" "$((start + 2))" "$OUT/$name-sprites.jpg"
    still "$TMP/$name-v.raw" "$((start + 2))" "$OUT/$name-vectors.jpg"
    rm -f "$TMP/$name-s.raw" "$TMP/$name-v.raw"
}

#        name             scene     start  secs  still
clip     gameplay         wave1     4      6     6
clip     boss-helix       helix     2      6     4
clip     bonus-stage      bonus     0      6     3
clip     endless          endless   2      6     4
clip     boss-hive        hive      2      6     4
compare  sprites-vs-vectors helix   2      6

#        name             scene        time
shot     title            title        3
shot     launch           launch       2
shot     how-to-play      help         1
shot     achievements     achievements 1
shot     high-scores      hiscores     1
shot     boss-warden      warden       5
shot     boss-prism       prism        5
shot     boss-stinger     stinger      5
shot     boss-bastion     bastion      5
shot     colour-aid       helix        4    NEON_CAPTURE_AID=1
shot     crt              wave6        4    NEON_CAPTURE_CRT=1
shot     wave-sprites     wave6        4
shot     wave-vectors     wave6        4    NEON_CAPTURE_VECTORS=1

echo "done: $(du -sh "$OUT" | cut -f1) in $OUT" >&2
