#include "SaveParser.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    constexpr size_t CaptionTableEnd = 0x1000;

    uint32_t ReadU32(const uint8_t* data, size_t offset)
    {
        return static_cast<uint32_t>(data[offset]) | (static_cast<uint32_t>(data[offset + 1]) << 8) |
               (static_cast<uint32_t>(data[offset + 2]) << 16) | (static_cast<uint32_t>(data[offset + 3]) << 24);
    }

    uint64_t ReadU64(const uint8_t* data, size_t offset)
    {
        return ReadU32(data, offset) | (static_cast<uint64_t>(ReadU32(data, offset + 4)) << 32);
    }

    // A text of an array of the pouch; empty past its end or for a place with nothing
    std::string PouchText(const uint8_t* data, size_t size, size_t array, uint32_t index)
    {
        constexpr size_t Length = 64;
        const size_t at = array + 4 + index * Length;
        if (array < SaveParser::TableStart || at + Length > size || index >= ReadU32(data, array))
            return std::string();
        const char* const text = reinterpret_cast<const char*>(data + at);
        return std::string(text, strnlen(text, Length));
    }

    void ReadPouch(const uint8_t* data, size_t size, SaveParser::Save& save)
    {
        constexpr uint32_t MostPlaces = 1000; // of 510 and 300
        const size_t names = save.Value(SaveParser::MaterialNamesHash), counts = save.Value(SaveParser::MaterialCountsHash);
        for (uint32_t i = 0; i < MostPlaces; ++i)
        {
            const std::string code = PouchText(data, size, names, i);
            if (!code.empty() && counts >= SaveParser::TableStart && counts + 8 + i * 4 <= size && i < ReadU32(data, counts))
                SaveParser::AddMaterial(save, code, static_cast<int>(ReadU32(data, counts + 4 + i * 4)));
        }
        const size_t armor = save.Value(SaveParser::ArmorNamesHash);
        for (uint32_t i = 0; i < MostPlaces; ++i)
            SaveParser::AddArmor(save, PouchText(data, size, armor, i));
    }

    uint32_t Rotate(uint32_t value, int bits)
    {
        return (value << bits) | (value >> (32 - bits));
    }

    // The table: every pair up to the one of SaveTypeHash, whose value goes to `last`. False without that one, or when
    // the table is not as long as the file says.
    bool ReadTable(const uint8_t* data, size_t size, std::unordered_map<uint32_t, uint32_t>& flags, uint32_t& last)
    {
        if (data == nullptr || size < SaveParser::TableStart + 8 || ReadU32(data, 0) != SaveParser::Magic)
            return false;
        const size_t end = ReadU32(data, 8); // where the data after the table starts
        if (end < SaveParser::TableStart + 8 || end > size || (end - SaveParser::TableStart) % 8 != 0)
            return false;
        flags.clear();
        flags.reserve((end - SaveParser::TableStart) / 8);
        for (size_t offset = SaveParser::TableStart; offset + 8 <= end; offset += 8)
        {
            const uint32_t hash = ReadU32(data, offset), value = ReadU32(data, offset + 4);
            if (hash == SaveParser::SaveTypeHash)
            {
                last = value;
                return true;
            }
            flags[hash] = value;
        }
        return false;
    }
}

uint32_t SaveParser::Hash(const std::string& name)
{
    constexpr uint32_t C1 = 0xcc9e2d51, C2 = 0x1b873593;
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(name.data());
    const size_t blocks = name.size() / 4;
    uint32_t hash = 0;
    for (size_t i = 0; i < blocks; ++i)
    {
        hash ^= Rotate(ReadU32(bytes, i * 4) * C1, 15) * C2;
        hash = Rotate(hash, 13) * 5 + 0xe6546b64;
    }
    uint32_t tail = 0;
    for (size_t i = name.size(); i > blocks * 4; --i)
        tail = (tail << 8) | bytes[i - 1];
    hash ^= Rotate(tail * C1, 15) * C2; // nothing when the name is of whole blocks
    hash ^= static_cast<uint32_t>(name.size());
    hash = (hash ^ (hash >> 16)) * 0x85ebca6b;
    hash = (hash ^ (hash >> 13)) * 0xc2b2ae35;
    return hash ^ (hash >> 16);
}

uint32_t SaveParser::Save::Value(uint32_t hash) const
{
    const auto flag = flags.find(hash);
    return flag == flags.end() ? 0 : flag->second;
}

