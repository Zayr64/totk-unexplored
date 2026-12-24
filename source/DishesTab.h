#pragma once

#include <vector>

#include <switch.h>

#include "PlaceLayer.h"

// The section of the dishes: the best one of each effect with the ingredients there are, what heals and refills the most
// for the least, and the dishes of the recipe book never made.
namespace DishesTab
{
    bool HasData();
    void Update(const PadState& pad);
    void Render();
    // Where the ingredients missing for a dish are, for the map; true once after A
    bool TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first);
}
