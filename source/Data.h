#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ObjectTypes.h"

// What the map shows, from romfs:/map_data.json (made and checked by tools/zayr_dados.py).
namespace Data
{
    struct Point
    {
        float x = 0.0f;
        float height = 0.0f;
        float z = 0.0f;
    };

    struct Object
    {
        ObjectType type = ObjectType::Count;
        Layer layer = Layer::Surface;
        uint32_t flag = 0;  // hash of the flag that tells it is done
        uint32_t flag2 = 0; // a second flag that must be on too (each entrance of a cave), 0: none
        uint64_t guid = 0;  // those without a flag of their own: their id in the save's list, 0: has a flag
        Point position;
        std::string name;   // its own name, or the kind of puzzle of a Korok; empty for the others
        int detail = -1; // of a chest or a quest: which one of Chests::Rare() or Quests::All()
        int step = -1;   // of a quest in progress: of which step, and of which of its markers (-1: for when none shows)
        int marker = -1;
        std::vector<Point> path; // of a Korok: from the friend to carry (or the start of a race) to its end, or the flowers

        // What a mark made by hand is kept under: one per thing, the same in every version of the data.
        uint64_t Key() const { return guid != 0 ? guid : (static_cast<uint64_t>(flag2) << 32) | flag; }
    };

    // The layer of a height (the game's map changes there): the sky from 750 m up, the Depths under -50 m.
    Layer LayerForHeight(float height);

    // Every object, by type in the order of ObjectType. Empty until Load.
    const std::vector<Object>& Objects();

    // More objects, after those of the file
    void Add(std::vector<Object> objects);

    // False, with what is wrong in `error`, when the file is not whole.
    bool Load(const std::string& path, std::string& error);
}
