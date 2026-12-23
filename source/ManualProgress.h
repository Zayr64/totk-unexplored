#pragma once

#include <cstdint>
#include <iosfwd>
#include <vector>

#include "ObjectTypes.h"

// The objects marked as found by hand while the save shown is a copy (the game open): kept until a save read with the
// game closed has them too.
namespace ManualProgress
{
    struct Context
    {
        uint64_t profileId1 = 0;
        uint64_t profileId2 = 0;
    };

    struct Entry
    {
        Context context;
        Data::ObjectType type = Data::ObjectType::HiddenKorok;
        uint64_t key = 0; // Data::Object::Key
    };

    struct State
    {
        std::vector<Entry> entries;
        bool dirty = false;
    };

    enum class LoadResult
    {
        Current,
        Invalid,
        FutureVersion
    };

    LoadResult Load(std::istream& input);
    bool Save(std::ostream& output);
    void Clear();
    bool MarkFound(const Context& context, Data::ObjectType type, uint64_t key);
    bool IsMarkedFound(const Context& context, Data::ObjectType type, uint64_t key);
    bool ConfirmFromSave(const Context& context, Data::ObjectType type, uint64_t key);
    bool IsDirty();
    bool CanPersist();
    bool Flush();
    State CaptureState();
    void RestoreState(const State& state);
    const std::vector<Entry>& Entries();
}
