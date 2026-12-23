"""Makes a save in progress for the simulator and the tests, from the finished one in tests/100.sav.

Usage: python3 partial_save.py <finished progress.sav> <map_data.json> <output slot folder>
           [--found PERCENT] [--seed N] [--date "2026-12-23 14:05"] [--playtime HOURS]
           [--position X HEIGHT Z] [--cut BYTES] [--no-caption] [--data FOLDER] [--path]

--found: how many of each type stay done, the others at random; --cut: leaves only the first bytes of progress.sav.
--data: a folder with chests.txt, quests.txt and armor.txt (tools/data): the same for the chests, the armor and the quests,
with one quest in twelve in progress, at any of its steps; the armor not had out of the pouch, and few rupees and materials.
--path: also a footprint.sav (the Hero's Path) with a made-up walk in the three layers.
"""
import argparse
import json
import math
import os
import random
import struct
from datetime import datetime

MAGIC, VERSION, TABLE = 0x01020304, 0x0047E0F4, 0x28
SAVE_TYPE, PLAYTIME, POSITION = 0xA3DB7114, 0xE573F564, 0xC884818D
DATE = {"Year": 0x9811A3F7, "Month": 0xDFD840D3, "Day": 0xBD46F485, "Hour": 0x23F3D75E, "Minute": 0x27853BF7}


READY, NOT_READY, COMPLETE = 398436934, 1471695344, 1275749364


def leave_out_data(folder, pick, share, write):
    """The chests, the armor and the quests of the files for the SD card: `share` of them not done. The ids left out."""
    def rows(name):
        with open(os.path.join(folder, name), encoding="utf-8") as file:
            return [line.split("\t") for line in file.read().split("\n")[1:] if "\t" in line]

    left_out = set()
    for row in rows("chests.txt"):
        flag = int(row[2])
        if pick.random() >= share:
            continue
        if row[0] == "chest" and flag == 0:
            left_out.add(int(row[1]))
        else:
            write(flag, 0)
    have = True
    top = level = 0
    for row in rows("armor.txt"):
        if row[0] == "piece":
            have, top, level = pick.random() >= share, pick.randrange(5), 0
        elif row[0] == "level":
            write(int(row[1]), int(have and level <= top))
            level += 1
    quests = []
    for row in rows("quests.txt"):
        if row[0] == "quest":
            quests.append((int(row[2]), []))
        elif row[0] == "step":
            quests[-1][1].append(int(row[1]))
    for flag, steps in quests:
        state = pick.random()
        write(flag, pick.choice(steps) if steps and state < 1.0 / 12.0 else COMPLETE if state >= share
              else pick.choice((READY, NOT_READY)))
    return left_out


def empty_pouch(folder, pick, save, places):
    """The armor whose flag of having it is out leaves the pouch too, and what is left goes back to a level had."""
    chains, chain = {}, []
    with open(os.path.join(folder, "armor.txt"), encoding="utf-8") as file:
        for line in file:
            row = line.rstrip("\n").split("\t")
            if row[0] == "piece":
                chain = []
            elif row[0] == "level":
                chain.append(int(row[1]))
                chains[int(row[1])] = chain
    had = lambda flag: struct.unpack_from("<I", save, places[flag])[0]
    names = struct.unpack_from("<I", save, places[murmur(b"Pouch.Armor.Content.Name")])[0]
    for at in range(names + 4, names + 4 + 64 * struct.unpack_from("<I", save, names)[0], 64):
        code = bytes(save[at:at + 64]).split(b"\0")[0]
        levels = chains.get(murmur(b"IsGet." + code))
        best = max((i for i, flag in enumerate(levels) if had(flag)), default=-1) if levels else 0
        if best < 0 or pick.random() < 0.05:
            save[at:at + 64] = bytes(64)
        elif levels and best < levels.index(murmur(b"IsGet." + code)):
            # The codes of a chain are not in the file: the piece of its first level is among the numbers below
            kind, number, slot = code.decode().split("_")
            for other in range(int(number), int(number) - 6, -1):
                name = "%s_%0*d_%s" % (kind, len(number), other, slot)
                if murmur(b"IsGet." + name.encode()) == levels[best]:
                    save[at:at + 64] = name.encode().ljust(64, b"\0")
    counts = struct.unpack_from("<I", save, places[murmur(b"Pouch.Material.Content.StockNum")])[0]
    for at in range(counts + 4, counts + 4 + 4 * struct.unpack_from("<I", save, counts)[0], 4):
        if struct.unpack_from("<i", save, at)[0] > 0:
            struct.pack_into("<i", save, at, pick.choice((0, 2, 5, 9, 14, 25, 60)))
    struct.pack_into("<I", save, places[murmur(b"PlayerStatus.CurrentRupee")], 1234)


