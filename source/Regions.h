#pragma once

#include <string>
#include <vector>

// What each Skyview Tower uncovers of the map, from sdmc:/switch/totk-companion/regions.txt (tools/data/regions.cpp and
// gen_regions.js make it from the user's own game). They cover the whole map, and serve its three layers.
namespace Regions
{
    struct Region
    {
        std::string name;
    };

    bool Load(const std::string& path, std::string& note);
    bool Parse(const std::string& text, std::string& note);

    const std::vector<Region>& All(); // none without the file
    int At(float x, float z); // its place in All(), -1 outside the map or without the file
}
