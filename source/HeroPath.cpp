#include "HeroPath.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr uint32_t Magic = 0x01020304;
    constexpr size_t CountOffset = 0x4C;
    constexpr size_t PointsOffset = 0x16C;
    constexpr float MaxStep = 500.0f;

    uint32_t U32(const uint8_t* p)
    {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }
}

bool HeroPath::Read(const uint8_t* data, size_t size, Path& path, std::string& error)
{
    path = Path();
    const std::string bytes = std::to_string(size) + " bytes";
    if (data == nullptr || size < PointsOffset || U32(data) != Magic)
    {
        error = "not a footprint.sav (" + bytes + ")";
        return false;
    }
    const size_t count = U32(data + CountOffset);
    if (count > MaxPoints || PointsOffset + count * 4 > size)
    {
        error = std::to_string(count) + " points in " + bytes;
        return false;
    }
    bool open = false;
    for (size_t i = 0; i < count; ++i)
    {
        const uint32_t word = U32(data + PointsOffset + i * 4);
        const uint32_t kept = (word >> 3) & 3;
        if (kept == 3)
        {
            open = false;
            continue;
        }
        const Data::Layer layer = static_cast<Data::Layer>(2 - kept);
        const float x = static_cast<float>((word >> 6) & 0x1FFF), z = static_cast<float>(word >> 20);
        const Point point = {word & 0x20 ? -x : x, word & 0x80000 ? -z : z};
        if (open)
        {
            const Segment& now = path.segments.back();
            open = now.layer == layer && std::hypot(point.x - now.points.back().x, point.z - now.points.back().z) <= MaxStep;
        }
        if (!open)
        {
            path.segments.push_back(Segment());
            path.segments.back().layer = layer;
        }
        path.segments.back().points.push_back(point);
        open = (word & 6) == 0;
    }
    // A point alone draws nothing
    path.segments.erase(std::remove_if(path.segments.begin(), path.segments.end(),
                                       [](const Segment& s) { return s.points.size() < 2; }), path.segments.end());
    for (const Segment& segment : path.segments)
        path.points += segment.points.size();
    return true;
}
