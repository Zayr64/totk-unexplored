#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "LiveGameData.h"

// A running game made from a progress.sav: its memory laid out as the code of 1.2.1 reads it. The numbers are written out
// here, not taken from LiveGameData.h, so that a wrong one there is found.
class FakeTotk : public LiveGameData::Memory
{
public:
    static constexpr uint64_t PageSize = 0x1000;
    static constexpr uint64_t Main = 0x1A2B004000ULL, Heap = 0x2100001000ULL;
    static constexpr uint64_t CurrentPosition = 813530519;

    // In 4 KB pages: a read fails unless every page it touches is there, like the one of the console
    bool Read(uint64_t address, void* out, size_t size) override
    {
        uint8_t* to = static_cast<uint8_t*>(out);
        for (; size > 0;)
        {
            const auto page = m_Pages.find(address / PageSize);
            if (page == m_Pages.end())
                return false;
            const size_t from = address % PageSize, some = std::min<size_t>(size, PageSize - from);
            std::memcpy(to, page->second.data() + from, some);
            to += some;
            address += some;
            size -= some;
        }
        return true;
    }

    void Write(uint64_t address, const void* data, size_t size)
    {
        const uint8_t* from = static_cast<const uint8_t*>(data);
        for (; size > 0;)
        {
            std::vector<uint8_t>& page = m_Pages[address / PageSize];
            page.resize(PageSize);
            const size_t to = address % PageSize, some = std::min<size_t>(size, PageSize - to);
            std::memcpy(page.data() + to, from, some);
            from += some;
            address += some;
            size -= some;
        }
    }

    template <typename T>
    void Put(uint64_t address, T value) { Write(address, &value, sizeof(value)); }

    template <typename T>
    T Peek(uint64_t address)
    {
        T value = T();
        Read(address, &value, sizeof(value));
        return value;
    }

    void Unmap(uint64_t address) { m_Pages.erase(address / PageSize); }

    // GameDataMgr's block of a type, and the record of a flag of it
    uint64_t Block(int kind) const { return manager + 8 + static_cast<uint64_t>(kind) * 0x60; }
    uint64_t Record(int kind, uint32_t hash) const { return m_Records.at({kind, hash}); }

    // False when it is not a progress.sav. `moreIds`: ids that are not done, among those of the save
    bool Build(const std::vector<uint8_t>& save, int moreIds)
    {
        const auto u32 = [&save](size_t at) { uint32_t v; std::memcpy(&v, save.data() + at, 4); return v; };
        if (save.size() < 0x30 || u32(0) != 0x01020304 || u32(8) > save.size())
            return false;
        // The groups of the save: a pair with hash 0 starts one, its value is the type
        std::map<int, std::vector<std::pair<uint32_t, uint32_t>>> groups;
        int kind = -1;
        for (size_t at = 0x20; at + 8 <= u32(8); at += 8)
        {
            if (u32(at) == 0)
                kind = static_cast<int>(u32(at + 4));
            else
                groups[kind].push_back({u32(at), u32(at + 4)});
        }
        Put<uint64_t>(Main + 0x4721B98, manager);
        for (int k = 0; k < 32; ++k)
            BuildBlock(k, groups[k], save);

        // The ids: sorted, those done with byte 12 on
        std::map<uint64_t, bool> ids;
        for (size_t at = groups[32].empty() ? 0 : groups[32].front().second; at != 0 && at + 8 <= save.size(); at += 8)
        {
            uint64_t id;
            std::memcpy(&id, save.data() + at, 8);
            if (id == 0)
                break;
            ids[id] = true;
        }
        for (int i = 0; i < moreIds; ++i)
            ids.insert({(static_cast<uint64_t>(i) + 1) * 0x0001F3A5B7C9D1E3ULL, false});
        firstId = Take(ids.size() * 16);
        uint64_t at = firstId;
        for (const auto& id : ids)
        {
            Put<uint64_t>(at, id.first);
            Put<uint32_t>(at + 8, 80);
            Put<uint8_t>(at + 12, id.second ? 1 : 0);
            at += 16;
        }
        Put<uint32_t>(manager + 0xC58, static_cast<uint32_t>(ids.size()));
        Put<uint64_t>(manager + 0xC60, firstId);
        return true;
    }

    void SetLink(float x, float height, float z, const char* map)
    {
        const float position[3] = {x, height, z};
        const uint64_t link = Take(0x100), place = Take(0x400);
        Put<uint64_t>(Main + 0x4724680, link);
        Write(link + 0x58, position, sizeof(position));
        Write(Record(10, CurrentPosition) + 0x24, position, sizeof(position));
        Put<uint64_t>(Main + 0x46C0630, place);
        // In a shrine the name of the map is empty, and its own is in three other places
        const bool shrine = std::strncmp(map, "Dungeon", 7) == 0;
        if (!shrine)
            Name(place + 0x364, map);
        for (const auto& copy : ShrineNames)
        {
            const uint64_t object = Take(0x400);
            Put<uint64_t>(Main + copy.first, object);
            Name(object + copy.second, shrine ? map : "Dungeon031"); // out of it, that of the last one he was in
        }
    }

