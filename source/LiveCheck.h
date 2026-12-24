#pragma once

#include "SaveParser.h"

// With the game open: reads its save from memory once and writes to the log what was read, how long it took and how it
// differs from the copy shown. A test of the reading: nothing on the screen comes from it yet.
namespace LiveCheck
{
    // `copy`: the save shown, or null
    void Run(const SaveParser::Save* copy);
}
