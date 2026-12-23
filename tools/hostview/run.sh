#!/usr/bin/env bash
# Runs the host build with a script of button presses and saves the screenshots it asks for. See README.md.
#
#   run.sh <build name> <script file> <output folder> [mode] [NAME=value ...]
#
# Modes: closed            the save is "mounted" (game closed)
#        running           the game "runs" behind the app: the save cannot be mounted; a copy is on the SD card
#        running-nobackup  the same, without a copy
#        nosave            the profile has no save of the game
# HOSTVIEW_SAVE_DIR: a save folder (slot_00/progress.sav ... slot_05), needed by every mode except nosave.
# HOSTVIEW_SD_DIR:   optional folder copied into sdmc:/switch/totk-companion (settings.txt, fonts/...).
# HOSTVIEW_BOTW_DIR: optional folder copied into sdmc:/switch/botw-companion (its fonts/, used when the app has none).
# HOSTVIEW_SYSTEM_FONT: the console's font as a .ttf (the app asks the pl service for it), needed by every mode;
# HOSTVIEW_EXT_FONT:    the one with the symbols of the buttons.
# HOSTVIEW_FREE_MB:  the free memory the app is told it has; without it the memory is "unknown".
# Extra NAME=value arguments go to the app. What the app leaves on its SD card is copied to <output folder>/sd-<mode>.
set -euo pipefail
NAME="$1"; SCRIPT="$2"; OUTDIR="$3"; MODE="${4:-closed}"
shift 3; [[ $# -gt 0 ]] && shift
for assignment in "$@"; do export "$assignment"; done

HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
SAVE="${HOSTVIEW_SAVE_DIR:-}"
if [[ "$MODE" != "nosave" ]] && ! ls "$SAVE"/slot_0?/progress.sav > /dev/null 2>&1; then
    echo "set HOSTVIEW_SAVE_DIR to a save folder (with slot_00/progress.sav ...)"; exit 2
fi

# A fresh working folder with what the app sees as romfs:/, sdmc:/ and save:/.
mkdir -p "$HOME/hostview-run" "$OUTDIR"
RUN="$(mktemp -d "$HOME/hostview-run/$NAME-$MODE-XXXXXX")"
APPDIR="$RUN/sdmc:/switch/totk-companion"
mkdir -p "$APPDIR"
ln -s "$REPO/romfs" "$RUN/romfs:"
if [[ -n "${HOSTVIEW_SD_DIR:-}" ]]; then cp -r "$HOSTVIEW_SD_DIR"/. "$APPDIR/"; fi
if [[ -n "${HOSTVIEW_BOTW_DIR:-}" ]]; then
    mkdir -p "$RUN/sdmc:/switch/botw-companion"
    cp -r "$HOSTVIEW_BOTW_DIR"/. "$RUN/sdmc:/switch/botw-companion/"
fi
case "$MODE" in
    closed)
        ln -s "$SAVE" "$RUN/save:" ;;
    running)
        # The copy the app makes when it runs with the game closed (profile 4369 - 8738 is the fake user).
        mkdir -p "$APPDIR/saves/4369 - 8738"
        cp -r "$SAVE"/. "$APPDIR/saves/4369 - 8738/"
        export HOSTVIEW_GAME_RUNNING=1 HOSTVIEW_APPLET=1 ;;
    running-nobackup)
        export HOSTVIEW_GAME_RUNNING=1 HOSTVIEW_APPLET=1 ;;
    nosave)
        export HOSTVIEW_NO_SAVE=1 ;;
    *)
        echo "unknown mode $MODE"; exit 2 ;;
esac

TAG="${TAG:-$MODE}"
LOG="$OUTDIR/stdout-$TAG.txt"
cd "$RUN"
if ! HOSTVIEW_SCRIPT="$SCRIPT" HOSTVIEW_OUT="$OUTDIR" LIBGL_ALWAYS_SOFTWARE=1 "$HOME/hostview-build/$NAME/app" > "$LOG" 2>&1; then
    echo "the app exited with an error"; tail -20 "$LOG"; exit 1
fi
rm -rf "$OUTDIR/sd-$TAG"; cp -r "$APPDIR" "$OUTDIR/sd-$TAG"
echo "screenshots: $(grep -c 'hostview: wrote' "$LOG" || true)   working folder: $RUN"
