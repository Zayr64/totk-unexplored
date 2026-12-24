#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The save files of Tears of the Kingdom (progress.sav, and caption.sav with the date of the save). A file is a table of
// pairs from 0x28 on, the hash of a flag's name (MurmurHash3, 32 bits, seed 0) and its value; for an array, a text or a
// position the value is where its data is in the file. The pair of SaveTypeHash is the last one.
namespace SaveParser
{
    constexpr uint32_t Magic = 0x01020304;
    constexpr size_t TableStart = 0x28;
    constexpr uint32_t SaveTypeHash = 0xa3db7114; // MetaData.SaveTypeHash; its value: where the list of ids is

    constexpr uint32_t PlaytimeHash = 0xe573f564; // seconds
    constexpr uint32_t SavePositionHash = 0xc884818d; // PlayerStatus.SavePos: x, height and z

    constexpr uint32_t MapNameHash = 0x1d6189da;      // the map that is on: "MainField", or "Dungeon001" for a shrine

    constexpr uint32_t RupeesHash = 0xa77921d7; // PlayerStatus.CurrentRupee
    // The pouch: the codes of what is in it (texts of 64 bytes) and how many of each
    constexpr uint32_t MaterialNamesHash = 0xd96ebf12;  // Pouch.Material.Content.Name
    constexpr uint32_t MaterialCountsHash = 0xde2d8500; // Pouch.Material.Content.StockNum
    constexpr uint32_t ArmorNamesHash = 0x754e8549;     // Pouch.Armor.Content.Name

    // Values of an enum are the hash of their name.
    constexpr uint32_t ClearValue = 1654019904; // "Clear": a shrine completed, a Korok taken to its friend
    constexpr uint32_t OpenValue = 404286466;   // "Open": a lightroot lit

    // The lists of flags (32 at most) the app looks into: the switches of two temples
    constexpr uint32_t Lists[] = {2946861051, 3613283047};

    // The hash of a flag's name
    uint32_t Hash(const std::string& name);

    struct Save
    {
        std::unordered_map<uint32_t, uint32_t> flags;
        std::unordered_set<uint64_t> ids; // of the things done that have no flag of their own
        uint32_t playtime = 0;
        bool hasPosition = false;
        float position[3] = {0.0f, 0.0f, 0.0f}; // on the map of this name: a shrine has its own
        std::string map;
        int rupees = 0;
        std::map<std::string, int> materials;
        std::unordered_map<uint32_t, uint32_t> lists; // the flags of each of Lists, a bit each
        std::unordered_set<uint32_t> armor; // the flags of having them ("IsGet.<code>") of the pieces in the pouch

        // The value of a flag, 0 when the save does not have it
        uint32_t Value(uint32_t hash) const;
    };

    // A progress.sav. False, with what is wrong in `error`, when it is not a whole one.
    bool Parse(const uint8_t* data, size_t size, Save& save, std::string& error);

    // What a place of the pouch has, by its code: nothing is added for an empty one.
    void AddMaterial(Save& save, const std::string& code, int count);
    void AddArmor(Save& save, std::string code);

    // When the save of a caption.sav was made, in seconds since 1970 with the date it has taken as if it were UTC
    // (SwitchStyle::SaveDate shows it the same way). 0 when there is no date in it.
    uint32_t CaptionTime(const uint8_t* data, size_t size);

    // Whether x, height and z can be a place on the map (not zeros, not far out of it).
    bool IsPlausiblePosition(const float position[3]);
}
