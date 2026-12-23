#include <cassert>
#include <sstream>
#include <string>

#include "ManualProgress.h"

int main()
{
    using namespace ManualProgress;
    using Data::ObjectType;
    const Context one = {1, 2}, other = {3, 4};
    const uint64_t big = 17027564096477698406ull; // an id of the save's list takes 64 bits

    Clear();
    assert(MarkFound(one, ObjectType::HiddenKorok, 100));
    assert(!MarkFound(one, ObjectType::HiddenKorok, 100)); // already
    assert(MarkFound(other, ObjectType::HiddenKorok, 100));
    assert(MarkFound(one, ObjectType::SagesWill, big));
    assert(IsMarkedFound(one, ObjectType::SagesWill, big) && !IsMarkedFound(other, ObjectType::SagesWill, big));
    assert(!IsMarkedFound(one, ObjectType::Shrine, 100));

    std::stringstream file;
    assert(Save(file));
    assert(file.str() == "TOTK_COMPANION_MANUAL_PROGRESS\n2\n1 2 0 100\n3 4 0 100\n1 2 15 17027564096477698406\n");
    Clear();
    assert(Entries().empty());
    assert(Load(file) == LoadResult::Current && Entries().size() == 3 && !IsDirty());
    assert(IsMarkedFound(one, ObjectType::SagesWill, big));

    // The save has it now: only the mark of that profile goes
    assert(ConfirmFromSave(one, ObjectType::HiddenKorok, 100) && IsDirty());
    assert(!ConfirmFromSave(one, ObjectType::HiddenKorok, 100));
    assert(!IsMarkedFound(one, ObjectType::HiddenKorok, 100) && IsMarkedFound(other, ObjectType::HiddenKorok, 100));

    // A broken file changes nothing
    const size_t count = Entries().size();
    for (const char* text : {"something else\n1\n", "TOTK_COMPANION_MANUAL_PROGRESS\n", "TOTK_COMPANION_MANUAL_PROGRESS\n0\n",
                             "TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 0\n", "TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 0 100 more\n",
                             "TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 23 100\n", "TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 -1 100\n",
                             "TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 0 100\nbroken\n1 2 0 200\n"})
    {
        std::stringstream broken(text);
        assert(Load(broken) == LoadResult::Invalid && Entries().size() == count && CanPersist());
    }

    // That of 0.1.0, from before the types of the files on the SD card
    std::stringstream older("TOTK_COMPANION_MANUAL_PROGRESS\n1\n1 2 0 100\n");
    assert(Load(older) == LoadResult::Current && Entries().size() == 1);

    // That of a later version stays as it is
    std::stringstream future("TOTK_COMPANION_MANUAL_PROGRESS\n3\n");
    assert(Load(future) == LoadResult::FutureVersion && !CanPersist());
    assert(!MarkFound(one, ObjectType::Well, 300));
}