    // The title screen, as a console showed it: a Link close to 0, 0, 0, without a map, and the seconds already count
    void SetTitle()
    {
        SetLink(0.21f, -0.04f, 0.13f, "");
        for (int copy = 0; copy < 3; ++copy)
            SetShrineName(copy, "");
        SetSaved(0.21f, -0.04f, 0.13f);
        Put<uint32_t>(Record(20, 0xE573F564) + 0x1C, 2);
    }

    void SetSaved(float x, float height, float z)
    {
        const float position[3] = {x, height, z};
        Write(Record(10, 0xC884818D) + 0x24, position, sizeof(position));
        Write(Record(10, 0xC884818D) + 0x30, position, sizeof(position));
    }

    // One of the three copies of the shrine's name
    void SetShrineName(int copy, const char* name) { Name(Peek<uint64_t>(Main + ShrineNames[copy].first) + ShrineNames[copy].second, name); }

    uint64_t manager = Heap, firstId = 0;

private:
    const std::pair<uint64_t, uint64_t> ShrineNames[3] = {{0x469A820, 0x14C}, {0x46CACA8, 0x35C}, {0x4725490, 0x36C}};

    void Name(uint64_t at, const char* text)
    {
        char name[32] = {};
        std::strncpy(name, text, sizeof(name) - 1);
        Write(at, name, sizeof(name));
    }

    uint64_t Take(size_t size)
    {
        const uint64_t at = m_Next;
        m_Next += (size + 0x1F) & ~static_cast<size_t>(0xF);
        const std::vector<uint8_t> zeros(size, 0);
        Write(at, zeros.data(), size);
        return at;
    }

    void BuildBlock(int kind, std::vector<std::pair<uint32_t, uint32_t>> flags, const std::vector<uint8_t>& save)
    {
        if (kind == 0)
            flags.push_back({0x12345678, 1}); // one the game never saves
        if (kind == 10)
            flags.push_back({static_cast<uint32_t>(CurrentPosition), 0});
        static const std::map<int, size_t> sizes = {{0, 0x18}, {1, 0x40}, {2, 0x28}, {3, 0x40}, {4, 0x28}, {6, 0x38}, {7, 0x50},
                                                    {10, 0x40}, {17, 0x90}, {20, 0x28}};
        const auto known = sizes.find(kind);
        const size_t size = known == sizes.end() ? 0x40 : known->second;
        const uint32_t count = static_cast<uint32_t>(flags.size()), slots = count * 2;
        Put<uint64_t>(Block(kind), Main + 0x3800000 + kind * 0x100);
        Put<uint32_t>(Block(kind) + 0x08, count);
        if (count == 0)
            return;
        const uint64_t records = Take(count * size), names = Take(slots * 8);
        Put<uint64_t>(Block(kind) + 0x10, records);
        Put<uint64_t>(Block(kind) + 0x18, names);
        Put<uint32_t>(Block(kind) + 0x24, slots);
        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t hash = flags[i].first, value = flags[i].second;
            const uint64_t record = records + i * size;
            m_Records[{kind, hash}] = record;
            Put<uint64_t>(record, Main + 0x3900000 + kind * 0x58);
            uint32_t slot = hash % slots;
            while (Peek<uint32_t>(names + slot * 8) != 0)
                slot = (slot + 1) % slots;
            Put<uint32_t>(names + slot * 8, hash);
            Put<uint32_t>(names + slot * 8 + 4, i);
            const bool never = (kind == 0 && hash == 0x12345678) || (kind == 10 && hash == CurrentPosition);
            const uint8_t* const data = never || value >= save.size() ? nullptr : save.data() + value;
            uint32_t many = 0;
            if (data != nullptr && value + 4 <= save.size())
                std::memcpy(&many, data, 4);
            if (kind == 0)
            {
                Put<uint8_t>(record + 0x16, value != 0);
                Put<uint8_t>(record + 0x17, value != 0 && !never);
            }
            else if (kind == 2 || kind == 4 || kind == 6 || kind == 20)
            {
                Put<uint32_t>(record + 0x1C, value);
                Put<uint32_t>(record + 0x20, value);
            }
            else if (kind == 10 && data != nullptr)
            {
                Write(record + 0x24, data, 12);
                Write(record + 0x30, data, 12);
            }
            else if (kind == 1 || kind == 3)
                for (int copy = 0; copy < 2; ++copy)
                {
                    const size_t bytes = kind == 1 ? (many + 7) / 8 : many * 4;
                    const uint64_t list = Take(bytes);
                    Write(list, data + 4, bytes);
                    Put<uint32_t>(record + 0x20 + copy * 0x10, many);
                    Put<uint64_t>(record + 0x28 + copy * 0x10, list);
                }
            else if (kind == 17)
                for (int copy = 0; copy < 2; ++copy)
                {
                    const uint64_t list = Take(many * 0x50);
                    for (uint32_t t = 0; t < many; ++t)
                    {
                        Put<uint64_t>(list + t * 0x50, list + t * 0x50 + 12);
                        Put<uint32_t>(list + t * 0x50 + 8, 64);
                        Write(list + t * 0x50 + 12, data + 4 + t * 64, 64);
                    }
                    Put<uint32_t>(record + 0x70 + copy * 0x10, many);
                    Put<uint64_t>(record + 0x78 + copy * 0x10, list);
                }
        }
    }

    std::map<uint64_t, std::vector<uint8_t>> m_Pages;
    std::map<std::pair<int, uint32_t>, uint64_t> m_Records;
    uint64_t m_Next = Heap + 0x2000;
};
