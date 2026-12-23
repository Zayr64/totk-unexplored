#pragma once

#include <switch.h>

// The Armor section: every piece in groups by what can be done with it, one group at a time, and the selected one's next
// star or where it is got.
namespace ArmorTab
{
    bool HasData(); // armor.txt is on the SD card
    void Update(const PadState& pad);
    void Render(); // on the canvas, under the header; the footer too
    // A was pressed on a piece that can be got now: which of Armor::Pieces(), once per press; -1 for none.
    int TakeRequest();
}
