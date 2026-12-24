#include "LiveGameData.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
    namespace Layout = LiveGameData::Layout;
    using LiveGameData::Memory;
    using LiveGameData::Report;

    constexpr size_t ChunkSize = 0x10000;
    constexpr uint32_t MostRecords = 1u << 20; // the ids are 130,375
    constexpr uint32_t MostElements = 4096;    // of a list of the pouch: 510 at most

    const char* const KindNames[LiveGameData::KindCount] = {
        "Bool", "BoolArray", "Int", "IntArray", "Float", "FloatArray", "Enum", "EnumArray", "Vector2", "Vector2Array", "Vector3",
        "Vector3Array", "String16", "String16Array", "String32", "String32Array", "String64", "String64Array", "Binary",
        "BinaryArray", "UInt", "UIntArray", "Int64", "Int64Array", "UInt64", "UInt64Array", "WString16", "WString16Array",
        "WString32", "WString32Array", "WString64", "WString64Array"};

    template <typename T>
    T Get(const uint8_t* bytes)
    {
        T value;
        std::memcpy(&value, bytes, sizeof(value));
        return value;
    }

    void Append(std::string& text, const char* format, ...) __attribute__((format(printf, 2, 3)));
    void Append(std::string& text, const char* format, ...)
    {
        char buffer[200];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(buffer, sizeof(buffer), format, arguments);
        va_end(arguments);
        text += buffer;
    }

    struct Block
    {
        const char* name;
        uint32_t count, slots;
        uint64_t records, names;
    };

    class Reader
    {
    public:
        Reader(Memory& memory, uint64_t mainBase, Report& report) : m_Memory(memory), m_Main(mainBase), m_Report(report) {}

        // The first thing that went wrong is the one told; the log has them all.
        bool Fail(const std::string& what)
        {
            m_Report.details += "FAILED: " + what + "\n";
            if (m_Report.error.empty())
                m_Report.error = what;
            return false;
        }

        bool ReadManager()
        {
            uint64_t manager = 0;
            if (!m_Memory.Read(m_Main + Layout::Manager, &manager, sizeof(manager)))
                return Fail("the game's data manager could not be read");
            Append(m_Report.details, "manager at %llx\n", static_cast<unsigned long long>(manager));
            if (manager == 0)
                return Fail("the game is still starting");
            if ((manager & 7) != 0 || !m_Memory.Read(manager, m_Manager, sizeof(m_Manager)))
                return Fail("the game's data manager is not where it should be");
            return true;
        }

        Block At(int kind) const
        {
            const uint8_t* const at = m_Manager + Layout::FirstBlock + static_cast<size_t>(kind) * Layout::BlockSize;
            return {KindNames[kind], Get<uint32_t>(at + Layout::BlockCount), Get<uint32_t>(at + Layout::BlockSlots),
                    Get<uint64_t>(at + Layout::BlockRecords), Get<uint64_t>(at + Layout::BlockNames)};
        }

        // What each block says, one line each
        void DescribeBlocks()
        {
            for (int kind = 0; kind < LiveGameData::KindCount; ++kind)
            {
                const Block block = At(kind);
                uint64_t vtable = 0;
                const bool readable = block.records != 0 && m_Memory.Read(block.records, &vtable, sizeof(vtable));
                Append(m_Report.details, "%s: %u flags, %u slots, records %llx, names %llx, ", block.name, block.count, block.slots,
                       static_cast<unsigned long long>(block.records), static_cast<unsigned long long>(block.names));
                if (readable && InMain(vtable))
                    Append(m_Report.details, "vtable main+%llx\n", static_cast<unsigned long long>(vtable - m_Main));
                else
                    Append(m_Report.details, "no vtable (%llx)\n", static_cast<unsigned long long>(vtable));
            }
        }

        // The first bytes of what was read, to see from the log what is different
        void Dump()
        {
            for (const int kind : {LiveGameData::Bool, LiveGameData::Int})
            {
                const Block block = At(kind);
                const std::string name = block.name;
                DumpBytes(name + " block", m_Manager + Layout::FirstBlock + static_cast<size_t>(kind) * Layout::BlockSize, Layout::BlockSize);
                DumpAt(name + " records", block.records);
                DumpAt(name + " names", block.names);
            }
            DumpAt("ids", Get<uint64_t>(m_Manager + Layout::IdRecords));
        }

        // The flags with a value each: `visit` gets the hash and the 32 bits a save would have
        template <typename Visit>
        bool ReadValues(int kind, size_t recordSize, size_t valueAt, Visit visit)
        {
            const Block block = At(kind);
            std::vector<uint32_t> hashes;
            if (!ReadNames(block, hashes))
                return false;
            uint64_t vtable = 0;
            const bool whole = ReadRecords(block.records, block.count, recordSize, [&](uint32_t index, const uint8_t* record) {
                const uint64_t first = Get<uint64_t>(record);
                if (index == 0)
                    vtable = first;
                if (first != vtable || !InMain(first))
                    return Fail(std::string("a record of ") + block.name + " is not one");
                visit(hashes[index], kind == LiveGameData::Bool ? record[valueAt] & 1u : Get<uint32_t>(record + valueAt));
                return true;
            });
            if (!whole)
                return Fail(std::string("the flags of type ") + block.name + " could not be read");
            m_Report.records[kind] = static_cast<int>(block.count);
            Append(m_Report.details, "read %u of %s\n", block.count, block.name);
            return true;
        }

        // The bits of a list of 32 flags at most
        bool ReadBits(uint32_t hash, uint32_t& bits)
        {
            uint8_t record[Layout::ListRecord];
            if (!FindRecord(LiveGameData::BoolArray, hash, record, sizeof(record)))
                return false;
            const uint32_t count = Get<uint32_t>(record + Layout::ListCount);
            uint8_t bytes[4] = {};
            if (count == 0 || count > 32 || !m_Memory.Read(Get<uint64_t>(record + Layout::ListCount + 8), bytes, (count + 7) / 8))
                return Fail("a list of flags could not be read");
            bits = Get<uint32_t>(bytes);
            return true;
        }

        bool ReadVector3(uint32_t hash, float values[3])
        {
            uint8_t record[Layout::Vector3Record];
            if (!FindRecord(LiveGameData::Vector3, hash, record, sizeof(record)))
                return false;
            std::memcpy(values, record + Layout::Vector3Value, 12);
            return true;
        }

        bool ReadInts(uint32_t hash, std::vector<int32_t>& values)
        {
            uint8_t record[Layout::ListRecord];
            if (!FindRecord(LiveGameData::IntArray, hash, record, sizeof(record)))
                return false;
            const uint32_t count = Get<uint32_t>(record + Layout::ListCount);
            if (count == 0 || count > MostElements)
                return Fail("a list of numbers has " + std::to_string(count));
            values.assign(count, 0);
            if (!m_Memory.Read(Get<uint64_t>(record + Layout::ListCount + 8), values.data(), values.size() * 4))
                return Fail("a list of numbers could not be read");
            return true;
        }

        bool ReadTexts(uint32_t hash, std::vector<std::string>& texts)
        {
            uint8_t record[Layout::TextsRecord];
            if (!FindRecord(LiveGameData::String64Array, hash, record, sizeof(record)))
                return false;
            const uint32_t count = Get<uint32_t>(record + Layout::TextsCount);
            if (count == 0 || count > MostElements)
                return Fail("a list of texts has " + std::to_string(count));
            const uint64_t start = Get<uint64_t>(record + Layout::TextsCount + 8);
            texts.clear();
            texts.reserve(count);
            const bool whole = ReadRecords(start, count, Layout::TextSize, [&](uint32_t index, const uint8_t* text) {
                // Each says where its own characters are: right after
                if (Get<uint64_t>(text) != start + index * Layout::TextSize + Layout::TextStart)
                    return Fail("a text of a list is not one");
                const char* const characters = reinterpret_cast<const char*>(text + Layout::TextStart);
                texts.emplace_back(characters, strnlen(characters, Layout::TextSize - Layout::TextStart));
                return true;
            });
            return whole || Fail("a list of texts could not be read");
        }

        bool ReadIds(std::unordered_set<uint64_t>& ids)
        {
            const uint32_t count = Get<uint32_t>(m_Manager + Layout::IdCount);
            const uint64_t start = Get<uint64_t>(m_Manager + Layout::IdRecords);
            Append(m_Report.details, "ids: %u at %llx\n", count, static_cast<unsigned long long>(start));
            if (count == 0 || count > MostRecords || start == 0 || (start & 7) != 0)
                return Fail("the list of ids is not one");
            uint64_t last = 0;
            const bool whole = ReadRecords(start, count, Layout::IdRecord, [&](uint32_t index, const uint8_t* record) {
                const uint64_t id = Get<uint64_t>(record);
                if (index > 0 && id <= last) // the game looks an id up by halves
                    return Fail("the list of ids is not in order");
                last = id;
                if (record[Layout::IdValue] & 1)
                    ids.insert(id);
                return true;
            });
            m_Report.ids = static_cast<int>(count);
            return whole || Fail("the list of ids could not be read");
        }

        // Where Link is right now; false while the game has no such object
        bool ReadLink(float position[3])
        {
            uint64_t at = 0;
            return m_Memory.Read(m_Main + Layout::LinkObject, &at, sizeof(at)) && at != 0 &&
                   m_Memory.Read(at + Layout::LinkPosition, position, 12) && SaveParser::IsPlausiblePosition(position);
        }

        // The map he is on, as a save names it; empty when the game does not say
        std::string ReadMapName()
        {
            std::string name;
            if (!ReadName(Layout::MapName, name) || !name.empty())
                return name;
            // In a shrine: the name two of the three have
            std::string names[3];
            for (int i = 0; i < 3; ++i)
                ReadName(Layout::ShrineNames[i], names[i]);
            const std::string& shrine = names[0] == names[1] || names[0] == names[2] ? names[0] : names[1] == names[2] ? names[1] : name;
            return shrine.compare(0, 7, "Dungeon") == 0 ? shrine : name;
        }

    private:
        bool ReadName(const Layout::Text& text, std::string& name)
        {
            uint64_t at = 0;
            char characters[Layout::MapNameSize + 1] = {};
            if (!m_Memory.Read(m_Main + text.object, &at, sizeof(at)) || at == 0 ||
                !m_Memory.Read(at + text.offset, characters, Layout::MapNameSize))
                return false;
            name = characters;
            return true;
        }

        void DumpBytes(const std::string& name, const uint8_t* bytes, size_t size)
        {
            m_Report.details += name + ":";
            for (size_t i = 0; i < size; ++i)
                Append(m_Report.details, i % 8 == 0 ? " %02x" : "%02x", bytes[i]);
            m_Report.details += "\n";
        }

        void DumpAt(const std::string& name, uint64_t address)
        {
            uint8_t bytes[0x60];
            if (address != 0 && m_Memory.Read(address, bytes, sizeof(bytes)))
                DumpBytes(name, bytes, sizeof(bytes));
            else
                m_Report.details += name + ": unreadable\n";
        }

        bool InMain(uint64_t address) const
        {
            return address >= m_Main && address < m_Main + Layout::MainSpan;
        }

        // Records one after another, some at a time. `visit` gets each with its number, and stops it with false.
        template <typename Visit>
        bool ReadRecords(uint64_t start, uint32_t count, size_t size, Visit visit)
        {
            const uint32_t most = static_cast<uint32_t>(ChunkSize / size);
            m_Chunk.resize(ChunkSize);
            for (uint32_t first = 0; first < count; first += most)
            {
                const uint32_t some = std::min(most, count - first);
                if (!m_Memory.Read(start + static_cast<uint64_t>(first) * size, m_Chunk.data(), some * size))
                    return false;
                for (uint32_t i = 0; i < some; ++i)
                    if (!visit(first + i, m_Chunk.data() + i * size))
                        return false;
            }
            return true;
        }

        // The hash of the name of each record of a block
        bool ReadNames(const Block& block, std::vector<uint32_t>& hashes)
        {
            if (block.count == 0 || block.count > MostRecords || block.slots < block.count || block.slots > block.count * 8 + 64 ||
                block.records == 0 || (block.records & 7) != 0 || block.names == 0 || (block.names & 3) != 0)
                return Fail(std::string("the flags of type ") + block.name + " are not where they should be");
            hashes.assign(block.count, 0);
            uint32_t named = 0;
            const bool whole = ReadRecords(block.names, block.slots, 8, [&](uint32_t, const uint8_t* pair) {
                const uint32_t hash = Get<uint32_t>(pair), index = Get<uint32_t>(pair + 4);
                if (hash == 0)
                    return true;
                if (index >= block.count || hashes[index] != 0)
                    return false;
                hashes[index] = hash;
                ++named;
                return true;
            });
            if (!whole || named != block.count)
                return Fail(std::string("the names of the flags of type ") + block.name + " could not be read (" + std::to_string(named) +
                            " of " + std::to_string(block.count) + ")");
            return true;
        }

        // The record of one flag, looked for the way the game does
        bool FindRecord(int kind, uint32_t hash, uint8_t* record, size_t size)
        {
            const Block block = At(kind);
            if (block.count == 0 || block.slots == 0 || block.records == 0 || block.names == 0)
                return Fail(std::string("the flags of type ") + block.name + " are not where they should be");
            for (uint32_t i = 0, slot = hash % block.slots; i < block.slots; ++i, slot = (slot + 1) % block.slots)
            {
                uint32_t pair[2];
                if (!m_Memory.Read(block.names + static_cast<uint64_t>(slot) * 8, pair, sizeof(pair)) || pair[0] == 0)
                    break;
                if (pair[0] != hash)
                    continue;
                if (pair[1] < block.count && m_Memory.Read(block.records + static_cast<uint64_t>(pair[1]) * size, record, size) &&
                    InMain(Get<uint64_t>(record)))
                    return true;
                break;
            }
            Append(m_Report.details, "%s %08x: ", block.name, hash);
            return Fail(std::string("a flag of type ") + block.name + " was not found");
        }

        Memory& m_Memory;
        const uint64_t m_Main;
        Report& m_Report;
        uint8_t m_Manager[Layout::ManagerSize] = {};
        std::vector<uint8_t> m_Chunk;
    };
}

