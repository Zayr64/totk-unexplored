#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "SaveParser.h"

// The cooking, from sdmc:/switch/totk-companion/recipes.txt (tools/data/gen_recipes.js makes it from the user's own game):
// what a pot gives, and which dishes of the game's recipe book were made. Checked against the dishes of real saves.
namespace Cooking
{
    constexpr int MostItems = 5; // in a pot

    struct Effect
    {
        std::string code; // the game's; its picture is ui/<code>.png
        std::string word; // before the name of a dish
        int time = 0;     // seconds for each ingredient with it; 0: it has no time
        int least = 0, most = 0; // levels
        float rate = 1.0f; // from the sum of the ingredients to the level
        int add = 0;      // to the level, by a critical success
    };

    struct Item
    {
        std::string actor;
        std::string name;
        int hearts = 0; // in quarters, before cooking
        int effect = -1; // of Effects(); -1: none
        int level = 0;
        int time = 0; // seconds it adds, as the next two
        int extraHearts = 0;
        int critical = 0; // percent
        int price = 0;    // it sells for
        uint32_t tags = 0;
    };

    enum Tag : uint32_t
    {
        Golem = 1 << 0, // in the order of their names in the file (Cooking.cpp)
        Foreign = 1 << 1,
        Ore = 1 << 2,
        Insect = 1 << 3,
        Enemy = 1 << 4,
        Meat = 1 << 5,
        Fish = 1 << 6,
        Fruit = 1 << 7,
        Mushroom = 1 << 8,
        Plant = 1 << 9,
        Spice = 1 << 10
    };
    constexpr int TagCount = 11;

    // What one ingredient of a rule can be
    struct Slot
    {
        uint32_t tags = 0;
        std::vector<int> items;

        bool Takes(int item) const;
    };

    struct Rule
    {
        bool single = false; // for a pot with one kind of ingredient
        std::string result;
        int hearts = 0, time = 0;
        std::vector<Slot> slots;
    };

    enum class How : uint8_t
    {
        Pot,
        Elixir, // of the effect `from`
        Fire,   // the ingredient `from`, not in a pot, as the next two
        Cold,
        Spring
    };

    // One of the recipe book
    struct Dish
    {
        std::string actor;
        std::string name;
        uint32_t flag = 0; // of having made it
        How how = How::Pot;
        int from = -1;
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);
    const std::vector<Effect>& Effects();
    const std::vector<Item>& Items();
    const std::vector<Rule>& Rules();
    const std::vector<Dish>& Dishes();
    int FindItem(const std::string& actor);   // -1: none
    int FindEffect(const std::string& code);

    // What a pot gives, without the luck of a critical success
    struct Result
    {
        std::string actor;
        bool failure = false;
        int hearts = 0;  // in quarters
        int effect = -1; // of Effects()
        int level = 0;   // of the effect; quarters of a heart or fifths of a stamina wheel for those that are not levels
        int time = 0;    // seconds
        int critical = 0; // percent
    };

    // What can be added up as the ingredients go in, before knowing the rule of the pot
    struct Sum
    {
        int count = 0, kinds = 0;
        int items[MostItems] = {};
        int hearts = 0, extraHearts = 0;
        int effect = -1; // -1: none yet, -2: more than one, which cancel each other
        int level = 0, carriers = 0;
        int time = 0, critical = 0;
        bool fairy = false;

        void Add(int item);
    };

    // The level and the seconds of its effect, which do not depend on the rule; zeros without one
    void Strength(const Sum& sum, int& level, int& time);
    // The first rule for these kinds of ingredient, each a different one; -1: none, a failure
    int RuleFor(const int* kinds, int count);
    Result Finish(const Sum& sum, int rule);
    Result Cook(const std::vector<int>& items);
    bool IsTimed(int effect);
    // What a critical success would add, one of them by chance; zeros for what it cannot
    struct Luck
    {
        int hearts = 0, level = 0, time = 0;
    };
    Luck LuckOf(const Result& result);
    int DishOf(const Result& result); // of Dishes(); -1: not in the book
    // As the game writes it, with the word of its effect
    std::string NameOf(const Result& result);
    // Its picture: elixirs have one for each effect
    std::string PictureOf(const Result& result);

    bool IsMade(const Dish& dish, const SaveParser::Save& save);
    bool IsFairy(int item);
}
