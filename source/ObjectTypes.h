#pragma once

namespace Data
{
    enum class Layer
    {
        Depths,
        Surface,
        Sky,
        Count
    };

    // One kind of thing to find: its icon, its cell in the legend, how the save tells it is done. The numbers are kept
    // in settings.txt and manual_progress.dat: new ones go at the end.
    enum class ObjectType
    {
        HiddenKorok,
        CarryKorok,
        Shrine,
        Lightroot,
        Cave,
        Bubbul,
        Well,
        Chasm,
        Location,
        Hinox,
        Talus,
        Molduga,
        FluxConstruct,
        Frox,
        Gleeok,
        SagesWill,
        OldMap,
        AddisonSign,
        SchemaStone,
        YigaSchematic,
        Count
    };

    constexpr int LayerCount = static_cast<int>(Layer::Count);
    constexpr int TypeCount = static_cast<int>(ObjectType::Count);
}
