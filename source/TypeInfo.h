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

    const TypeInfo& InfoOf(ObjectType type);
    const char* LayerName(Layer layer);
    const char* LayerIcon(Layer layer);

    // The types in the order of the legend: places and what is found first, then what is collected and the enemies.
    const std::vector<ObjectType>& LegendOrder();
    // In the order the map draws them, the ones that matter most last, over the others.
    const std::vector<ObjectType>& DrawOrder();
}
