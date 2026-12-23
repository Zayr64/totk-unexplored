#pragma once

#include <vector>

#include "ObjectTypes.h"

// What the interface says of each type of object, in one table.
namespace Data
{
    struct TypeInfo
    {
        const char* icon;
        const char* plural;   // its cell in the legend
        const char* singular; // the title of its card
        const char* done;     // on the card, once the save says so
    };

    // The icons a type can have (ObjectState::LookOf): the two groups of chests, and the quests that can be taken now or
    // wait for something. The first is the one of TypeInfo.
    constexpr int MostLooks = 2;
    int LooksOf(ObjectType type);
    const char* IconOf(ObjectType type, int look);

    const TypeInfo& InfoOf(ObjectType type);
    const char* LayerName(Layer layer);
    const char* LayerIcon(Layer layer);

    // The types in the order of the legend: places and what is found first, then what is collected and the enemies.
    const std::vector<ObjectType>& LegendOrder();
    // In the order the map draws them, the ones that matter most last, over the others.
    const std::vector<ObjectType>& DrawOrder();
}
