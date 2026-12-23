#include "Regions.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "TextTable.h"

namespace
{
    constexpr float MapWidth = 12000.0f, MapHeight = 10000.0f; // metres, centered on 0, 0; z grows to the south
    constexpr uint32_t MostPixels = 12000;

    // Where each region ends in a row of the grid, from the west: (the pixel after it, the region from 1)
    using Row = std::vector<std::pair<uint32_t, uint32_t>>;

    std::vector<Regions::Region> s_Regions;
    std::vector<Row> s_Rows;
    std::vector<int> s_RowOf; // which of them each row of the grid is: many are alike
    uint32_t s_Width = 0, s_Height = 0;

    bool ReadNumbers(const std::string& text, std::vector<uint32_t>& numbers)
    {
        numbers.clear();
        for (const std::string& part : TextTable::List(text))
        {
            uint32_t value = 0;
            if (!TextTable::ReadHash(part, value) || value > MostPixels)
                return false;
            numbers.push_back(value);
        }
        return !numbers.empty() && numbers.size() % 2 == 0;
    }

    bool Read(const TextTable::Row& row)
    {
        std::vector<uint32_t> numbers;
        if (row[0] == "grid")
            return row.size() == 3 && s_Width == 0 && TextTable::ReadHash(row[1], s_Width) && TextTable::ReadHash(row[2], s_Height) &&
                   s_Width > 0 && s_Width <= MostPixels && s_Height > 0 && s_Height <= MostPixels;
        if (s_Width == 0)
            return false;
        if (row[0] == "region")
        {
            if (row.size() != 2 || row[1].empty())
                return false;
            s_Regions.push_back({row[1]});
            return true;
        }
        if (row[0] != "row" || row.size() != 2)
            return false;
        if (row[1] != "=")
        {
            if (!ReadNumbers(row[1], numbers))
                return false;
            Row ends;
            uint32_t x = 0;
            for (size_t i = 0; i < numbers.size(); i += 2)
            {
                x += numbers[i + 1];
                if (numbers[i] > s_Regions.size())
                    return false;
                ends.push_back({x, numbers[i]});
            }
            if (x != s_Width)
                return false;
            s_Rows.push_back(std::move(ends));
        }
        s_RowOf.push_back(static_cast<int>(s_Rows.size()) - 1);
        return !s_Rows.empty();
    }

    // Half a grid would put things in the wrong region: it is all or nothing
    bool Take(const std::vector<TextTable::Row>& rows, std::string& note)
    {
        s_Regions.clear();
        s_Rows.clear();
        s_RowOf.clear();
        s_Width = s_Height = 0;
        const bool good = std::all_of(rows.begin(), rows.end(), Read) && s_Height > 0 && s_RowOf.size() == s_Height && !s_Regions.empty();
        if (good)
        {
            note += ", " + std::to_string(s_Regions.size()) + " regions, 0 lines not read";
            return true;
        }
        s_Regions.clear();
        s_RowOf.clear();
        note = "not a map of the regions";
        return false;
    }

    const std::string Name = "TOTK_COMPANION_REGIONS";
}

bool Regions::Load(const std::string& path, std::string& note)
{
    std::vector<TextTable::Row> rows;
    return TextTable::Load(path, Name, 1, rows, note) && Take(rows, note);
}

bool Regions::Parse(const std::string& text, std::string& note)
{
    std::vector<TextTable::Row> rows;
    return TextTable::Parse(text, Name, 1, rows, note) && Take(rows, note);
}

const std::vector<Regions::Region>& Regions::All()
{
    return s_Regions;
}

int Regions::At(float x, float z)
{
    if (s_RowOf.empty() || !(std::fabs(x) < MapWidth / 2.0f) || !(std::fabs(z) < MapHeight / 2.0f))
        return -1;
    const uint32_t column = std::min(s_Width - 1, static_cast<uint32_t>((x + MapWidth / 2.0f) / MapWidth * static_cast<float>(s_Width)));
    const uint32_t line = std::min(s_Height - 1, static_cast<uint32_t>((z + MapHeight / 2.0f) / MapHeight * static_cast<float>(s_Height)));
    for (const std::pair<uint32_t, uint32_t>& run : s_Rows[s_RowOf[line]])
        if (column < run.first)
            return static_cast<int>(run.second) - 1;
    return -1;
}