def murmur(name):
    """MurmurHash3, 32 bits, seed 0: how the save names its flags."""
    mask, value = 0xFFFFFFFF, 0
    rotate = lambda v, bits: ((v << bits) | (v >> (32 - bits))) & mask
    mix = lambda block: rotate(block * 0xCC9E2D51 & mask, 15) * 0x1B873593 & mask
    whole = len(name) // 4 * 4
    for at in range(0, whole, 4):
        value = (rotate(value ^ mix(int.from_bytes(name[at:at + 4], "little")), 13) * 5 + 0xE6546B64) & mask
    value ^= mix(int.from_bytes(name[whole:], "little")) ^ len(name)
    value = (value ^ (value >> 16)) * 0x85EBCA6B & mask
    value = (value ^ (value >> 13)) * 0xC2B2AE35 & mask
    return value ^ (value >> 16)


def walk(pick, points=60000):
    """A footprint.sav: a random walk over the three layers, with warps now and then."""
    words, x, z, turn, layer = [], 300.0, 200.0, 0.0, 1
    for _ in range(points):
        turn += pick.uniform(-0.5, 0.5)
        x = min(4900.0, max(-4900.0, x + 22.0 * math.cos(turn)))
        z = min(3900.0, max(-3900.0, z + 22.0 * math.sin(turn)))
        warp = pick.random() < 0.002
        words.append(int(abs(z)) << 20 | (z < 0) << 19 | int(abs(x)) << 6 | (x < 0) << 5 | layer << 3 | warp << 2)
        if warp:
            x, z, layer = pick.uniform(-4500, 4500), pick.uniform(-3500, 3500), pick.choice((0, 1, 1, 1, 2))
    header = bytearray(364)
    struct.pack_into("<I", header, 0, MAGIC)
    struct.pack_into("<I", header, 76, len(words))
    return bytes(header) + struct.pack("<%dI" % len(words), *words)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("finished")
    parser.add_argument("map_data")
    parser.add_argument("output")
    parser.add_argument("--found", type=float, default=40.0)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--date", default="2026-12-23 14:05")
    parser.add_argument("--playtime", type=float, default=52.5)
    parser.add_argument("--position", type=float, nargs=3)
    parser.add_argument("--cut", type=int)
    parser.add_argument("--no-caption", action="store_true")
    parser.add_argument("--data")
    parser.add_argument("--path", action="store_true")
    args = parser.parse_args()

    with open(args.finished, "rb") as file:
        save = bytearray(file.read())
    with open(args.map_data, encoding="utf-8") as file:
        objects = json.load(file)
    end = struct.unpack_from("<I", save, 8)[0]
    places = {struct.unpack_from("<I", save, at)[0]: at + 4 for at in range(TABLE, end, 8)}
    value = lambda name: struct.unpack_from("<I", save, places[name])[0]

    pick = random.Random(args.seed)
    left_out = set()
    for kind in sorted(objects):
        entries = objects[kind]
        for entry in pick.sample(entries, round(len(entries) * (1.0 - args.found / 100.0))):
            if "guid_hash" in entry:
                left_out.add(int(entry["guid_hash"]))
            else:
                # The entrances of a cave share the first flag
                flag = int(entry.get("completion_hash2", entry["completion_hash"]))
                struct.pack_into("<I", save, places[flag], 0)

    if args.data:
        left_out |= leave_out_data(args.data, pick, 1.0 - args.found / 100.0,
                                   lambda flag, new: flag in places and struct.pack_into("<I", save, places[flag], new))

        empty_pouch(args.data, pick, save, places)

    # The list of the ids of things done, without those left out
    start = at = value(SAVE_TYPE)
    ids = []
    while struct.unpack_from("<Q", save, at)[0]:
        ids.append(struct.unpack_from("<Q", save, at)[0])
        at += 8
    kept = [i for i in ids if i not in left_out]
    struct.pack_into("<%dQ" % len(ids), save, start, *(kept + [0] * (len(ids) - len(kept))))

    struct.pack_into("<I", save, places[PLAYTIME], int(args.playtime * 3600))
    if args.position:
        struct.pack_into("<3f", save, value(POSITION), *args.position)

    os.makedirs(args.output, exist_ok=True)
    with open(os.path.join(args.output, "progress.sav"), "wb") as file:
        file.write(save[:args.cut] if args.cut else save)
    if args.path:
        with open(os.path.join(args.output, "footprint.sav"), "wb") as file:
            file.write(walk(pick))
    if args.no_caption:
        return
    date = datetime.strptime(args.date, "%Y-%m-%d %H:%M")
    table = [(DATE[name], getattr(date, name.lower())) for name in DATE] + [(SAVE_TYPE, 0)]
    caption = struct.pack("<3I", MAGIC, VERSION, TABLE + len(table) * 8).ljust(TABLE, b"\0")
    with open(os.path.join(args.output, "caption.sav"), "wb") as file:
        file.write(caption + b"".join(struct.pack("<2I", *pair) for pair in sorted(table)) + bytes(64))


if __name__ == "__main__":
    main()
