#pragma once

#include <string>

#include <glm/vec3.hpp>

// The bar at the top: the sections, the one in use marked, and where the progress comes from. On its own virtual
// screen.
namespace Header
{
    float Height(); // pixels of the 1280x720 screen
    // `brief` takes the place of `source` when there is no room for it; `dot`: nullptr for none.
    void Render(const std::string& source, const std::string& brief, const glm::vec3* dot);
}
