#pragma once

#include <vector>

#include <switch.h>

#include "PlaceLayer.h"

// The section of the hidden level: the points and what they do to the enemies and the weapons, and each enemy that counts.
namespace ExpTab
{
    bool HasData();
    void Update(const PadState& pad);
    void Render();
    // The enemies to show on the map, and which first; true once after A
    bool TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first);
}
