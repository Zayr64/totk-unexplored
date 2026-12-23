"""Makes a save in progress for the simulator and the tests, from the finished one in tests/100.sav.

Usage: python3 partial_save.py <finished progress.sav> <map_data.json> <output slot folder>
           [--found PERCENT] [--seed N] [--date "2026-12-23 14:05"] [--playtime HOURS]
           [--position X HEIGHT Z] [--cut BYTES] [--no-caption]

--found: how many of each type stay done, the others at random; --cut: leaves only the first bytes of progress.sav.
"""
import argparse
import json
import os
import random
import struct
from datetime import datetime

MAGIC, VERSION, TABLE = 0x01020304, 0x0047E0F4, 0x28
SAVE_TYPE, PLAYTIME, POSITION = 0xA3DB7114, 0xE573F564, 0xC884818D
DATE = {"Year": 0x9811A3F7, "Month": 0xDFD840D3, "Day": 0xBD46F485, "Hour": 0x23F3D75E, "Minute": 0x27853BF7}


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
    if args.no_caption:
        return
    date = datetime.strptime(args.date, "%Y-%m-%d %H:%M")
    table = [(DATE[name], getattr(date, name.lower())) for name in DATE] + [(SAVE_TYPE, 0)]
    caption = struct.pack("<3I", MAGIC, VERSION, TABLE + len(table) * 8).ljust(TABLE, b"\0")
    with open(os.path.join(args.output, "caption.sav"), "wb") as file:
        file.write(caption + b"".join(struct.pack("<2I", *pair) for pair in sorted(table)) + bytes(64))


if __name__ == "__main__":
    main()
