#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace SaveLoadDecision
{
    enum class MountStatus
    {
        Success = 1,
        NotSelected = 0,
        SaveInaccessible = -1,
        NoSave = -2,
        AccountError = -3
    };

    enum class ProfilePickerStatus
    {
        Selected,
        NotSelected,
        Error
    };

    ProfilePickerStatus ResolveProfilePicker(bool transportSucceeded, bool validUid);

    struct SlotCandidate
    {
        int slot = -1;
        uint32_t timestamp = 0; // save time from caption.sav, 0 = unknown
        uint32_t playtime = 0;  // 0 = no valid progress.sav (when `read`)
        bool read = false;      // the playtime was asked for (only the slots the pick needs are)
    };

    enum class SlotRule
    {
        None,      // no save
        ByDate,    // the newest save time
        ByPlaytime // no slot with a save time is a save: the most playtime
    };

    // The most recent save: by save time among the slots that have one, the
    // playtime only breaking a tie; by playtime only when no slot with a save time is a save. So a slot without a time
    // (its caption.sav missing or not read) cannot win over a dated save, and loading an older
    // save does not hide the newer one (the save time stays right, the playtime does not).
    // `playtime(slot)` reads that slot's progress.sav: its playtime, 0 when it is not a save. It is asked only for the
    // slots the pick needs (newest first until one is a save), and the answers stay in `slots`. -1 when none is a save.
    int PickMostRecentSlot(std::vector<SlotCandidate>& slots, const std::function<uint32_t(int)>& playtime,
                           SlotRule* rule = nullptr);
}
