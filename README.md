# TotK Companion

A Nintendo Switch homebrew app that shows on the map what is still missing in your *The Legend of Zelda: Tears of the
Kingdom* save. It reads the save of the profile you play with and never changes it.

It takes its data from [lud99/totk-unexplored](https://github.com/lud99/totk-unexplored) and its interface from the BotW
Companion, a fork of [lud99/botw-unexplored](https://github.com/lud99/botw-unexplored).

## What it does

- The three layers of the map (sky, surface and Depths) with 20 types of things to find. Only what is missing shows.
- The legend counts what was found in the layer shown, type by type, and switches each one on or off.
- A card for each object: what it is, its name and, for a Korok, the kind of puzzle. Where icons lie over each other, Left
  and Right go through them.
- The way of the Koroks that have one: from the friend to carry, or the start of a race, to its end; and the flower trails.
- Where Link was at the last save. The map opens there, in his layer.
- The most recent of the six save slots, by the date the game wrote in each one.
- With the game open its save cannot be read: the app shows the copy it kept the last time it ran with the game closed, and
  lets you mark what you found since.

## Buttons

The bar at the bottom shows what each button does in the current screen.

| Button | |
|---|---|
| Left stick, D-pad, touch | Move the map |
| Right stick | Zoom |
| A | Open what is under the aim, or go to the nearest thing missing |
| ZL | Next layer (or touch one at the right of the screen) |
| Y | Go to Link; on a card, mark as found (with the game open) |
| X | Legend |
| B | Back |
| Left stick click | Reset the zoom, on Link |
| + | Exit |

## On the SD card

`sdmc:/switch/totk-companion/`:

- `totk-companion.nro`
- `log.txt`, and `log-1.txt` from the time before
- `settings.txt`: how the map was left
- `manual_progress.dat`: what was marked by hand
- `saves/<profile>/slot_0N/`: the copy of the save shown last
- `icons/` (optional): a PNG here takes the place of the one with the same name in `romfs/icons/`
- `fonts/` (optional): `text.bin` and `title.bin`, the letters of a font as pictures. Without them the app takes those of
  the BotW Companion, or the console's own font.

## Building

With devkitPro and `switch-mesa switch-glad switch-glm switch-freetype`: `make`.

- `tests/run_host_tests.sh`: the tests that run on a PC.
- `tools/hostview/`: the app on a PC, for screenshots (see its README).
- `tools/map_dds.cpp`: makes the pictures of `romfs/map/` from those of `tools/map/` (`--crop 374`).
- `tools/zayr_dados.py`: the corrections to the data of `romfs/map_data.json`.

## Credits

- [lud99](https://github.com/lud99) and BigBear: TotK Unexplored, BotW Unexplored, the data and the icons
- [marcrobledo/savegame-editors](https://github.com/marcrobledo/savegame-editors): the hashes and the format of the save
- [zeldamods/objmap-totk](https://github.com/zeldamods/objmap-totk) and [radar-totk](https://github.com/zeldamods/radar-totk):
  names, positions and the list the game's percentage counts
- [nothings/stb](https://github.com/nothings/stb), [nlohmann/json](https://github.com/nlohmann/json)
