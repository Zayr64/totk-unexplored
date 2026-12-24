#pragma once

#include <vector>

#include "Cooking.h"

// What to cook with the ingredients there are: the best dish of an effect, the cheapest one that heals enough, and the
// dishes of the recipe book never made. Every pot is worked out with the game's own rules (Cooking.h).
namespace Dishes
{
    using Stock = std::vector<int>; // how many there are of each of Cooking::Items()

    struct Found
    {
        std::vector<int> items; // none: not found
        Cooking::Result result;
        int cost = 0; // what its ingredients sell for

        explicit operator bool() const { return !items.empty(); }
    };

    struct Best
    {
        Found best;     // the strongest, then the longest, then the cheapest
        Found cheapest; // as strong as it
    };
    Best ForEffect(const Stock& stock, int effect);

    struct Target
    {
        bool reached = false; // false: nothing gets there, and `dish` is the most there is
        Found dish;
    };
    // The cheapest dish with at least so much of the effect, or, without one (-1), of hearts
    Target Reaching(const Stock& stock, int effect, int least);

    // An ingredient of a dish never made
    struct Part
    {
        int item = -1;     // the one in stock, or one that would do
        uint32_t tags = 0; // any with one of these tags would do; 0: that one
        bool have = false;
    };

    struct ToMake
    {
        int dish = 0; // of Cooking::Dishes()
        std::vector<Part> parts;
        int missing = 0; // how many of them are not in stock
        int cost = 0;    // what those in stock sell for
    };
    // Those that can be made now, the cheapest first, then the others, those that miss the least first
    std::vector<ToMake> NeverMade(const Stock& stock, const SaveParser::Save& save);
}
