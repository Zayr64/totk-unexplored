#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ObjectTypes.h"

// The Hero's Path: where Link has walked, as the game keeps it in the save's footprint.sav.
//
// The number of points is the u32 at 0x4C, and they go from 0x16C on, 4 bytes each: the layer in bits 3-4 (0 the sky, 1
// the surface, 2 the Depths, 3 for no point), x in bits 6-18 with its sign in 5, z in bits 20-31 with its sign in 19 (set:
// north); a death (2) or a warp (4) after it. The layout is from the research of Peter Marheine
// (taricorp.net/2023/totk-footprints), the rules for breaking the line from the BotW-TotK Tracker (jinghaihan, MIT).
namespace HeroPath
{
    constexpr size_t MaxPoints = 153600;

    struct Point
    {
        float x; // the game's x
        float z; // the game's z (north is negative)
    };

    // A stretch without a jump: warps, deaths, another layer and gaps of more than 500 units split it.
    struct Segment
    {
        Data::Layer layer = Data::Layer::Surface;
        std::vector<Point> points;
    };

    struct Path
    {
        std::vector<Segment> segments;
        size_t points = 0;
    };

    // False (with `error`) for a file that is not one; a new game's, with no points, is fine.
    bool Read(const uint8_t* data, size_t size, Path& path, std::string& error);
}
