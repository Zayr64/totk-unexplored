#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "Data.h"
#include "TypeInfo.h"

int main(int argc, char** argv)
{
    using namespace Data;
    assert(argc == 2);
    const std::string romfs = argv[1];
    const auto exists = [&](const std::string& path)
    {
        FILE* file = std::fopen((romfs + path.substr(6)).c_str(), "rb"); // after "romfs:"
        if (file != nullptr)
            std::fclose(file);
        return file != nullptr;
    };

    for (const std::vector<ObjectType>* order : {&LegendOrder(), &DrawOrder()})
    {
        assert(order->size() == static_cast<size_t>(TypeCount));
        for (int type = 0; type < TypeCount; ++type)
            assert(std::count(order->begin(), order->end(), static_cast<ObjectType>(type)) == 1);
    }
    for (int type = 0; type < TypeCount; ++type)
    {
        const TypeInfo& info = InfoOf(static_cast<ObjectType>(type));
        assert(exists(info.icon) && *info.plural && *info.singular && *info.done);
        assert(LooksOf(static_cast<ObjectType>(type)) <= MostLooks && IconOf(static_cast<ObjectType>(type), 0) == std::string(info.icon));
        for (int look = 0; look < LooksOf(static_cast<ObjectType>(type)); ++look)
            assert(exists(IconOf(static_cast<ObjectType>(type), look)));
    }
    std::string error;
    assert(Load(romfs + "/map_data.json", error));
    for (int layer = 0; layer < LayerCount; ++layer)
    {
        assert(exists(LayerIcon(static_cast<Layer>(layer))) && *LayerName(static_cast<Layer>(layer)));
        // The legend has room for the types of any layer, with the three of the files on the SD card
        bool present[TypeCount] = {};
        for (const Object& object : Objects())
            present[static_cast<int>(object.type)] |= object.layer == static_cast<Layer>(layer);
        assert(std::count(present, present + TypeCount, true) + TypeCount - FileTypeCount <= 20);
    }
}