bool LiveGameData::Read(Memory& memory, uint64_t mainBase, SaveParser::Save& save, Report& report)
{
    report = Report();
    Reader reader(memory, mainBase, report);
    if (!reader.ReadManager())
        return false;

    SaveParser::Save read;
    read.flags.reserve(32768);
    const auto keep = [&read](uint32_t hash, uint32_t value) { read.flags[hash] = value; };
    // Each part is read also when one before failed, for the log.
    bool whole = reader.ReadValues(Bool, Layout::BoolRecord, Layout::BoolValue, keep);
    for (const Kind kind : {Int, Float, UInt})
        whole = reader.ReadValues(kind, Layout::NumberRecord, Layout::NumberValue, keep) && whole;
    whole = reader.ReadValues(Enum, Layout::EnumRecord, Layout::NumberValue, keep) && whole;
    whole = reader.ReadIds(read.ids) && whole;

    std::vector<std::string> names;
    std::vector<int32_t> counts;
    if (reader.ReadTexts(SaveParser::MaterialNamesHash, names) && reader.ReadInts(SaveParser::MaterialCountsHash, counts))
    {
        for (size_t i = 0; i < names.size() && i < counts.size(); ++i)
            SaveParser::AddMaterial(read, names[i], counts[i]);
    }
    else
        whole = false;
    if (reader.ReadTexts(SaveParser::ArmorNamesHash, names))
    {
        for (const std::string& name : names)
            SaveParser::AddArmor(read, name);
    }
    else
        whole = false;
    for (const uint32_t list : SaveParser::Lists)
        whole = reader.ReadBits(list, read.lists[list]) && whole;

    float saved[3] = {};
    whole = reader.ReadVector3(SaveParser::SavePositionHash, saved) && whole;
    read.map = reader.ReadMapName();
    const bool link = reader.ReadLink(read.position);
    read.hasPosition = !read.map.empty() && link;
    Append(report.place, "map \"%s\", Link %s, saved at %.2f, %.2f, height %.2f, %zu ids done", read.map.c_str(), link ? "there" : "not there",
           saved[0], saved[2], saved[1], read.ids.size());

    if (!whole)
    {
        reader.DescribeBlocks();
        reader.Dump();
        return false;
    }
    // At the title screen the flags are all there, with the values of a new game, and the seconds already count. There is no
    // map, and where Link saved is the place of the one of that scene: less than half a metre from 0, 0, 0 on a console. The
    // nearest of any save at hand is 75 m away.
    const bool nowhere = std::fabs(saved[0]) < 10.0f && std::fabs(saved[1]) < 10.0f && std::fabs(saved[2]) < 10.0f;
    if (read.map.empty() && (nowhere || read.ids.empty()))
    {
        report.details += report.place + "\n";
        return reader.Fail("the game has no save open yet");
    }
    read.playtime = read.Value(SaveParser::PlaytimeHash);
    read.rupees = static_cast<int>(std::min(read.Value(SaveParser::RupeesHash), 999999u));
    save = std::move(read);
    report.ok = true;
    return true;
}
