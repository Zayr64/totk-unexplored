#pragma once

#include <vector>

#include "Data.h"
#include "SaveParser.h"

// What a save says of the objects of the map.
namespace ObjectState
{
    // Whether it is done: the shrine completed, the lightroot lit, the place found, the enemy defeated...
    // A chest, when it was opened or its armor is had; a quest, when it was taken; the marker of a quest in progress, when
    // it does not show now.
    bool IsFound(const Data::Object& object, const SaveParser::Save& save);

    // Done, but with something left to go back for: a shrine with a chest not opened. The map still shows it.
    bool IsPending(const Data::Object& object, const SaveParser::Save& save);

    // Which of the icons of its type it has now (Data::IconOf): the group of a chest, whether a quest can be taken.
    int LookOf(const Data::Object& object, const SaveParser::Save& save);

    // Where Link is on the map. A shrine is a map of its own: there, the place of the shrine. False when the save does not
    // tell, or he is on another map.
    bool LinkPlace(const std::vector<Data::Object>& objects, const SaveParser::Save& save, Data::Point& place, Data::Layer& layer);

    // Whether the save has the flags of an object. A save of an older version of the game may not have those that came
    // later.
    bool HasFlags(const Data::Object& object, const SaveParser::Save& save);

    // The save has the flags of every shrine, lightroot and Korok, there since the first version: one without them is
    // not whole. `without`: how many of the other objects it says nothing of.
    bool IsWhole(const std::vector<Data::Object>& objects, const SaveParser::Save& save, int& without);
}
