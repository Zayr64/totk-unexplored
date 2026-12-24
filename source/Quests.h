#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Data.h"
#include "SaveParser.h"

// The quests of the game's log, from sdmc:/switch/totk-companion/quests.txt (tools/data/gen_quests.js makes it from the
// user's own game): where each one is taken, what it waits for, and the log's text and the markers of every step. Without
// the file the map has none.
namespace Quests
{
    constexpr uint32_t NotReadyValue = 1471695344; // "NotReady": it waits for something
    constexpr uint32_t ReadyValue = 398436934;     // "Ready": it can be taken
    constexpr uint32_t CompleteValue = 1275749364; // "Complete"

    // A condition of the game, in postfix: flags (b1), flags of a list (l1=0), and flags with one of some values, joined by and, or, not.
    struct Term
    {
        enum class Kind : uint8_t
        {
            Flag,
            InList, // a flag of a list, the one of its value
            Value,
            And,
            Or,
            Not
        };
        Kind kind = Kind::Flag;
        uint32_t flag = 0;
        std::vector<uint32_t> values;
    };
    using Condition = std::vector<Term>;

    bool ReadCondition(const std::string& text, Condition& condition);
    bool Holds(const Condition& condition, const SaveParser::Save& save); // not for an empty one

    struct Marker
    {
        Data::Layer layer = Data::Layer::Surface;
        Data::Point position;
        Condition hidden; // it goes away while this holds; empty: never
    };

    struct Step
    {
        uint32_t value = 0; // of the quest's flag while it is at this step
        std::string text;   // the log's
        std::vector<Marker> markers;
    };

    enum class Kind : uint8_t
    {
        Main,
        Adventure,
        Shrine,
        Side,
        Count
    };

    struct Quest
    {
        uint32_t flag = 0;
        Kind kind = Kind::Side;
        Data::Layer layer = Data::Layer::Surface;
        Data::Point position; // where it is taken
        Condition needs;      // before it can be taken; empty: nothing
        std::string name;
        std::string giver; // may be empty
        std::string place; // may be empty
        std::vector<Step> steps;
    };

    bool Parse(const std::string& text, std::string& note);
    bool Load(const std::string& path, std::string& note);
    const std::vector<Quest>& All();

    constexpr int NotTaken = -1;
    constexpr int Done = -2;
    // The step a quest is at, NotTaken or Done
    int StepOf(const Quest& quest, const SaveParser::Save& save);
    bool CanBeTaken(const Quest& quest, const SaveParser::Save& save);
    // Whether one of the markers of a step shows now
    bool HasMarker(const Step& step, const SaveParser::Save& save);

    // What a quest waits for, when that is another quest: which one, and whether it has to be done, only taken or
    // somewhere in between. -1 when it is something else.
    enum class Until
    {
        Taken,
        Step,
        Done
    };
    int WaitsFor(const Quest& quest, const SaveParser::Save& save, Until& until);
}
