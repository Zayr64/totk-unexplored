#pragma once

#include <vector>

#include "Data.h"
#include "SaveParser.h"

// What a save says of the objects of the map.
namespace ObjectState
{
    // Whether it is done: the shrine completed, the lightroot lit, the place found, the enemy defeated...
    bool IsFound(const Data::Object& object, const SaveParser::Save& save);

    // Whether the save has the flags of an object. A save of an older version of the game may not have those that came
    // later.
    bool HasFlags(const Data::Object& object, const SaveParser::Save& save);

    // The save has the flags of every shrine, lightroot and Korok, there since the first version: one without them is
    // not whole. `without`: how many of the other objects it says nothing of.
    bool IsWhole(const std::vector<Data::Object>& objects, const SaveParser::Save& save, int& without);
}
