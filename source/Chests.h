#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Data.h"
#include "SaveParser.h"

// The treasure chests, from sdmc:/switch/totk-companion/chests.txt (tools/data/gen_chests.js makes it from the user's own
// game). The map shows the rare ones: armor and key items, and weapons that are hardly anywhere else. Without the file it
// has none.
namespace Chests
{
    enum class Group : uint8_t
    {
        Armor, // and key items: kept for good
        Weapon
    };

    // What is in the way of a chest, in the order of the texts from Text::ChestIce on
    enum class Way : uint8_t
    {
        Ice,
        Sludge,
        Sand,
        Crack,
        Buried,
        Covered,
        Cage,
        Vine,
        Construct,
        Cart,
        Enemies,
        Yiga,
        None
    };

    struct Chest
    {
        uint64_t id = 0;   // in the save's list once it is opened
        uint32_t flag = 0; // or a flag of its own, 0: none
        Data::Layer layer = Data::Layer::Surface;
        Data::Point position;
        Group group = Group::Armor;
        Way way = Way::None;
        std::vector<uint32_t> had; // the flags of having what is in it, however it came: any of them
        std::string item;
        std::string cave; // the cave or well it is in; empty for the rest
        std::string weapon; // the game's code of the one in it, which the hidden level turns into another (Level::WeaponAt)
    };

    // The chests of a shrine, by the flag of the shrine
    struct InShrine
    {
        uint32_t shrine = 0;
        uint32_t flag = 0;
        std::string item;
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);

    const std::vector<Chest>& Rare();
    int CommonCount(); // those the map leaves out
    bool IsOpened(const Chest& chest, const SaveParser::Save& save);
    bool IsHad(const Chest& chest, const SaveParser::Save& save); // what is in it
    // The chests of a shrine: how many there are and how many were opened. False for one without chests in the file.
    bool OfShrine(uint32_t shrine, const SaveParser::Save& save, int& opened, int& total);
}
