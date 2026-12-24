#include "ObjectState.h"

#include "Chests.h"
#include "Quests.h"

bool ObjectState::IsFound(const Data::Object& object, const SaveParser::Save& save)
{
    if (object.type == Data::ObjectType::RareChest)
    {
        const Chests::Chest& chest = Chests::Rare()[object.detail];
        return Chests::IsOpened(chest, save) || Chests::IsHad(chest, save);
    }
    if (object.type == Data::ObjectType::Quest)
        return Quests::StepOf(Quests::All()[object.detail], save) != Quests::NotTaken;
    if (object.type == Data::ObjectType::ActiveQuest)
    {
        const Quests::Quest& quest = Quests::All()[object.detail];
        if (Quests::StepOf(quest, save) != object.step)
            return true;
        const Quests::Step& step = quest.steps[object.step];
        if (object.marker < 0)
            return Quests::HasMarker(step, save);
        const Quests::Condition& hidden = step.markers[object.marker].hidden;
        return !hidden.empty() && Quests::Holds(hidden, save);
    }
    if (object.guid != 0)
        return save.ids.count(object.guid) != 0;
    const uint32_t value = save.Value(object.flag);
    switch (object.type)
    {
    case Data::ObjectType::Shrine:
    case Data::ObjectType::CarryKorok:
        return value == SaveParser::ClearValue; // seen or started is another value
    case Data::ObjectType::Lightroot:
        return value == SaveParser::OpenValue;
    default:
        return value != 0 && (object.flag2 == 0 || save.Value(object.flag2) != 0);
    }
}

bool ObjectState::IsPending(const Data::Object& object, const SaveParser::Save& save)
{
    int opened = 0, total = 0;
    return object.type == Data::ObjectType::Shrine && IsFound(object, save) &&
           Chests::OfShrine(object.flag, save, opened, total) && opened < total;
}

int ObjectState::LookOf(const Data::Object& object, const SaveParser::Save& save)
{
    if (object.type == Data::ObjectType::RareChest)
        return static_cast<int>(Chests::Rare()[object.detail].group);
    if (object.type == Data::ObjectType::Quest)
        return Quests::CanBeTaken(Quests::All()[object.detail], save) ? 0 : 1;
    return 0;
}

bool ObjectState::LinkPlace(const std::vector<Data::Object>& objects, const SaveParser::Save& save, Data::Point& place, Data::Layer& layer)
{
    if (!save.hasPosition)
        return false;
    if (save.map.empty() || save.map == "MainField" || save.map == "MinusField") // the Depths are in either
    {
        place.x = save.position[0];
        place.height = save.position[1];
        place.z = save.position[2];
        layer = Data::LayerForHeight(place.height);
        return true;
    }
    const uint32_t flag = SaveParser::Hash("DungeonState." + save.map);
    for (const Data::Object& object : objects)
        if (object.type == Data::ObjectType::Shrine && object.flag == flag)
        {
            place = object.position;
            layer = object.layer;
            return true;
        }
    return false;
}

bool ObjectState::HasFlags(const Data::Object& object, const SaveParser::Save& save)
{
    return object.guid != 0 ||
           (save.flags.count(object.flag) != 0 && (object.flag2 == 0 || save.flags.count(object.flag2) != 0));
}

bool ObjectState::IsWhole(const std::vector<Data::Object>& objects, const SaveParser::Save& save, int& without)
{
    without = 0;
    for (const Data::Object& object : objects)
    {
        if (HasFlags(object, save))
            continue;
        if (object.type == Data::ObjectType::Shrine || object.type == Data::ObjectType::Lightroot ||
            object.type == Data::ObjectType::HiddenKorok || object.type == Data::ObjectType::CarryKorok)
            return false;
        ++without;
    }
    return true;
}
