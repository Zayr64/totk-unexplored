#pragma once

#include <string>

#include <glm/vec3.hpp>

// The bar at the top: the sections, the one in use marked, Link's rupees and where the progress comes from. On the canvas
// (Canvas.h).
namespace Header
{
    enum Section
    {
        Map,
        Armor,
        SectionCount
    };

    float Height(); // pixels of the 1280x720 screen
    // `sections`: how many there are; those of a file that is not on the SD card are left out. `rupees`: negative for none.
    // `brief` takes the place of `source` when there is no room for it; `dot`: nullptr for none.
    void Render(int section, int sections, int rupees, const std::string& source, const std::string& brief, const glm::vec3* dot);
}
