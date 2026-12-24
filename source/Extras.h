#pragma once

#include <string>
#include <vector>

#include "Data.h"

// The files on the SD card (Chests, Quests, Armor, Level, Places, Materials), and their objects on the map, after those of map_data.json.
namespace Extras
{
    // Reads the files of a folder and adds their objects to Data::Objects(). `notes`: what was read of each file, for the
    // log. Without a file its types have no objects, and the legend no cell for them.
    void Load(const std::string& folder, std::vector<std::string>& notes);
}
