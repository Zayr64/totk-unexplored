#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "ObjectState.h"
#include "TestFile.h"

int main(int argc, char** argv)
{
    using Data::ObjectType;
    assert(argc == 4);
    std::string error;
    assert(Data::Load(argv[1], error));
    const std::vector<Data::Object>& objects = Data::Objects();

    const auto read = [&](const char* path)
    {
        const std::vector<uint8_t> bytes = ReadAll(path);
        SaveParser::Save save;
        assert(SaveParser::Parse(bytes.data(), bytes.size(), save, error));
        return save;
    };

    // The finished save says something of every object, and has them all done
    const SaveParser::Save done = read(argv[2]);
    int without = -1;
    assert(ObjectState::IsWhole(objects, done, without) && without == 0);
    // ... but for an old map and a sage's will its owner left behind: neither counts for the 100%.
    int left = 0;
    for (const Data::Object& object : objects)
        if (!ObjectState::IsFound(object, done))
        {
            assert(object.flag == 809821540u || object.guid == 9878961607953221501ull);
            ++left;
        }
    assert(left == 2);

    // The one in progress has 40% of each type
    const SaveParser::Save partial = read(argv[3]);
    assert(ObjectState::IsWhole(objects, partial, without) && without == 0);
    std::array<int, Data::TypeCount> found = {}, total = {};
    for (const Data::Object& object : objects)
    {
        ++total[static_cast<int>(object.type)];
        found[static_cast<int>(object.type)] += ObjectState::IsFound(object, partial);
    }
    for (int type = 0; type < Data::TypeCount; ++type)
    {
        // The two above can be among the 40%, and so can one of two locations that share a flag (two pairs)
        const double room = type == static_cast<int>(Data::ObjectType::Location) ? 2.5 : 1.5;
        if (std::abs(found[type] - total[type] * 0.4) > room)
            std::printf("type %d: %d found of %d\n", type, found[type], total[type]);
        assert(std::abs(found[type] - total[type] * 0.4) <= room);
    }

    // The states in between are not done
    SaveParser::Save save;
    // Where Link is: a place of the world, or that of the shrine he is in
    {
        Data::Point place;
        Data::Layer layer = Data::Layer::Surface;
        assert(ObjectState::LinkPlace(objects, done, place, layer) && layer == Data::Layer::Sky && place.x == done.position[0] &&
               place.height == done.position[1] && place.z == done.position[2]);
        SaveParser::Save at;
        assert(!ObjectState::LinkPlace(objects, at, place, layer));
        at.hasPosition = true;
        at.position[1] = -400.0f;
        for (const char* const map : {"", "MainField", "MinusField"})
        {
            at.map = map;
            assert(ObjectState::LinkPlace(objects, at, place, layer) && layer == Data::Layer::Depths && place.height == -400.0f);
        }
        int shrines = 0, low = 0; // three on islands of the sky under its usual height
        for (int i = 0; i < 200; ++i)
        {
            char name[24];
            std::snprintf(name, sizeof(name), "Dungeon%03d", i);
            at.map = name;
            place.height = -1.0f;
            if (ObjectState::LinkPlace(objects, at, place, layer))
            {
                ++shrines;
                low += layer != Data::LayerForHeight(place.height);
                assert(place.height != -1.0f && layer != Data::Layer::Depths);
            }
        }
        assert(shrines == total[static_cast<int>(ObjectType::Shrine)] && shrines == 152 && low == 3);
        at.map = "SomewhereElse";
        assert(!ObjectState::LinkPlace(objects, at, place, layer));
    }
    Data::Object shrine;
    shrine.type = ObjectType::Shrine;
    shrine.flag = 7;
    save.flags[7] = SaveParser::Hash("Appear");
    assert(!ObjectState::IsFound(shrine, save));
    save.flags[7] = SaveParser::ClearValue;
    assert(ObjectState::IsFound(shrine, save));
    Data::Object lightroot = shrine;
    lightroot.type = ObjectType::Lightroot;
    assert(!ObjectState::IsFound(lightroot, save));
    save.flags[7] = SaveParser::OpenValue;
    assert(ObjectState::IsFound(lightroot, save) && !ObjectState::IsFound(shrine, save));

    // A cave needs its two flags
    Data::Object cave = shrine;
    cave.type = ObjectType::Cave;
    cave.flag2 = 8;
    save.flags[7] = 1;
    save.flags[8] = 0;
    assert(!ObjectState::IsFound(cave, save));
    save.flags[8] = 1;
    assert(ObjectState::IsFound(cave, save));

    // One without a flag of its own is in the list
    Data::Object listed;
    listed.type = ObjectType::OldMap;
    listed.guid = 99;
    assert(!ObjectState::IsFound(listed, save) && ObjectState::HasFlags(listed, save));
    save.ids.insert(99);
    assert(ObjectState::IsFound(listed, save));

    // Without the flag of a shrine it is not a whole save; without that of a cave it is
    save.flags.erase(8);
    assert(ObjectState::IsWhole({cave}, save, without) && without == 1);
    save.flags.erase(7);
    assert(!ObjectState::IsWhole({shrine}, save, without));
}
