#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
#include <utility>

#include "Data.h"

int main(int argc, char** argv)
{
    using namespace Data;
    assert(argc == 2);
    assert(LayerForHeight(751.0f) == Layer::Sky && LayerForHeight(0.0f) == Layer::Surface && LayerForHeight(-400.0f) == Layer::Depths);

    std::string error;
    assert(!Load("not there.json", error) && !error.empty() && Objects().empty());
    assert(Load(argv[1], error));

    // How many there are of each type, in the Depths, on the surface and in the sky
    const std::array<std::array<int, LayerCount>, FileTypeCount> expected = {{
        {{0, 743, 57}}, {{0, 98, 2}}, {{0, 119, 33}}, {{120, 0, 0}}, {{0, 189, 8}}, {{0, 143, 4}}, {{0, 58, 0}},
        {{1, 35, 0}}, {{113, 204, 77}}, {{29, 40, 0}}, {{32, 55, 0}}, {{0, 4, 0}}, {{20, 1, 14}}, {{40, 0, 0}},
        {{1, 8, 5}}, {{0, 1, 19}}, {{0, 0, 31}}, {{0, 80, 1}}, {{11, 1, 0}}, {{34, 0, 0}}}};
    std::array<std::array<int, LayerCount>, TypeCount> counts = {};
    std::set<std::pair<int, uint64_t>> keys;
    int shared = 0;
    int paths = 0, flowers = 0;
    for (const Object& object : Objects())
    {
        const int type = static_cast<int>(object.type);
        ++counts[type][static_cast<int>(object.layer)];
        assert((object.flag != 0) != (object.guid != 0)); // one way to know that it is done
        shared += !keys.insert({type, object.Key()}).second;
        assert(object.position.x >= -6000.0f && object.position.x <= 6000.0f);
        assert(object.position.z >= -5000.0f && object.position.z <= 5000.0f);
        assert(object.name.size() < 40);
        assert(object.path.empty() || object.path.size() >= 2);
        paths += object.path.size() == 2;
        flowers += object.path.size() > 2;
        if (!object.path.empty())
            assert(object.type == ObjectType::HiddenKorok || object.type == ObjectType::CarryKorok);
        // Those with a name of their own, or a kind of puzzle
        if (object.type == ObjectType::Shrine || object.type == ObjectType::Lightroot || object.type == ObjectType::Location ||
            object.type == ObjectType::HiddenKorok)
            assert(!object.name.empty());
    }
    for (int type = 0; type < FileTypeCount; ++type)
        for (int layer = 0; layer < LayerCount; ++layer)
            if (counts[type][layer] != expected[type][layer])
            {
                std::printf("type %d, layer %d: %d, not %d\n", type, layer, counts[type][layer], expected[type][layer]);
                assert(false);
            }
    assert(paths + flowers == 207);
    // Two locations take the flag of a neighbour, as in the game (OverrideIconFlagHash): found together, marked together
    assert(shared == 2);
    std::printf("map_data.json: %d objects, %d paths of two points, %d of flowers\n", static_cast<int>(Objects().size()), paths, flowers);

    // A file that is not whole gives nothing
    const std::string broken = std::string(argv[0]) + ".json";
    for (const char* text : {"", "[]", "{}", "{\"shrines\": [{\"name\": \"a\"}]}", "{\"shrines\": 5}"})
    {
        std::ofstream(broken) << text;
        assert(!Load(broken, error) && !error.empty() && Objects().empty());
    }
    std::remove(broken.c_str());
}
