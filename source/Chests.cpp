#include "Chests.h"

#include "TextTable.h"

namespace
{
    std::vector<Chests::Chest> s_Rare;
    std::vector<Chests::InShrine> s_InShrines;
    int s_Common = 0;

    const char* const Ways[] = {"ice", "sludge", "sand", "crack", "buried", "covered", "cage", "vine", "construct", "cart",
                                "enemies", "yiga"};
    static_assert(sizeof(Ways) / sizeof(Ways[0]) == static_cast<size_t>(Chests::Way::None), "Every way has its word");

    // chest, id, own flag, x, height, z, layer, rare, kind, way, flags of having it, item, cave, code of a weapon
    bool ReadChest(const TextTable::Row& row, Chests::Chest& chest, bool& rare)
    {
        uint32_t layer = 0;
        if (row.size() < 14 || !TextTable::ReadId(row[1], chest.id) || !TextTable::ReadHash(row[2], chest.flag) ||
            !TextTable::ReadNumber(row[3], chest.position.x) || !TextTable::ReadNumber(row[4], chest.position.height) ||
            !TextTable::ReadNumber(row[5], chest.position.z) || !TextTable::ReadHash(row[6], layer) ||
            layer >= Data::LayerCount || chest.id == 0)
            return false;
        chest.layer = static_cast<Data::Layer>(layer);
        rare = row[7] == "1";
        chest.group = row[8] == "weapon" ? Chests::Group::Weapon : Chests::Group::Armor;
        for (size_t i = 0; i < sizeof(Ways) / sizeof(Ways[0]); ++i)
            if (row[9] == Ways[i])
                chest.way = static_cast<Chests::Way>(i);
        for (const std::string& flag : TextTable::List(row[10]))
        {
            chest.had.push_back(0);
            if (!TextTable::ReadHash(flag, chest.had.back()))
                return false;
        }
        chest.item = row[11];
        chest.cave = row[12];
        if (row[13] != "-")
            chest.weapon = row[13];
        return true;
    }

    bool Take(bool read, std::vector<TextTable::Row>& rows, std::string& note)
    {
        s_Rare.clear();
        s_InShrines.clear();
        s_Common = 0;
        if (!read)
            return false;
        int bad = 0;
        for (const TextTable::Row& row : rows)
        {
            Chests::Chest chest;
            Chests::InShrine inShrine;
            bool rare = false;
            if (row[0] == "chest" && ReadChest(row, chest, rare))
            {
                if (rare)
                    s_Rare.push_back(std::move(chest));
                else
                    ++s_Common;
            }
            else if (row[0] == "shrine" && row.size() >= 4 && TextTable::ReadHash(row[1], inShrine.shrine) &&
                     TextTable::ReadHash(row[2], inShrine.flag))
            {
                inShrine.item = row[3];
                s_InShrines.push_back(inShrine);
            }
            else
                ++bad;
        }
        note += ", " + std::to_string(s_Rare.size()) + " rare, " + std::to_string(s_Common) + " common, " +
                std::to_string(s_InShrines.size()) + " in shrines, " + std::to_string(bad) + " lines not read";
        return true;
    }
}

bool Chests::Parse(const std::string& text, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Parse(text, "TOTK_COMPANION_CHESTS", 2, rows, note);
    return Take(read, rows, note);
}

bool Chests::Load(const std::string& path, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Load(path, "TOTK_COMPANION_CHESTS", 2, rows, note);
    return Take(read, rows, note);
}

const std::vector<Chests::Chest>& Chests::Rare()
{
    return s_Rare;
}

int Chests::CommonCount()
{
    return s_Common;
}

bool Chests::IsOpened(const Chest& chest, const SaveParser::Save& save)
{
    return chest.flag != 0 ? save.Value(chest.flag) != 0 : save.ids.count(chest.id) != 0;
}

bool Chests::IsHad(const Chest& chest, const SaveParser::Save& save)
{
    for (const uint32_t flag : chest.had)
        if (save.Value(flag) != 0)
            return true;
    return false;
}

bool Chests::OfShrine(uint32_t shrine, const SaveParser::Save& save, int& opened, int& total)
{
    opened = total = 0;
    for (const InShrine& chest : s_InShrines)
        if (chest.shrine == shrine)
        {
            ++total;
            opened += save.Value(chest.flag) != 0;
        }
    return total > 0;
}
