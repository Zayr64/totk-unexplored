#include <cassert>
#include <map>
#include <string>
#include <vector>

#include "SaveLoadDecision.h"

namespace
{
    using SaveLoadDecision::SlotCandidate;
    using SaveLoadDecision::SlotRule;

    // slot -> {save time, playtime}; a slot not in the map has no progress.sav. Which slots were read is counted.
    struct Slots
    {
        std::map<int, std::pair<uint32_t, uint32_t>> saves;
        std::vector<int> read;
        SlotRule rule = SlotRule::None;

        int Pick()
        {
            std::vector<SlotCandidate> slots;
            for (const auto& save : saves)
            {
                SlotCandidate candidate;
                candidate.slot = save.first;
                candidate.timestamp = save.second.first;
                slots.push_back(candidate);
            }
            read.clear();
            return SaveLoadDecision::PickMostRecentSlot(slots, [this](int slot)
            {
                read.push_back(slot);
                return saves[slot].second;
            }, &rule);
        }
    };
}

int main()
{
    {
        Slots s;
        // Like a real save: autosave slots a few minutes apart, slot 0 the newest; only its progress.sav is read.
        s.saves = {{0, {1793017603u, 11700}}, {1, {1793017012u, 11100}}, {5, {1793017570u, 11690}}};
        assert(s.Pick() == 0 && s.rule == SlotRule::ByDate && s.read == std::vector<int>({0}));
        // An older save was loaded: slot 2 is newer by time, slot 4 still has more playtime.
        s.saves = {{2, {2000u, 9000}}, {4, {1000u, 12000}}};
        assert(s.Pick() == 2 && s.rule == SlotRule::ByDate);
        // A slot without a time (an old copy) does not make the playtime decide for every slot.
        s.saves = {{2, {2000u, 9000}}, {4, {0u, 12000}}};
        assert(s.Pick() == 2 && s.rule == SlotRule::ByDate && s.read == std::vector<int>({2}));
        // Copies on the SD card: one with a date, two without.
        s.saves = {{0, {1795536672u, 182334}}, {1, {0u, 182100}}, {3, {0u, 182593}}};
        assert(s.Pick() == 0 && s.rule == SlotRule::ByDate);
        // The newest is not a save (cut short, corrupted): the next one by date.
        s.saves = {{0, {3000u, 0}}, {1, {2000u, 500}}, {2, {1000u, 600}}};
        assert(s.Pick() == 1 && s.read == std::vector<int>({0, 1}));
        // The same time: the playtime breaks the tie; the same playtime too: the higher slot.
        s.saves = {{1, {2000u, 500}}, {2, {2000u, 400}}, {3, {1000u, 900}}};
        assert(s.Pick() == 1);
        s.saves = {{1, {2000u, 500}}, {2, {2000u, 500}}};
        assert(s.Pick() == 2);
        // No time anywhere: the playtime (the higher slot on a tie).
        s.saves = {{1, {0u, 100}}, {3, {0u, 200}}, {4, {0u, 200}}};
        assert(s.Pick() == 4 && s.rule == SlotRule::ByPlaytime);
        // No dated slot is a save: the undated ones by playtime.
        s.saves = {{0, {3000u, 0}}, {2, {0u, 50}}};
        assert(s.Pick() == 2 && s.rule == SlotRule::ByPlaytime);
        // A caption.sav without its progress.sav, and no save at all.
        s.saves = {{0, {3000u, 0}}};
        assert(s.Pick() == -1 && s.rule == SlotRule::None);
        s.saves.clear();
        assert(s.Pick() == -1 && s.rule == SlotRule::None);
    }
    assert(SaveLoadDecision::ResolveProfilePicker(true, true) == SaveLoadDecision::ProfilePickerStatus::Selected);
    assert(SaveLoadDecision::ResolveProfilePicker(true, false) == SaveLoadDecision::ProfilePickerStatus::NotSelected);
    assert(SaveLoadDecision::ResolveProfilePicker(false, true) == SaveLoadDecision::ProfilePickerStatus::Error);
    assert(SaveLoadDecision::MountStatus::NotSelected != SaveLoadDecision::MountStatus::NoSave);
}
