#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <switch.h>

#include "Data.h"
#include "SaveLoadDecision.h"
#include "HeroPath.h"
#include "SaveParser.h"

// The progress in the game: with the game closed, from its most recent save; with it open, from its memory, or from the
// copy of the save the app keeps on the SD card when the memory cannot be read.
namespace SavefileIO
{
    struct SaveState
    {
        u64 accountUid1 = 0;
        u64 accountUid2 = 0;
        bool loadedSavefile = false;
        bool gameIsRunning = false; // its save cannot be read: what is shown is live or the copy
        bool live = false;          // read from the running game
        std::string liveMessage;    // why it is not, with the game open
        int loadedSlot = -1; // of the save, or of its copy; -1: none
        bool newerUnread = false; // a newer save than this one could not be read
        uint32_t saveTime = 0; // when that save was made (its copy, when the save has no date); 0 = unknown
        std::vector<bool> found; // of each of Data::Objects()
        std::shared_ptr<const SaveParser::Save> save; // for what the cards tell: with loadedSavefile, never empty
        std::shared_ptr<const HeroPath::Path> path;   // empty when the save has none; with the game open, of the copy
        bool hasPlayerPosition = false;
        float playerX = 0.0f, playerZ = 0.0f;
        Data::Layer playerLayer = Data::Layer::Surface;
    };

    extern SaveState CurrentState;

    enum class LoadResult
    {
        Loaded,
        NoSave,       // the profile has none
        Damaged,      // it has, but none could be read
        NoProfile,    // the picker was closed without choosing
        ProfileError, // the console did not give the profiles
        GameRunning   // the game is open, its memory could not be read (liveMessage) and there is no copy
    };

    // Reads the running game or the most recent save. CurrentState changes only with Loaded, but for the profile and why the
    // game could not be read.
    LoadResult LoadGamesave(bool chooseProfile);

    SaveLoadDecision::MountStatus MountSavefile(bool openProfilePicker, SaveState& candidate);
    bool UnmountSavefile();

    bool DirectoryExists(const std::string& filepath);
}
