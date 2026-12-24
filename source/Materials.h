#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Armor.h"
#include "Data.h"
#include "SaveParser.h"

// Every material, from sdmc:/switch/totk-companion/materials.txt (tools/data/gen_places.js makes it from the user's own
// game): where each one comes from, and how many the armor takes.
namespace Materials
{
    enum class Kind : uint8_t
    {
        Wild, // lying, growing or caught
        Ore,
        Animal,
        Enemy,
        Dragon,
        Count
    };

    struct Source
    {
        Kind kind = Kind::Wild;
        std::string key;  // of its places (Places.h)
        int chance = 100; // of getting at least one, in percent
        std::string name; // who or what gives it; empty for Wild
    };

    struct Shop
    {
        Data::Layer layer = Data::Layer::Surface;
        float x = 0.0f, z = 0.0f;
        int price = 0;
        bool poes = false;
        bool later = false; // it waits for something in the game
        std::string place;
    };

    struct Material
    {
        std::string actor;
        std::string name;
        int price = 0; // it sells for
        std::vector<Source> sources; // by kind, the most given first
        std::vector<Shop> shops;     // the cheapest first
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);
    const std::vector<Material>& All();
    int Find(const std::string& actor); // -1: none

    // An armor that takes it: from its star `from` to `to`
    struct Use
    {
        int piece = 0; // of Armor::Pieces()
        int from = 0, to = 0;
        int amount = 0;
        bool own = false; // the piece is in the pouch
    };

    struct Need
    {
        int have = 0;
        int own = 0;  // for the armor in the pouch
        int rest = 0; // and for the one that is not
        std::vector<Use> uses; // the most first, those of the armor in the pouch before the others

        // What is asked first: for the armor in the pouch, and once there is enough for that, for all of it
        int Goal() const { return have < own ? own : own + rest; }
        int Free() const { return have > own + rest ? have - own - rest : 0; }
    };

    struct Plan
    {
        std::vector<Need> needs; // of each of All()
        int ownRupees = 0, restRupees = 0; // of the upgrades; the rest with the price of what is sold in rupees
        int upgrades = 0, upgradesLater = 0; // left in the armor in the pouch, and those that wait for a Great Fairy
    };
    Plan MakePlan(const Armor::Plan& armor, const SaveParser::Save& save);
}
