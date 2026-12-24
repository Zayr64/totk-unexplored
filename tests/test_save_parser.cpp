#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "SaveParser.h"
#include "TestFile.h"

namespace
{
    void Put32(std::vector<uint8_t>& out, uint32_t value)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    }

    // A caption.sav with this date; `before`: pairs of other flags before it
    std::vector<uint8_t> Caption(int year, int month, int day, int hour, int minute, int before = 3)
    {
        std::vector<uint8_t> out;
        Put32(out, SaveParser::Magic);
        out.resize(SaveParser::TableStart, 0);
        for (int i = 0; i < before; ++i)
        {
            Put32(out, 1000 + i);
            Put32(out, 7);
        }
        const std::pair<const char*, int> parts[] = {{"Minute", minute}, {"Day", day}, {"Year", year}, {"Hour", hour}, {"Month", month}};
        for (const auto& part : parts)
        {
            Put32(out, SaveParser::Hash(std::string("CaptionData.Date.") + part.first));
            Put32(out, static_cast<uint32_t>(part.second));
        }
        out.resize(out.size() + 100, 0);
        return out;
    }

    uint32_t Time(const std::vector<uint8_t>& caption)
    {
        return SaveParser::CaptionTime(caption.data(), caption.size());
    }
}

int main(int argc, char** argv)
{
    using namespace SaveParser;
    assert(argc == 3);
    // The names behind the numbers
    assert(Hash("") == 0 && Hash("Clear") == ClearValue && Hash("Open") == OpenValue && Hash("PlayerStatus.SavePos") == SavePositionHash);
    assert(Hash("CaptionData.Date.Year") == 0x9811A3F7 && Hash("CaptionData.Date.Month") == 0xDFD840D3 &&
           Hash("CaptionData.Date.Day") == 0xBD46F485 && Hash("CaptionData.Date.Hour") == 0x23F3D75E &&
           Hash("CaptionData.Date.Minute") == 0x27853BF7);

    // The finished save of the repository
    const std::vector<uint8_t> whole = ReadAll(argv[1]);
    Save save;
    std::string error;
    assert(Parse(whole.data(), whole.size(), save, error));
    assert(save.playtime == 316220 && save.ids.size() == 1343 && save.flags.size() > 30000);
    assert(save.map == "MainField");
    assert(save.hasPosition && save.position[0] > 1074.0f && save.position[0] < 1075.0f && save.position[1] > 891.0f);
    assert(save.Value(0x12345678) == 0);

    // Files that are not a whole save change nothing. Cut anywhere before the end of what is read, it is not one.
    const Save before = save;
    for (const size_t size : {size_t(0), size_t(4), size_t(0x28), size_t(0x30), size_t(100000), size_t(0x3c088), size_t(0x10fb9c),
                              size_t(0x112590)})
    {
        assert(!Parse(whole.data(), size, save, error) && !error.empty());
        assert(save.playtime == before.playtime && save.flags.size() == before.flags.size());
    }
    std::vector<uint8_t> broken = whole;
    broken[0] ^= 1;
    assert(!Parse(broken.data(), broken.size(), save, error));
    for (const uint32_t end : {0u, 0x28u, 0x31u, 0xFFFFFFFFu})
    {
        broken = whole;
        for (int i = 0; i < 4; ++i)
            broken[8 + i] = static_cast<uint8_t>(end >> (8 * i));
        assert(!Parse(broken.data(), broken.size(), save, error));
    }
    assert(!Parse(nullptr, 0, save, error));

    // Positions that are not on the map
    const float away[3] = {9000.0f, 0.0f, 0.0f}, zero[3] = {0.0f, 0.0f, 0.0f}, sky[3] = {-4000.0f, 2500.0f, 3500.0f};
    assert(!IsPlausiblePosition(away) && !IsPlausiblePosition(zero) && IsPlausiblePosition(sky));

    // The date of a save: as the console's clock showed it, read as UTC
    assert(Time(Caption(2026, 12, 23, 14, 5)) == 1798034700u);
    assert(Time(Caption(2024, 2, 29, 0, 0)) == 1709164800u && Time(Caption(2024, 3, 1, 0, 0)) == 1709251200u);
    assert(Time(Caption(2026, 1, 1, 0, 0, 0)) == 1767225600u && Time(Caption(2026, 1, 1, 0, 0, 60)) == 1767225600u);
    assert(Time(Caption(1970, 1, 1, 0, 0)) == 0 && Time(Caption(2026, 13, 1, 0, 0)) == 0 && Time(Caption(2026, 5, 1, 24, 0)) == 0);
    std::vector<uint8_t> cut = Caption(2026, 12, 23, 14, 5);
    cut.resize(TableStart + 3 * 8 + 4 * 8);
    assert(Time(cut) == 0 && Time({}) == 0);
    std::vector<uint8_t> noMagic = Caption(2026, 12, 23, 14, 5);
    noMagic[0] = 0;
    assert(Time(noMagic) == 0);

    // The save in progress the simulator uses
    const std::string slot = argv[2];
    const std::vector<uint8_t> partial = ReadAll(slot + "/progress.sav");
    assert(Parse(partial.data(), partial.size(), save, error));
    assert(save.playtime == 189000 && save.ids.size() < 1343 && save.hasPosition && save.position[1] == 130.0f);
    assert(Time(ReadAll(slot + "/caption.sav")) == 1798034700u);

    if (const char* folder = std::getenv("SAVE_FOLDER"))
        for (int i = 0; i <= 5; ++i)
        {
            const std::string real = std::string(folder) + "/slot_0" + std::to_string(i);
            const std::vector<uint8_t> bytes = ReadAll(real + "/progress.sav");
            if (bytes.empty())
                continue;
            const uint32_t time = Time(ReadAll(real + "/caption.sav"));
            const bool parsed = Parse(bytes.data(), bytes.size(), save, error);
            std::printf("%s: %s, time %u, playtime %u\n", real.c_str(), parsed ? "read" : error.c_str(), time, save.playtime);
            assert(parsed && time != 0);
        }
}
