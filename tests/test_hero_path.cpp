#include <cassert>
#include <vector>

#include "HeroPath.h"

namespace
{
    // Layer of the file: 0 the sky, 1 the surface, 2 the Depths, 3 none. After: 2 a death, 4 a warp.
    uint32_t Word(int x, int z, int layer, int after = 0)
    {
        return static_cast<uint32_t>(z < 0 ? -z : z) << 20 | (z < 0 ? 0x80000u : 0u) | static_cast<uint32_t>(x < 0 ? -x : x) << 6 |
               (x < 0 ? 0x20u : 0u) | static_cast<uint32_t>(layer) << 3 | static_cast<uint32_t>(after);
    }

    std::vector<uint8_t> File(const std::vector<uint32_t>& points, uint32_t count)
    {
        std::vector<uint8_t> bytes(0x16C + points.size() * 4, 0);
        const auto put = [&](size_t at, uint32_t value) {
            for (int i = 0; i < 4; ++i)
                bytes[at + i] = static_cast<uint8_t>(value >> (8 * i));
        };
        put(0, 0x01020304);
        put(0x4C, count);
        for (size_t i = 0; i < points.size(); ++i)
            put(0x16C + i * 4, points[i]);
        return bytes;
    }
}

int main()
{
    using namespace HeroPath;
    Path path;
    std::string error;
    std::vector<uint8_t> bytes = File({Word(10, -20, 1), Word(12, -25, 1), Word(-4632, 3712, 1),   // a gap
                                       Word(-4630, 3700, 1, 4), Word(5, 5, 1), Word(6, 6, 1, 2),    // a warp, a death
                                       Word(1, 1, 2), Word(2, 2, 2), Word(3, 3, 0), Word(4, 4, 0), // another layer
                                       Word(5, 5, 3), Word(5, 5, 0), Word(9, 9, 0)}, 12);           // no point; the last one is not counted
    assert(Read(bytes.data(), bytes.size(), path, error));
    assert(path.segments.size() == 5 && path.points == 10);
    assert(path.segments[0].layer == Data::Layer::Surface && path.segments[0].points[1].x == 12.0f && path.segments[0].points[1].z == -25.0f);
    assert(path.segments[1].points[0].x == -4632.0f && path.segments[1].points[0].z == 3712.0f);
    assert(path.segments[3].layer == Data::Layer::Depths && path.segments[4].layer == Data::Layer::Sky);

    // A new game's; and what is not one
    bytes = File({}, 0);
    assert(Read(bytes.data(), bytes.size(), path, error) && path.segments.empty());
    bytes = File({Word(1, 1, 1)}, 2);
    assert(!Read(bytes.data(), bytes.size(), path, error) && !error.empty());
    bytes = File({}, 0xFFFFFFFFu);
    assert(!Read(bytes.data(), bytes.size(), path, error));
    bytes[0] = 0;
    assert(!Read(bytes.data(), bytes.size(), path, error) && !Read(bytes.data(), 10, path, error) && !Read(nullptr, 0, path, error));
}