void SaveParser::AddMaterial(Save& save, const std::string& code, int count)
{
    if (!code.empty())
        save.materials[code] += std::max(0, count);
}

void SaveParser::AddArmor(Save& save, std::string code)
{
    if (code.size() > 2 && code.compare(code.size() - 2, 2, "_B") == 0) // with its hood down
        code.resize(code.size() - 2);
    if (!code.empty())
        save.armor.insert(Hash("IsGet." + code));
}

bool SaveParser::IsPlausiblePosition(const float position[3])
{
    for (int i = 0; i < 3; ++i)
        if (!std::isfinite(position[i]))
            return false;
    // The map spans about -6000..6000 (x) and -5000..5000 (z); the sky goes up to about 3000 m, the Depths to -1000.
    return std::fabs(position[0]) <= 7000.0f && std::fabs(position[2]) <= 6000.0f &&
           std::fabs(position[1]) <= 5000.0f && (position[0] != 0.0f || position[2] != 0.0f);
}

bool SaveParser::Parse(const uint8_t* data, size_t size, Save& save, std::string& error)
{
    Save read;
    uint32_t list = 0;
    if (!ReadTable(data, size, read.flags, list))
    {
        error = "not a whole progress.sav (" + std::to_string(size) + " bytes)";
        return false;
    }
    read.playtime = read.Value(PlaytimeHash);
    if (read.playtime == 0)
    {
        error = "no playtime";
        return false;
    }
    // The ids of the things done, up to the first empty one. They are the last data the app reads: a file cut short
    // before their end is not whole.
    size_t offset = list;
    while (offset >= TableStart && offset + 8 <= size && ReadU64(data, offset) != 0)
    {
        read.ids.insert(ReadU64(data, offset));
        offset += 8;
    }
    if (offset < TableStart || offset + 8 > size)
    {
        error = "cut short (" + std::to_string(size) + " bytes)";
        return false;
    }
    const size_t place = read.Value(SavePositionHash);
    if (place >= TableStart && place + 12 <= size)
    {
        for (int i = 0; i < 3; ++i)
        {
            const uint32_t bits = ReadU32(data, place + i * 4);
            std::memcpy(&read.position[i], &bits, sizeof(bits));
        }
        read.hasPosition = IsPlausiblePosition(read.position);
    }
    const size_t map = read.Value(MapNameHash);
    if (map >= TableStart && map + 16 <= size)
        read.map.assign(reinterpret_cast<const char*>(data + map), strnlen(reinterpret_cast<const char*>(data + map), 16));
    read.rupees = static_cast<int>(std::min(read.Value(RupeesHash), 999999u));
    ReadPouch(data, size, read);
    for (const uint32_t flags : Lists)
    {
        const size_t at = read.Value(flags);
        if (at >= TableStart && at + 8 <= size && ReadU32(data, at) > 0 && ReadU32(data, at) <= 32)
            read.lists[flags] = ReadU32(data, at + 4);
    }
    save = std::move(read);
    return true;
}

uint32_t SaveParser::CaptionTime(const uint8_t* data, size_t size)
{
    if (data == nullptr || size < TableStart || ReadU32(data, 0) != Magic)
        return 0;
    const char* const names[] = {"Year", "Month", "Day", "Hour", "Minute"};
    const int lowest[] = {2023, 1, 1, 0, 0}, highest[] = {2100, 12, 31, 23, 59};
    int date[5];
    for (int i = 0; i < 5; ++i)
    {
        // Its table has a few dozen pairs; the data after it (the picture) is not looked at.
        const uint32_t hash = Hash(std::string("CaptionData.Date.") + names[i]);
        size_t offset = TableStart;
        while (offset + 8 <= size && offset < CaptionTableEnd && ReadU32(data, offset) != hash)
            offset += 8;
        if (offset + 8 > size || offset >= CaptionTableEnd)
            return 0;
        date[i] = static_cast<int32_t>(ReadU32(data, offset + 4));
        if (date[i] < lowest[i] || date[i] > highest[i])
            return 0;
    }
    // Days since 1970 of a date of our calendar, the year starting in March
    const int year = date[0] - (date[1] <= 2), month = (date[1] + 9) % 12;
    const int64_t days = 365ll * year + year / 4 - year / 100 + year / 400 + (153 * month + 2) / 5 + date[2] - 1 - 719468;
    return static_cast<uint32_t>(days * 86400 + date[3] * 3600 + date[4] * 60);
}
