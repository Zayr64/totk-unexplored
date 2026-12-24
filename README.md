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
- Dishes: the best dish of each effect with the ingredients of the save, and the cheapest one as strong. By default it
  leaves alone the materials the armor still takes. And the dishes of the game's recipe book never made: those there is
  everything for, and what the others are short of, on the map. *
- Reserve: the materials the armor still takes, how many there are, and where each one comes from (in the wild, ore,
  animals, enemies, shops), with the chance and the nearest place. *
- EXP: the points of the game's hidden level, the level each family of enemies changes at, and which enemies still give
  points, on the map. A weapon's chest says what it gives at the current level. *
- Hero's Path: where Link walked, layer by layer, from the file the game keeps for it.
- The map in high resolution, a pixel a metre in the three layers, when zoomed in. *
- The region of the Skyview Tower under the aim, and how many of the things shown are missing in it. *
- What is under the aim when icons lie over each other, by name.
- The way of the Koroks that have one: from the friend to carry, or the start of a race, to its end; and the flower trails.
- Where Link is, or was at the last save. The map opens there, in his layer; in a shrine, at the shrine.
- The most recent of the six save slots, by the date the game wrote in each one.
- With the game open (version 1.2.1) it reads the progress from the game's memory, as it is at that moment, and never writes
  to it. When it cannot, it says why and shows the copy of the save it kept the last time it ran with the game closed, and
  lets you mark what you found since.

\* From files on the SD card, made from your own copy of the game by `tools/data/`: they are not in this repository.

## Buttons

The bar at the bottom shows what each button does in the current screen.

| Button | |
|---|---|
| Left stick, D-pad, touch | Move the map |
| Right stick | Zoom |
| A | Open what is under the aim, or go to the nearest thing missing |
| L, R | Map, Dishes, Reserve, Armor or EXP |
| ZL | Next layer (or touch one at the right of the screen) |
| ZR | Hero's Path on and off |
| Y | Go to Link; on a card, mark as found (when the copy of the save shows) |
| - | Read the game again (with it open) |
| X | Legend |
| B | Back |
| Left stick click | Reset the zoom, on Link |
| + | Exit |

In the lists, ZL and ZR change the group, and A shows the item on the map; there, A goes to the next nearest place, ZL and ZR
change what it comes from, and B goes back to the list. In Dishes, Y takes in the materials set aside for the armor.

## On the SD card

`sdmc:/switch/totk-companion/`:

- `totk-companion.nro`
- `log.txt`, and `log-1.txt` from the time before
- `settings.txt`: how the map was left
- `manual_progress.dat`: what was marked by hand
- `saves/<profile>/slot_0N/`: the copy of the save shown last
- `chests.txt`, `quests.txt`, `armor.txt` (optional): what `tools/data/` makes. Without one, what it is for does not show.
- `regions.txt` (optional): what each Skyview Tower uncovers.
- `level.txt`, `places.txt`, `materials.txt`, `recipes.txt` (optional): the hidden level; where the enemies, materials, ore
  and animals are; what each material comes from; the cooking.
- `map-hd/` (optional, 240 MB): the map in high resolution, a folder for each layer. It is read by parts, up to 27 MB of it
  at a time.
- `icons/` (optional): a PNG here takes the place of the one with the same name in `romfs/icons/`; `icons/items/` has the
  pictures of the armor, materials and dishes, by their code in the game, `icons/enemies/` those of the enemies, and
  `icons/ui/` those of the bar at the top and of the effects
- `fonts/` (optional): `text.bin` and `title.bin`, the letters of a font as pictures. Without them the app takes those of
  the BotW Companion, or the console's own font.

## Building

With devkitPro and `switch-mesa switch-glad switch-glm switch-freetype`: `make`.

- `tests/run_host_tests.sh`: the tests that run on a PC.
- `tools/hostview/`: the app on a PC, for screenshots (see its README).
- `tools/map_dds.cpp`: makes the pictures of `romfs/map/` from those of `tools/map/` (`--crop 374`).
- `tools/data/`: makes the files for the SD card from the game's files, with Node.js:
  `node gen_chests.js <folder with the game's files> chests.txt`, and the same for `gen_quests.js`, `gen_armor.js`, `gen_level.js`
  and `gen_recipes.js`; `gen_places.js` takes two names, `places.txt` and `materials.txt`. `icons.js` and `icons.cpp` make `icons/`.
  `map_hd.sh` makes `map-hd/`; `regions.cpp` and then `gen_regions.js`, `regions.txt`.
- `tools/zayr_dados.py`: the corrections to the data of `romfs/map_data.json`.

## Credits

- [lud99](https://github.com/lud99) and BigBear: TotK Unexplored, BotW Unexplored, the data and the icons
- [marcrobledo/savegame-editors](https://github.com/marcrobledo/savegame-editors): the hashes and the format of the save
- [zeldamods/objmap-totk](https://github.com/zeldamods/objmap-totk) and [radar-totk](https://github.com/zeldamods/radar-totk):
  names, positions and the list the game's percentage counts
- [coenraadhuman/hyrule-progress](https://github.com/coenraadhuman/hyrule-progress): how the tiles of the game's map and the
  masks of its towers are laid out
- [stonelantern/totk-notes](https://github.com/stonelantern/totk-notes): how the game works out its hidden level and picks the
  weapons, and where it keeps its flags in memory
- [shin2344234/totk-cook-helper](https://github.com/shin2344234/totk-cook-helper): the rules of the cooking
- [nothings/stb](https://github.com/nothings/stb), [nlohmann/json](https://github.com/nlohmann/json)
