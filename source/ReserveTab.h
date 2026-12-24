#pragma once

#include <vector>

#include <switch.h>

#include "PlaceLayer.h"

// The section of the materials: how many there are of those the armor takes, what each one is for and where it comes from.
namespace ReserveTab
{
    bool HasData();
    void Update(const PadState& pad);
    void Render();
    // The sources of the material to show on the map, and which first; true once after A
    bool TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first);
}
