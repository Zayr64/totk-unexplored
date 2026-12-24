#include "Places.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>

#include "DataFileEnd.h"
#include "Quests.h"
#include "TextTable.h"

namespace
{
    struct Spot
    {
        int16_t x, z;
    };

    std::vector<Spot> s_Spots;
    std::vector<uint64_t> s_Ids;
    std::vector<std::string> s_Keys;
    std::unordered_map<std::string, int> s_KeyOf;
    std::vector<std::vector<Places::Group>> s_Groups; // of each key
    std::vector<std::string> s_Caves(1);
    std::vector<Quests::Condition> s_Whens(1);
    const std::string s_NoCave;

    void Clear()
    {
        s_Spots.clear();
        s_Ids.clear();
        s_Keys.clear();
        s_KeyOf.clear();
        s_Groups.clear();
        s_Caves.assign(1, std::string());
        s_Whens.assign(1, Quests::Condition());
    }

    // "x,z x,z" or "x,z,id x,z,id", walked without making a text of each: there are over 50,000
    bool ReadSpots(const char* at, const char* end, Places::Group& group)
    {
        group.first = static_cast<uint32_t>(s_Spots.size());
        group.firstId = static_cast<uint32_t>(s_Ids.size());
        while (at < end)
        {
            char* next = nullptr;
            const long x = std::strtol(at, &next, 10);
            if (next == at || *next != ',')
                return false;
            at = next + 1;
            const long z = std::strtol(at, &next, 10);
            if (next == at || std::labs(x) > 6000 || std::labs(z) > 6000)
                return false;
            at = next;
            s_Spots.push_back({static_cast<int16_t>(x), static_cast<int16_t>(z)});
            const bool hasId = *at == ',';
            if (hasId)
            {
                const char* const digits = ++at;
                s_Ids.push_back(std::strtoull(digits, &next, 10));
                if (next == digits || s_Ids.back() == 0)
                    return false;
                at = next;
            }
            ++group.count;
            if (group.count == 1)
                group.hasIds = hasId;
            if (hasId != group.hasIds || (at < end && *at != ' '))
                return false;
            ++at;
        }
        return group.count > 0;
    }

    bool ReadIndex(const std::string& text, size_t most, int& value)
    {
        uint32_t number = 0;
        if (!TextTable::ReadHash(text, number) || number >= most)
            return false;
        value = static_cast<int>(number);
        return true;
    }

    bool ReadLine(const std::string& line)
    {
        // Up to the places of a group, which are the last field
        std::vector<std::string> fields;
        size_t start = 0;
        const size_t most = line.compare(0, 3, "at\t") == 0 ? 7 : 3;
        while (fields.size() < most)
        {
            const size_t end = line.find('\t', start);
            fields.push_back(line.substr(start, end == std::string::npos ? end : end - start));
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        int index = 0;
        if (fields[0] == "cave" && fields.size() == 3 && ReadIndex(fields[1], s_Caves.size() + 1, index) && index == static_cast<int>(s_Caves.size()))
        {
            s_Caves.push_back(fields[2]);
            return true;
        }
        if (fields[0] == "when" && fields.size() == 3 && ReadIndex(fields[1], s_Whens.size() + 1, index) && index == static_cast<int>(s_Whens.size()))
        {
            Quests::Condition condition;
            const bool read = Quests::ReadCondition(fields[2], condition);
            s_Whens.push_back(read ? condition : Quests::Condition()); // the numbers after it stay right
            return read;
        }
        Places::Group group;
        int layer = 0, once = 0;
        if (fields[0] != "at" || fields.size() != 7 || fields[1].empty() || !ReadIndex(fields[2], Data::LayerCount, layer) ||
            !ReadIndex(fields[3], s_Caves.size(), group.cave) || !ReadIndex(fields[4], 100, group.family) ||
            !ReadIndex(fields[5], 2, once) || !ReadIndex(fields[6], s_Whens.size(), group.when))
            return false;
        group.layer = static_cast<Data::Layer>(layer);
        group.once = once != 0;
        const size_t spots = s_Spots.size(), ids = s_Ids.size();
        if (!ReadSpots(line.data() + start, line.data() + line.size(), group))
        {
            s_Spots.resize(spots);
            s_Ids.resize(ids);
            return false;
        }
        const auto added = s_KeyOf.insert({fields[1], static_cast<int>(s_Keys.size())});
        if (added.second)
        {
            s_Keys.push_back(fields[1]);
            s_Groups.push_back({});
        }
        s_Groups[added.first->second].push_back(group);
        return true;
    }
}

bool Places::Parse(const std::string& text, std::string& note)
{
    Clear();
    const DataFileEnd::Result end = DataFileEnd::Check(text.data(), text.size());
    char described[96];
    DataFileEnd::Describe(end, described, sizeof(described));
    note = described;
    const std::string header = "# TOTK_COMPANION_PLACES 1";
    if (text.compare(0, header.size(), header) != 0)
    {
        note = "not a TOTK_COMPANION_PLACES 1 file";
        return false;
    }
    if (end.status != DataFileEnd::Status::Complete)
        return false;
    int bad = 0;
    std::string line;
    for (size_t at = text.find('\n'); at != std::string::npos && at + 1 < text.size();)
    {
        const size_t next = text.find('\n', at + 1);
        line.assign(text, at + 1, (next == std::string::npos ? text.size() : next) - at - 1);
        at = next;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty() && line.compare(0, 4, "END ") != 0)
            bad += !ReadLine(line);
    }
    note += ", " + std::to_string(s_Spots.size()) + " places of " + std::to_string(s_Keys.size()) + " kinds";
    if (bad > 0)
        note += ", " + std::to_string(bad) + " lines not read";
    return !s_Spots.empty();
}

