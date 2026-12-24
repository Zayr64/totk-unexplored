#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Places.h"
#include "SaveParser.h"

// The game's hidden level: the points of the enemies defeated, which raise the rank of the enemies and of the weapons
// found. From sdmc:/switch/totk-companion/level.txt (tools/data/gen_level.js makes it from the user's own game). The sum
// and the picks are the game's, as read in its code by stonelantern/totk-notes (MIT) and checked in 1.2.1's.
namespace Level
{
    struct Enemy
    {
        std::string actor;
        std::string name;
        float point = 0.0f;
        int most = 10;      // the defeats that count
        bool boss = false;  // how it is fought counts a tenth
        uint32_t defeats = 0, noDamage = 0, headshots = 0, guards = 0, dodges = 0; // flags
    };

    struct Rank
    {
        std::string actor;
        float until = 0.0f; // the level up to which it is this one
        std::string counts; // the enemy it is counted as
        std::string name;
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);
    const std::vector<Enemy>& Enemies(); // in the game's order
    const std::vector<std::vector<Rank>>& Families();

    struct Progress
    {
        int defeats = 0;    // those that count
        float base = 0.0f;  // the points of the defeats
        float bonus = 0.0f; // and of how they were: as much as `base` at most
        float most = 0.0f;  // the points there are in it

        bool AllDefeats(const Enemy& enemy) const { return defeats >= enemy.most; }
        bool Complete() const { return base + bonus >= most; }
    };

    struct Now
    {
        std::vector<Progress> enemies; // of each of Enemies()
        int kinds = 0;                 // with a defeat
        float points = 0.0f, mostPoints = 0.0f;
        float enemyLevel = 0.0f, weaponLevel = 0.0f;
    };
    Now Compute(const SaveParser::Save& save);

    // The rank an enemy placed as `counts` (an actor of the family) has at a level
    const Rank& RankAt(const std::vector<Rank>& family, const std::string& counts, float enemyLevel);
    int FirstRankAt(const std::vector<Rank>& family, float enemyLevel); // of those placed at the first rank

    struct Weapon
    {
        std::string name;
        bool bonus = false; // it comes with one, picked at random
    };
    // What a weapon is found as at a level; false for one the file does not have
    bool WeaponAt(const std::string& actor, float weaponLevel, Weapon& weapon);

    // Where an enemy, at the rank it has now, is
    struct Whereabouts
    {
        std::vector<Places::Place> there;
        int defeated = 0; // they come back at the Blood Moon
        int absent = 0;   // not there at this point of the game
        int gone = 0;     // for good
        float from = 0.0f; // none is of this rank: the level from which there will be; 0: never
    };
    // Of every enemy placed, by its actor
    std::map<std::string, Whereabouts> Find(const SaveParser::Save& save, float enemyLevel);

    // The same of the save in use, worked out once for each
    const Now& Current(const std::shared_ptr<const SaveParser::Save>& save);
    const std::map<std::string, Whereabouts>& WhereNow(const std::shared_ptr<const SaveParser::Save>& save);
}
