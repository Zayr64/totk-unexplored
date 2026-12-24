#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "SaveParser.h"

// The save as the running game has it now, read straight from its memory. Nothing is ever written.
//
// The game keeps every flag in GameDataMgr: one block per type of flag, in the order in which the save groups them, and a
// table of its own for the ids of the things that have no flag. A block tells how many flags of its type there are, where
// their records are and where their names are: pairs (hash of the name, place of its record), twice as many as the flags,
// the unused ones zero. A record starts with the vtable of its type and holds the value and, next to it, a second copy.
//
// The addresses are those of 1.2.1. That of GameDataMgr and those of Link were measured by TotK Notes (stonelantern, MIT),
// as was the meaning of the blocks; every offset of the flags was then checked in the game's own code, in its getters. On a
// console, all but the names of the shrines were seen to be right.
namespace LiveGameData
{
    // Whatever can read the game's memory: Atmosphere's cheat service on the console, a fake in the tests.
    class Memory
    {
    public:
        virtual ~Memory() {}
        virtual bool Read(uint64_t address, void* out, size_t size) = 0;
    };

    // The types the app reads; the number is their place among the blocks (and among the groups of a save).
    enum Kind
    {
        Bool = 0,
        BoolArray = 1,
        Int = 2,
        IntArray = 3,
        Float = 4,
        Enum = 6,
        Vector3 = 10,
        String64Array = 17,
        UInt = 20,
        KindCount = 32
    };

    namespace Layout
    {
        constexpr uint8_t BuildId[8] = {0x9B, 0x4E, 0x43, 0x65, 0x05, 0x01, 0xA4, 0xD4};
        constexpr uint64_t MainSpan = 0x4800000; // code, tables and variables of the game's program

        constexpr uint64_t Manager = 0x4721B98; // main + this: where GameDataMgr is

        // GameDataMgr
        constexpr size_t FirstBlock = 0x08, BlockSize = 0x60;
        constexpr size_t BlockCount = 0x08, BlockRecords = 0x10, BlockNames = 0x18, BlockSlots = 0x24;
        constexpr size_t IdCount = 0xC58, IdRecords = 0xC60;
        constexpr size_t ManagerSize = 0xC68; // up to the last of what is read

        // The records: their size and where the value is
        constexpr size_t BoolRecord = 0x18, BoolValue = 0x16;
        constexpr size_t NumberRecord = 0x28, EnumRecord = 0x38, NumberValue = 0x1C; // int, float and uint; enum
        constexpr size_t Vector3Record = 0x40, Vector3Value = 0x24;
        // Of the lists: how many there are, then where they are
        constexpr size_t ListRecord = 0x40, ListCount = 0x20;     // bool (a bit each) and int
        constexpr size_t TextsRecord = 0x90, TextsCount = 0x70;   // texts of 64 bytes
        constexpr size_t TextSize = 0x50, TextStart = 0x0C;       // where its characters are, how many fit, and they
        constexpr size_t IdRecord = 0x10, IdValue = 0x0C;         // the id, then whether it is done (sorted by id)

        // A copy of Link's position: [main + LinkObject] + LinkPosition, x, height and z
        constexpr uint64_t LinkObject = 0x4724680, LinkPosition = 0x58;
        // The name of the map he is on: [main + object] + offset, empty in a shrine. Then the shrines': three copies of the
        // name of the last one he went into.
        struct Text
        {
            uint64_t object, offset;
        };
        constexpr Text MapName = {0x46C0630, 0x364};
        constexpr Text ShrineNames[] = {{0x469A820, 0x14C}, {0x46CACA8, 0x35C}, {0x4725490, 0x36C}};
        constexpr size_t MapNameSize = 32;
    }

    struct Report
    {
        bool ok = false;
        std::string error;           // one short sentence
        std::string details;         // several lines for the log, when it could not be read
        std::string place;           // one line for the log: what the game says of where Link is and was
        int records[KindCount] = {}; // read whole, of the types with a value each
        int ids = 0;
    };

    // Reads what a progress.sav would have. False, with report.error, when anything is not as expected: `save` is then as
    // it was, and report.details tells of every part, also of those after the one that failed.
    bool Read(Memory& memory, uint64_t mainBase, SaveParser::Save& save, Report& report);
}