bool Places::Load(const std::string& path, std::string& note)
{
    Clear();
    std::string text;
    return TextTable::ReadFile(path, text, note) && Parse(text, note);
}

int Places::KeyCount()
{
    return static_cast<int>(s_Keys.size());
}

const std::string& Places::KeyAt(int key)
{
    return s_Keys[key];
}

int Places::FindKey(const std::string& key)
{
    const auto found = s_KeyOf.find(key);
    return found == s_KeyOf.end() ? -1 : found->second;
}

const std::vector<Places::Group>& Places::GroupsOf(int key)
{
    return s_Groups[key];
}

Places::Place Places::At(const Group& group, uint32_t index)
{
    const Spot& spot = s_Spots[group.first + index];
    Place place;
    place.layer = group.layer;
    place.x = spot.x;
    place.z = spot.z;
    place.cave = group.cave;
    return place;
}

bool Places::IsPresent(const Group& group, const SaveParser::Save& save)
{
    const Quests::Condition& when = s_Whens[group.when];
    return when.empty() || Quests::Holds(when, save);
}

Places::State Places::StateOf(const Group& group, uint32_t index, bool present, const SaveParser::Save& save)
{
    if (group.hasIds && save.ids.count(s_Ids[group.firstId + index]) != 0)
        return group.once ? State::Gone : State::Done;
    return present ? State::There : State::Absent;
}

const std::string& Places::CaveName(int cave)
{
    return cave > 0 && cave < static_cast<int>(s_Caves.size()) ? s_Caves[cave] : s_NoCave;
}

std::vector<Places::Place> Places::Of(const std::string& key, const SaveParser::Save& save)
{
    std::vector<Place> places;
    const int found = FindKey(key);
    if (found < 0)
        return places;
    for (const Group& group : s_Groups[found])
    {
        const bool present = IsPresent(group, save);
        for (uint32_t i = 0; i < group.count; ++i)
            if (StateOf(group, i, present, save) == State::There)
                places.push_back(At(group, i));
    }
    return places;
}

std::vector<Places::Cluster> Places::Together(const std::vector<Place>& places, float radius)
{
    std::vector<Cluster> clusters;
    radius = std::max(radius, 1.0f);
    const auto cell = [radius](float v) { return static_cast<int>(std::floor(v / radius)); };
    const auto key = [](int x, int z) { return static_cast<int64_t>(x) * 1000003 + z; };
    const auto distance = [](const Place& a, float x, float z) { return std::hypot(a.x - x, a.z - z); };
    const int count = static_cast<int>(places.size());
    std::unordered_map<int64_t, std::vector<int>> grid;
    for (int i = 0; i < count; ++i)
        grid[key(cell(places[i].x), cell(places[i].z))].push_back(i);
    std::vector<bool> taken(places.size(), false);
    std::vector<int> members;
    for (int i = 0; i < count; ++i)
    {
        if (taken[i])
            continue;
        members.clear();
        const int cx = cell(places[i].x), cz = cell(places[i].z);
        for (int x = cx - 1; x <= cx + 1; ++x)
            for (int z = cz - 1; z <= cz + 1; ++z)
            {
                const auto found = grid.find(key(x, z));
                if (found == grid.end())
                    continue;
                for (const int other : found->second)
                    if (!taken[other] && distance(places[other], places[i].x, places[i].z) <= radius)
                    {
                        taken[other] = true;
                        members.push_back(other);
                    }
            }
        float middleX = 0.0f, middleZ = 0.0f;
        for (const int m : members)
        {
            middleX += places[m].x / static_cast<float>(members.size());
            middleZ += places[m].z / static_cast<float>(members.size());
        }
        const int nearest = *std::min_element(members.begin(), members.end(), [&](int a, int b) {
            return distance(places[a], middleX, middleZ) < distance(places[b], middleX, middleZ);
        });
        Cluster cluster;
        cluster.at = places[nearest];
        cluster.count = static_cast<int>(members.size());
        clusters.push_back(cluster);
    }
    return clusters;
}
