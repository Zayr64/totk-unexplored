#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Data.h"
#include "SaveParser.h"

// Where the enemies, the materials, the ore and the animals are, from sdmc:/switch/totk-companion/places.txt
// (tools/data/gen_places.js makes it from the user's own game). Each kind has a key, the game's code of it.
namespace Places
{
    struct Place
    {
        Data::Layer layer = Data::Layer::Surface;
        float x = 0.0f, z = 0.0f; // the game's, in metres
        int cave = 0;             // CaveName; 0: in none
    };

    // Places of the same kind that have the same said of them
    struct Group
    {
        Data::Layer layer = Data::Layer::Surface;
        int cave = 0;
        int family = 0;    // of an enemy whose rank rises with the hidden level: Level::Families(), from 1; 0: it does not
        bool once = false; // gone for good once defeated or taken
        int when = 0;      // the condition of being there, 0: always
        uint32_t first = 0, count = 0;
        uint32_t firstId = 0; // the places' ids in the save's list; only with hasIds
        bool hasIds = false;
    };

    enum class State : uint8_t
    {
        There,
        Done,  // defeated or taken: it comes back
        Gone,  // it does not
        Absent // it is not there at this point of the game
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);

    int KeyCount();
    const std::string& KeyAt(int key);
    int FindKey(const std::string& key); // -1: nothing of the kind is placed
    const std::vector<Group>& GroupsOf(int key);
    Place At(const Group& group, uint32_t index);
    // `present`: what IsPresent says of the group
    State StateOf(const Group& group, uint32_t index, bool present, const SaveParser::Save& save);
    bool IsPresent(const Group& group, const SaveParser::Save& save);
    const std::string& CaveName(int cave);

    // Those there now of a kind that has no rank
    std::vector<Place> Of(const std::string& key, const SaveParser::Save& save);

    // Near places as one mark: every place in exactly one, at most `radius` metres from the first of it. All of one layer.
    struct Cluster
    {
        Place at; // the one nearest to their middle
        int count = 0;
    };
    std::vector<Cluster> Together(const std::vector<Place>& places, float radius);
}
