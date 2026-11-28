#!/usr/bin/env bash
# =============================================================================
# tools/capture_media.sh: records the README's animations and screenshots
#
# Uses the engine's snapshot recorder (Neon Kit: NEON_SNAP and NEON_SNAP_REC,
# core/snap.h) with its Debug scenes (NEON_SCENE, core/app_dev.c) and the
# game's own scenes (NEON_CAPTURE, game/dev.c). Each game scene is played by
# the demo bot with fixed seeds, so every run gives the same footage. Raw
# frames (about 8 MB each) go to a temporary folder and are deleted as soon
# as they are encoded. Such a run reads no keyboard or gamepad and writes no
# player files (it does READ them: the scores shown are the real ones).
#
#   tools/capture_media.sh [game binary] [output folder]
#   defaults:                build/kit/bulwark/neon_bulwark  docs/media
#
# NEEDS A DEBUG BUILD: scenes and snapshots are not in a Release build.
# Environment: NEON_DISPLAY picks the monitor the window opens on;
# CAPTURE_TMP the folder for the raw frames (default ~/.cache/neon_capture).
# Needs ffmpeg.
# =============================================================================
set -euo pipefail

GAME=${1:-build/kit/bulwark/neon_bulwark}
OUT=${2:-docs/media}
TMP=${CAPTURE_TMP:-$HOME/.cache/neon_capture}
FPS=30                      # must match SNAP_REC_FPS in the engine's core/snap.h
ANIM_W=800                  # animation width in pixels (README column is ~830)
STILL_W=1280                # screenshot width
mkdir -p "$OUT" "$TMP"

# How long each scene is left to settle before recording starts (a boss
# flying in, a menu fading up), seconds of game time.
warmup() {
    case $1 in
        title|launch|scores|howto|achievements|wave1) echo 1 ;;
        wave6|endless) echo 4 ;;
        bonus) echo 1.5 ;;
        *) echo 6 ;;          # the bosses
    esac
}

# record <scene> <raw file without .raw> <seconds> [VAR=value ...]: one run.
# A menu scene is the engine's (NEON_SCENE=<scene>; "title" is the game as it
# opens); anything else is one of the game's, played by the bot.
record() {
    local scene=$1 prefix=$2 seconds=$3; shift 3
    echo "== recording $scene $*" >&2
    local vars=()
    case $scene in
        title) ;;
        launch|scores|howto|achievements) vars=(NEON_SCENE="$scene") ;;
        *) vars=(NEON_SCENE=bot NEON_CAPTURE="$scene" NEON_NO_DEMO_LABEL=1) ;;
    esac
    env "${vars[@]}" "$@" NEON_SNAP="$prefix" NEON_SNAP_REC="$(warmup "$scene"),$seconds" "$GAME" 2>&1 \
        | grep -E 'Snap: (recording|can)|NEON_CAPTURE' >&2 || true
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
    record "$scene" "$TMP/$name" "$((start + dur))" "$@"
    anim "$raw" "$start" "$dur" "$OUT/$name.webp"
    [ "$at" != "-" ] && still "$raw" "$at" "$OUT/$name.jpg"
    rm -f "$raw"
}

# shot <name> <scene> <time s> [VAR=value ...]: a screenshot only
shot() {
    local name=$1 scene=$2 at=$3; shift 3
    local raw="$TMP/$name.raw"
    record "$scene" "$TMP/$name" "$((at + 1))" "$@"
    still "$raw" "$at" "$OUT/$name.jpg"
    rm -f "$raw"
}

# compare <name> <scene> <start> <seconds>: sprites | vectors, side by side.
# The same seeds give the same game in both, frame for frame.
compare() {
    local name=$1 scene=$2 start=$3 dur=$4
    record "$scene" "$TMP/$name-s" "$((start + dur))"
    record "$scene" "$TMP/$name-v" "$((start + dur))" NEON_VECTORS=1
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
shot     how-to-play      howto        1
shot     achievements     achievements 1
shot     high-scores      scores       1
shot     boss-warden      warden       5
shot     boss-prism       prism        5
shot     boss-stinger     stinger      5
shot     boss-bastion     bastion      5
shot     colour-aid       helix        4    NEON_COLOUR_AID=1
shot     crt              wave6        4    NEON_CRT=1
shot     wave-sprites     wave6        4
shot     wave-vectors     wave6        4    NEON_VECTORS=1

echo "done: $(du -sh "$OUT" | cut -f1) in $OUT" >&2
