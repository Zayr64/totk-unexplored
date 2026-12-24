#!/usr/bin/env bash
# The tests that run on a PC. SANITIZE=1: with the address and undefined behaviour sanitizers.
# DDS_FILE: a DDS made by tools/map_dds.cpp to read too (test_dds); one of romfs/map/ without it.
# CARD_FOLDER: the files for the SD card made by tools/data from the game (never in the repository), to check too.
# Needs the headers of glm.
# SAVE_FOLDER: a real save (slot_00/ to slot_05/, never in the repository) to check too.
set -euo pipefail
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
flags=(-std=c++14 -O1 -Wall -Wextra -pedantic -Isource -Iinclude)
[[ "${SANITIZE:-0}" == "1" ]] && flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)

# test <name> <source...>: tests/test_<name>.cpp with these files of source/. Each file is compiled once, for all of them.
names=() sources=() pids=()
build() { names+=("$1"); sources+=("${*:2}"); }
build settings Settings.cpp
build manual_progress ManualProgress.cpp
build save_load_decision SaveLoadDecision.cpp
build save_parser SaveParser.cpp
build live_game_data LiveGameData.cpp LiveCompare.cpp SaveParser.cpp
build data Data.cpp SaveParser.cpp
build object_state ObjectState.cpp Data.cpp SaveParser.cpp Chests.cpp Quests.cpp TextTable.cpp
build card_files Extras.cpp Cooking.cpp Regions.cpp Level.cpp Places.cpp Materials.cpp Armor.cpp Chests.cpp Quests.cpp TextTable.cpp ObjectState.cpp Data.cpp SaveParser.cpp
build level Level.cpp Places.cpp Materials.cpp Armor.cpp Chests.cpp Quests.cpp TextTable.cpp ObjectState.cpp Data.cpp SaveParser.cpp
build cooking Cooking.cpp Dishes.cpp TextTable.cpp SaveParser.cpp
build hero_path HeroPath.cpp
build type_info TypeInfo.cpp Data.cpp SaveParser.cpp
build localization Localization.cpp
build dds Dds.cpp
build map_hd_grid MapHdGrid.cpp
build icon_scale IconScale.cpp
build image_override ImageOverride.cpp
build picture_font PictureFont.cpp
build rounded_outline
objects="${OBJECT_FOLDER:-$out/objects}" # OBJECT_FOLDER: keeps them from one run to the next
mkdir -p "$objects"
newest="$(find source tests include -name '*.h' -printf '%T@ %p\n' 2>/dev/null | sort -n | tail -1 | cut -d' ' -f2-)"
compile() {
    local file="$1" object="$2"
    [[ -f "$object" && "$object" -nt "$file" && "$object" -nt "$3" ]] && return
    rm -f "$object"
    "${CXX:-g++}" "${@:4}" -c "$file" -o "$object.part.o" && mv "$object.part.o" "$object"
}
export -f compile
{
    for name in "${names[@]}"; do echo "tests/test_$name.cpp $objects/test_$name.o"; done
    for file in $(printf '%s\n' ${sources[*]} | sort -u); do echo "source/$file $objects/${file%.cpp}.o"; done
} | xargs -P "$(nproc)" -L 1 bash -c 'compile "${@: -2:1}" "${@: -1}" "$0" "${@:1:$#-2}"' "$newest" "${flags[@]}"
for i in "${!names[@]}"; do
    parts=(${sources[$i]})
    parts=("${parts[@]/#/$objects/}")
    "${CXX:-g++}" "${flags[@]}" "$objects/test_${names[$i]}.o" "${parts[@]/%.cpp/.o}" -o "$out/${names[$i]}" &
    pids+=($!)
done
for pid in "${pids[@]}"; do wait "$pid"; done

# A save in progress, made from the finished one: 40% of each type done
python3 tools/hostview/partial_save.py tests/100.sav romfs/map_data.json "$out/slot_00" --found 40 --position 300 130 200
"$out/settings"
"$out/manual_progress"
"$out/live_game_data" tests/100.sav
"$out/live_game_data" "$out/slot_00/progress.sav"
"$out/save_load_decision"
"$out/save_parser" tests/100.sav "$out/slot_00"
"$out/data" romfs/map_data.json
"$out/object_state" romfs/map_data.json tests/100.sav "$out/slot_00/progress.sav"
"$out/card_files" ${CARD_FOLDER:+"$CARD_FOLDER" tests/100.sav}
"$out/level" ${CARD_FOLDER:+"$CARD_FOLDER" tests/100.sav}
"$out/cooking" ${CARD_FOLDER:+"$CARD_FOLDER" tests/100.sav}
"$out/hero_path"
"$out/type_info" romfs
"$out/localization"
"$out/dds" "${DDS_FILE:-romfs/map/surface.dds}"
"$out/map_hd_grid"
"$out/icon_scale"
"$out/image_override"
"$out/picture_font"
"$out/rounded_outline"
echo "Host tests passed."
