#include "ManualProgress.h"

#include <algorithm>
#include <fstream>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>

#include "App.h"

namespace
{
    const char* Header = "TOTK_COMPANION_MANUAL_PROGRESS";
    // A new type of object raises it: a release without the type then leaves the file as it is.
    const int Version = 1;
    const char* FilePath = APP_FOLDER "/manual_progress.dat";
    std::vector<ManualProgress::Entry> entries;
    bool dirty = false;
    bool preserveFutureFile = false;

    bool SameKey(const ManualProgress::Entry& entry, const ManualProgress::Context& context,
                 Data::ObjectType type, uint64_t key)
    {
        return entry.context.profileId1 == context.profileId1 && entry.context.profileId2 == context.profileId2 &&
               entry.type == type && entry.key == key;
    }

    bool ParseVersion(const std::string& line, int& version)
    {
        std::istringstream parser(line);
        return static_cast<bool>(parser >> version) && (parser >> std::ws).eof();
    }

    bool ParseEntry(const std::string& line, ManualProgress::Entry& entry)
    {
        std::istringstream parser(line);
        int type = 0;
        if (!(parser >> entry.context.profileId1 >> entry.context.profileId2 >> type >> entry.key) ||
            !(parser >> std::ws).eof() || type < 0 || type >= static_cast<int>(Data::ObjectType::Count))
            return false;
        entry.type = static_cast<Data::ObjectType>(type);
        return true;
    }

    void RemoveCarriageReturn(std::string& line)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
    }
}

ManualProgress::LoadResult ManualProgress::Load(std::istream& input)
{
    std::string header;
    if (!std::getline(input, header))
        return LoadResult::Invalid;
    RemoveCarriageReturn(header);
    if (header != Header)
        return LoadResult::Invalid;

    std::string versionLine;
    int version = 0;
    if (!std::getline(input, versionLine))
        return LoadResult::Invalid;
    RemoveCarriageReturn(versionLine);
    if (!ParseVersion(versionLine, version))
        return LoadResult::Invalid;
    if (version > Version)
    {
        preserveFutureFile = true;
        return LoadResult::FutureVersion;
    }
    if (version < 1)
        return LoadResult::Invalid;

    std::vector<Entry> parsedEntries;
    std::string line;
    while (std::getline(input, line))
    {
        RemoveCarriageReturn(line);
        Entry entry;
        if (!ParseEntry(line, entry))
            return LoadResult::Invalid;
        if (std::find_if(parsedEntries.begin(), parsedEntries.end(), [&](const Entry& existing)
        {
            return SameKey(existing, entry.context, entry.type, entry.key);
        }) == parsedEntries.end())
            parsedEntries.push_back(entry);
    }
    if (!input.eof())
        return LoadResult::Invalid;

    entries = std::move(parsedEntries);
    dirty = false;
    preserveFutureFile = false;
    return LoadResult::Current;
}

bool ManualProgress::Save(std::ostream& output)
{
    output << Header << '\n' << Version << '\n';
    for (const Entry& entry : entries)
        output << entry.context.profileId1 << ' ' << entry.context.profileId2 << ' '
               << static_cast<int>(entry.type) << ' ' << entry.key << '\n';
    return static_cast<bool>(output);
}

void ManualProgress::Clear()
{
    entries.clear();
    dirty = false;
}

bool ManualProgress::MarkFound(const Context& context, Data::ObjectType type, uint64_t key)
{
    if (!CanPersist() || static_cast<int>(type) < 0 || type >= Data::ObjectType::Count || key == 0 ||
        IsMarkedFound(context, type, key))
        return false;
    Entry entry;
    entry.context = context;
    entry.type = type;
    entry.key = key;
    entries.push_back(entry);
    dirty = true;
    return true;
}

bool ManualProgress::IsMarkedFound(const Context& context, Data::ObjectType type, uint64_t key)
{
    return std::find_if(entries.begin(), entries.end(), [&](const Entry& entry)
    {
        return SameKey(entry, context, type, key);
    }) != entries.end();
}

bool ManualProgress::ConfirmFromSave(const Context& context, Data::ObjectType type, uint64_t key)
{
    const size_t before = entries.size();
    entries.erase(std::remove_if(entries.begin(), entries.end(), [&](const Entry& entry)
    {
        return SameKey(entry, context, type, key);
    }), entries.end());
    const bool changed = entries.size() != before;
    dirty = dirty || changed;
    return changed;
}

bool ManualProgress::IsDirty()
{
    return dirty;
}

bool ManualProgress::CanPersist()
{
    return !preserveFutureFile;
}

bool ManualProgress::Flush()
{
    if (!dirty)
        return true;
    if (!CanPersist())
        return false;
    std::ofstream output(FilePath);
    if (!output.is_open() || !Save(output))
        return false;
    dirty = false;
    return true;
}

ManualProgress::State ManualProgress::CaptureState()
{
    State state;
    state.entries = entries;
    state.dirty = dirty;
    return state;
}

void ManualProgress::RestoreState(const State& state)
{
    entries = state.entries;
    dirty = state.dirty;
}

const std::vector<ManualProgress::Entry>& ManualProgress::Entries()
{
    return entries;
}
