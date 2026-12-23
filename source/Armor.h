#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Data.h"
#include "SaveParser.h"

// Every piece of armor, from sdmc:/switch/totk-companion/armor.txt (tools/data/gen_armor.js makes it from the user's own
// game): its levels and what each one takes, and where the piece is got; and what the save says of it.
namespace Armor
{
    struct Need
    {
        std::string item; // the game's code of it
        int count = 0;
    };

    struct Level
    {
        uint32_t had = 0; // the flag of ever having it
        int defense = 0;
        int rupees = 0;   // to reach it, as the needs
        std::vector<Need> needs;
    };

    // A chest, or somewhere that sells it
    struct Source
    {
        enum class Stock : uint8_t
        {
            Now,
            AfterHad, // only to who had the piece before
            Flag      // once a flag of the save is set
        };
        uint64_t chest = 0; // 0: a shop
        std::string who;
        std::string place;
        int price = 0;
        bool poes = false;
        Stock stock = Stock::Now;
        uint32_t flag = 0;
        Data::Layer layer = Data::Layer::Surface;
        Data::Point position;
    };

    struct Piece
    {
        std::string actor;
        int slot = 0; // 0 head, 1 body, 2 legs
        std::string name;
        std::string effect; // may be empty
        std::string set;
        std::vector<Level> levels; // the first is the piece as it is got
        std::vector<Source> sources;

        int MaxStars() const { return static_cast<int>(levels.size()) - 1; }
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);
    const std::vector<Piece>& Pieces(); // a set's together: head, body, legs
    const std::string& MaterialName(const std::string& item);

    // What can be done with a piece, in the order of the groups
    enum class State : uint8_t
    {
        UpgradeNow, // carried, the next star's fairy freed, its materials and rupees there
        Short,      // short of a material or of rupees
        NeedsFairy, // the next star needs another Great Fairy
        Missing,    // never had
        NotCarried, // had, but not in the pouch
        Complete,   // at its last level, or without upgrades
        Count
    };

    struct Status
    {
        State state = State::Missing;
        int ever = -1; // the best level ever had, -1 for never
        int now = -1;  // the best level in the pouch
        // It can go up, but not together with others that can: they take the same materials
        bool shares = false;
    };

    struct Plan
    {
        std::vector<Status> pieces; // of each of Pieces()
        int had = 0;
        int stars = 0, maxStars = 0;
        int ready = 0;       // those that can go up now, each on its own
        int readyAtOnce = 0; // and how many of them together
        int fairies = 0, maxFairies = 0;
    };

    Plan MakePlan(const SaveParser::Save& save);
    // Whether a piece can be got there now
    bool IsOpen(const Source& source, const Status& status, const SaveParser::Save& save);
}
