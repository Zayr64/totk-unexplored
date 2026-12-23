#!/usr/bin/env bash
# The tests that run on a PC. SANITIZE=1: with the address and undefined behaviour sanitizers.
# DDS_FILE: a DDS made by tools/map_dds.cpp to read too (test_dds); one of romfs/map/ without it.
# CARD_FOLDER: the files for the SD card made by tools/data from the game (never in the repository), to check too.
# SAVE_FOLDER: a real save (slot_00/ to slot_05/, never in the repository) to check too.
set -euo pipefail
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
flags=(-std=c++14 -O1 -Wall -Wextra -pedantic -Isource -Iinclude)
[[ "${SANITIZE:-0}" == "1" ]] && flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)

# build <test> <source...>: tests/test_<test>.cpp with these files of source/
pids=()
build() {
    local name="$1"; shift
    "${CXX:-g++}" "${flags[@]}" "tests/test_$name.cpp" "${@/#/source/}" -o "$out/$name" &
    pids+=($!)
}
build settings Settings.cpp
build manual_progress ManualProgress.cpp
build save_load_decision SaveLoadDecision.cpp
build save_parser SaveParser.cpp
build data Data.cpp SaveParser.cpp
build object_state ObjectState.cpp Data.cpp SaveParser.cpp Chests.cpp Quests.cpp TextTable.cpp
build card_files Extras.cpp Regions.cpp Armor.cpp Chests.cpp Quests.cpp TextTable.cpp ObjectState.cpp Data.cpp SaveParser.cpp
build hero_path HeroPath.cpp
build type_info TypeInfo.cpp Data.cpp SaveParser.cpp
build localization Localization.cpp
build dds Dds.cpp
build map_hd_grid MapHdGrid.cpp
build icon_scale IconScale.cpp
build image_override ImageOverride.cpp
build picture_font PictureFont.cpp
for pid in "${pids[@]}"; do wait "$pid"; done

# A save in progress, made from the finished one: 40% of each type done
python3 tools/hostview/partial_save.py tests/100.sav romfs/map_data.json "$out/slot_00" --found 40 --position 300 130 200
"$out/settings"
"$out/manual_progress"
"$out/save_load_decision"
"$out/save_parser" tests/100.sav "$out/slot_00"
"$out/data" romfs/map_data.json
"$out/object_state" romfs/map_data.json tests/100.sav "$out/slot_00/progress.sav"
"$out/card_files" ${CARD_FOLDER:+"$CARD_FOLDER" tests/100.sav}
"$out/hero_path"
"$out/type_info" romfs
"$out/localization"
"$out/dds" "${DDS_FILE:-romfs/map/surface.dds}"
"$out/map_hd_grid"
"$out/icon_scale"
"$out/image_override"
"$out/picture_font"
echo "Host tests passed."
