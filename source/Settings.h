#pragma once

#include <array>
#include <iosfwd>

#include "ObjectTypes.h"

// How the map was left: settings.txt, one value per line.
namespace SettingsIO
{
    constexpr int CurrentVersion = 1;

    struct Settings
    {
        float cameraX = 0.0f; // units of the map
        float cameraY = 0.0f;
        float zoom = 0.25f;
        bool legendOpen = true;
        int layer = static_cast<int>(Data::Layer::Surface);
        bool heroPath = false;
        // Which types show, in the order of Data::ObjectType: Koroks, shrines, lightroots, locations and quests in progress
        std::array<bool, Data::TypeCount> visible = {{true, true, true, true, false, false, false, false, true, false,
                                                      false, false, false, false, false, false, false, false, false, false,
                                                      false, false, true}};
    };

    enum class LoadResult
    {
        Missing,
        Current,
        Invalid,
        FutureVersion
    };

    // `settings` can be half read when the result is Invalid: load into a copy.
    LoadResult Load(std::istream& input, Settings& settings);
    bool Save(std::ostream& output, const Settings& settings);
}
