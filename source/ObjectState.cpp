#include "ObjectState.h"

bool ObjectState::IsFound(const Data::Object& object, const SaveParser::Save& save)
{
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
