#include "TypeInfo.h"

namespace
{
    // In the order of Data::ObjectType
    const Data::TypeInfo Table[] = {
        {"romfs:/icons/korok_hidden.png", "Koroks", "Korok", "Found"},
        {"romfs:/icons/korok_carry.png", "Korok friends", "Korok friend", "Found"},
        {"romfs:/icons/shrine.png", "Shrines", "Shrine", "Completed"},
        {"romfs:/icons/lightroot.png", "Lightroots", "Lightroot", "Lit"},
        {"romfs:/icons/cave.png", "Caves", "Cave", "Discovered"},
        {"romfs:/icons/bubbul.png", "Bubbulfrogs", "Bubbulfrog", "Defeated"},
        {"romfs:/icons/well.png", "Wells", "Well", "Discovered"},
        {"romfs:/icons/chasm.png", "Chasms", "Chasm", "Discovered"},
        {"romfs:/icons/location.png", "Locations", "Location", "Discovered"},
        {"romfs:/icons/eye.png", "Hinoxes", "Hinox", "Defeated"},
        {"romfs:/icons/talus.png", "Taluses", "Talus", "Defeated"},
        {"romfs:/icons/molduga.png", "Moldugas", "Molduga", "Defeated"},
        {"romfs:/icons/flux_construct.png", "Flux Constructs", "Flux Construct", "Defeated"},
        {"romfs:/icons/frox.png", "Froxes", "Frox", "Defeated"},
        {"romfs:/icons/gleeok.png", "Gleeoks", "Gleeok", "Defeated"},
        {"romfs:/icons/sages_will.png", "Sage's Wills", "Sage's Will", "Found"},
        {"romfs:/icons/old_map.png", "Old Maps", "Old Map", "Found"},
        {"romfs:/icons/addison_sign.png", "Addison signs", "Addison sign", "Done"},
        {"romfs:/icons/schema_stone.png", "Schema Stones", "Schema Stone", "Found"},
        {"romfs:/icons/yiga_schematic.png", "Yiga Schematics", "Yiga Schematic", "Found"},
        {"romfs:/icons/chest_armor.png", "Rare chests", "Rare chest", "Opened"},
        {"romfs:/icons/quest.png", "Quests to take", "Quest", "Taken"},
        {"romfs:/icons/quest_active.png", "Quests in progress", "Quest", "No longer here"},
    };
    static_assert(sizeof(Table) / sizeof(Table[0]) == Data::TypeCount, "Every type is in the table");
}

const Data::TypeInfo& Data::InfoOf(ObjectType type)
{
    return Table[static_cast<int>(type)];
}

int Data::LooksOf(ObjectType type)
{
    return type == ObjectType::RareChest || type == ObjectType::Quest ? 2 : 1;
}

const char* Data::IconOf(ObjectType type, int look)
{
    if (type == ObjectType::RareChest && look > 0)
        return "romfs:/icons/chest_weapon.png";
    if (type == ObjectType::Quest && look > 0)
        return "romfs:/icons/quest_later.png";
    return InfoOf(type).icon;
}

const char* Data::LayerName(Layer layer)
{
    return layer == Layer::Sky ? "Sky" : layer == Layer::Surface ? "Surface" : "Depths";
}

const char* Data::LayerIcon(Layer layer)
{
    return layer == Layer::Sky       ? "romfs:/icons/sky.png"
           : layer == Layer::Surface ? "romfs:/icons/surface.png"
                                     : "romfs:/icons/depths.png";
}

const std::vector<Data::ObjectType>& Data::LegendOrder()
{
    using T = ObjectType;
    static const std::vector<T> order = {T::HiddenKorok, T::CarryKorok, T::Shrine, T::Lightroot, T::Location,
                                         T::ActiveQuest, T::Quest, T::Cave, T::Bubbul, T::Well, T::Chasm, T::RareChest,
                                         T::SagesWill, T::OldMap, T::AddisonSign,
                                         T::SchemaStone, T::YigaSchematic, T::Hinox, T::Talus, T::Molduga,
                                         T::FluxConstruct, T::Frox, T::Gleeok};
    return order;
}

const std::vector<Data::ObjectType>& Data::DrawOrder()
{
    using T = ObjectType;
    static const std::vector<T> order = {T::HiddenKorok, T::CarryKorok, T::Location, T::Chasm, T::Cave, T::Well,
                                         T::AddisonSign, T::RareChest, T::Quest, T::Shrine, T::Lightroot, T::Hinox, T::Talus, T::Molduga,
                                         T::FluxConstruct, T::Frox, T::Gleeok, T::Bubbul, T::YigaSchematic,
                                         T::SchemaStone, T::OldMap, T::SagesWill, T::ActiveQuest};
    return order;
}
