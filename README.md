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
- Rare chests (armor, and weapons found in one or two places), the ones left in each shrine, and the quests: those to take,
  and for those in progress the current step and where the game marks it. *
- Armor: every piece by what can be done with it (upgrade now, what it is short of, where to get it), with the materials and
  rupees of the save, and the places where it is got on the map. *
- Hero's Path: where Link walked, layer by layer, from the file the game keeps for it.
- The map in high resolution, a pixel a metre in the three layers, when zoomed in. *
- The region of the Skyview Tower under the aim, and how many of the things shown are missing in it. *
- What is under the aim when icons lie over each other, by name.
- The way of the Koroks that have one: from the friend to carry, or the start of a race, to its end; and the flower trails.
- Where Link was at the last save. The map opens there, in his layer.
- The most recent of the six save slots, by the date the game wrote in each one.
- With the game open its save cannot be read: the app shows the copy it kept the last time it ran with the game closed, and
  lets you mark what you found since.

\* From files on the SD card, made from your own copy of the game by `tools/data/`: they are not in this repository.

## Buttons

The bar at the bottom shows what each button does in the current screen.

| Button | |
|---|---|
| Left stick, D-pad, touch | Move the map |
| Right stick | Zoom |
| A | Open what is under the aim, or go to the nearest thing missing |
| L, R | Map or Armor |
| ZL | Next layer (or touch one at the right of the screen) |
| ZR | Hero's Path on and off |
| Y | Go to Link; on a card, mark as found (with the game open) |
| X | Legend |
| B | Back |
| Left stick click | Reset the zoom, on Link |
| + | Exit |

In Armor, ZL and ZR change the group, and A shows on the map where the piece is got.

## On the SD card

`sdmc:/switch/totk-companion/`:

- `totk-companion.nro`
- `log.txt`, and `log-1.txt` from the time before
- `settings.txt`: how the map was left
- `manual_progress.dat`: what was marked by hand
- `saves/<profile>/slot_0N/`: the copy of the save shown last
- `chests.txt`, `quests.txt`, `armor.txt` (optional): what `tools/data/` makes. Without one, what it is for does not show.
- `regions.txt` (optional): what each Skyview Tower uncovers.
- `map-hd/` (optional, 240 MB): the map in high resolution, a folder for each layer. It is read by parts, up to 27 MB of it
  at a time.
- `icons/` (optional): a PNG here takes the place of the one with the same name in `romfs/icons/`; `icons/items/` has the
  pictures of the armor and materials, by their code in the game, and `icons/ui/` those of the bar at the top
- `fonts/` (optional): `text.bin` and `title.bin`, the letters of a font as pictures. Without them the app takes those of
  the BotW Companion, or the console's own font.

## Building

With devkitPro and `switch-mesa switch-glad switch-glm switch-freetype`: `make`.

- `tests/run_host_tests.sh`: the tests that run on a PC.
- `tools/hostview/`: the app on a PC, for screenshots (see its README).
- `tools/map_dds.cpp`: makes the pictures of `romfs/map/` from those of `tools/map/` (`--crop 374`).
- `tools/data/`: makes the files for the SD card from the game's files, with Node.js:
  `node gen_chests.js <folder with the game's files> chests.txt`, and the same for `gen_quests.js` and `gen_armor.js`.
  `map_hd.sh` makes `map-hd/`; `regions.cpp` and then `gen_regions.js`, `regions.txt`.
- `tools/zayr_dados.py`: the corrections to the data of `romfs/map_data.json`.

## Credits

- [lud99](https://github.com/lud99) and BigBear: TotK Unexplored, BotW Unexplored, the data and the icons
- [marcrobledo/savegame-editors](https://github.com/marcrobledo/savegame-editors): the hashes and the format of the save
- [zeldamods/objmap-totk](https://github.com/zeldamods/objmap-totk) and [radar-totk](https://github.com/zeldamods/radar-totk):
  names, positions and the list the game's percentage counts
- [coenraadhuman/hyrule-progress](https://github.com/coenraadhuman/hyrule-progress): how the tiles of the game's map and the
  masks of its towers are laid out
- [nothings/stb](https://github.com/nothings/stb), [nlohmann/json](https://github.com/nlohmann/json)
