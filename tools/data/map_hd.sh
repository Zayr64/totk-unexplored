#!/usr/bin/env bash
# map-hd/ for the SD card, from the tiles of the game's own map: map_hd.cpp, then map_dds.cpp for each chunk.
#
#   tools/data/map_hd.sh <folder with UI/Map/MainField/*_00* decompressed> <out: map-hd> [flags for g++, as -I and -L]
#
# 240 MB, 80 for each layer. It needs Mesa (EGL and GL) and some 1.2 GB for the work, in a folder that goes at the end.
set -euo pipefail
cd "$(dirname "$0")/../.."
tiles="$1"; out="$2"; shift 2
work="$(mktemp -d "${TMPDIR:-/tmp}/map-hd.XXXXXX")"
trap 'rm -rf "$work"' EXIT
g++ -O2 -std=c++17 tools/data/map_hd.cpp "$@" ${GL_LIBS:--lEGL -lGL} -lpthread -o "$work/map_hd" &
first=$!
g++ -O2 -std=c++14 -Iinclude tools/map_dds.cpp -o "$work/map_dds"
wait "$first"
pids=()
for layer in sky surface depths; do
    LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=2 "$work/map_hd" "$tiles" "$work" --layer "$layer" & pids+=($!)
done
for pid in "${pids[@]}"; do wait "$pid"; done
mkdir -p "$out"/{sky,surface,depths}
(cd "$work" && ls sky/*.bmp surface/*.bmp depths/*.bmp) | sed 's/\.bmp$//' |
    xargs -P "$(( ($(nproc) * 3 + 3) / 4 ))" -I{} "$work/map_dds" "$work/{}.bmp" "$out/{}.dds" > /dev/null
printf 'TOTK_COMPANION_MAP_HD\n1\n12000 10000 1024\n' > "$out/map-hd.txt"
du -sh "$out"
