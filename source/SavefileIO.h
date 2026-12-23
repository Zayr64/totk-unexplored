#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <switch.h>

#include "SaveLoadDecision.h"
#include "HeroPath.h"
#include "SaveParser.h"

// The save of the game: which slot, read from the console with the game closed, or from the copy the app keeps on the
// SD card while the game is open.
namespace SavefileIO
{
    struct SaveState
    {
        u64 accountUid1 = 0;
        u64 accountUid2 = 0;
        bool loadedSavefile = false;
        bool gameIsRunning = false; // the save shown is the copy
        int loadedSlot = -1;
        bool newerUnread = false; // a newer save than this one could not be read
        uint32_t saveTime = 0; // when that save was made (its copy, when the save has no date); 0 = unknown
        std::vector<bool> found; // of each of Data::Objects()
        std::shared_ptr<const SaveParser::Save> save; // for what the cards tell: with loadedSavefile, never empty
        std::shared_ptr<const HeroPath::Path> path;   // empty when the save has none
        bool hasPlayerPosition = false;
        float playerX = 0.0f, playerHeight = 0.0f, playerZ = 0.0f;
    };

    extern SaveState CurrentState;

    enum class LoadResult
    {
        Loaded,
        NoSave,       // the profile has none
        Damaged,      // it has, but none could be read
        NoProfile,    // the picker was closed without choosing
        ProfileError, // the console did not give the profiles
        GameRunning   // the game is open and there is no copy
    };

    // Reads the most recent save. CurrentState changes only with Loaded.
    LoadResult LoadGamesave(bool chooseProfile);

    SaveLoadDecision::MountStatus MountSavefile(bool openProfilePicker, SaveState& candidate);
    bool UnmountSavefile();

    bool DirectoryExists(const std::string& filepath);
}
