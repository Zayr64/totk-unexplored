#include "Materials.h"

#include <algorithm>
#include <unordered_map>

#include "TextTable.h"

namespace
{
    std::vector<Materials::Material> s_Materials;
    std::unordered_map<std::string, int> s_IndexOf;

    const char* const KindNames[] = {"wild", "ore", "animal", "enemy", "dragon"};
    static_assert(sizeof(KindNames) / sizeof(KindNames[0]) == static_cast<size_t>(Materials::Kind::Count), "Every kind has its name");

    bool ReadCount(const std::string& text, int& value)
    {
        uint32_t number = 0;
        if (!TextTable::ReadHash(text, number) || number > 1000000)
            return false;
        value = static_cast<int>(number);
        return true;
    }

    bool ReadRow(const TextTable::Row& row)
    {
        if (row[0] == "material")
        {
            Materials::Material material;
            if (row.size() != 4 || row[1].empty() || row[2].empty() || !ReadCount(row[3], material.price) ||
                !s_IndexOf.insert({row[1], static_cast<int>(s_Materials.size())}).second)
                return false;
            material.actor = row[1];
            material.name = row[2];
            s_Materials.push_back(material);
            return true;
        }
        if (s_Materials.empty())
            return false;
        if (row[0] == "shop")
        {
            Materials::Shop shop;
            int layer = 0;
            if (row.size() != 8 || !ReadCount(row[1], layer) || layer >= Data::LayerCount || !TextTable::ReadNumber(row[2], shop.x) ||
                !TextTable::ReadNumber(row[3], shop.z) || !ReadCount(row[4], shop.price))
                return false;
            shop.layer = static_cast<Data::Layer>(layer);
            shop.poes = row[5] == "1";
            shop.later = row[6] == "1";
            shop.place = row[7];
            s_Materials.back().shops.push_back(shop);
            return true;
        }
        const auto kind = std::find(std::begin(KindNames), std::end(KindNames), row[0]);
        Materials::Source source;
        if (kind == std::end(KindNames) || row.size() != 4 || !ReadCount(row[2], source.chance))
            return false;
        source.kind = static_cast<Materials::Kind>(kind - std::begin(KindNames));
        source.key = row[1];
        source.name = row[3];
        s_Materials.back().sources.push_back(source);
        return true;
    }

    // The levels a piece still has to go up: from which it is, or was
    int LevelOf(const Armor::Status& status)
    {
        return std::max(0, status.now >= 0 ? status.now : status.ever);
    }
}

bool Materials::Parse(const std::string& text, std::string& note)
{
    s_Materials.clear();
    s_IndexOf.clear();
    std::vector<TextTable::Row> rows;
    if (!TextTable::Parse(text, "TOTK_COMPANION_MATERIALS", 1, rows, note))
        return false;
    int bad = 0;
    for (const TextTable::Row& row : rows)
        bad += !ReadRow(row);
    note += ", " + std::to_string(s_Materials.size()) + " materials";
    if (bad > 0)
        note += ", " + std::to_string(bad) + " lines not read";
    return !s_Materials.empty();
}

bool Materials::Load(const std::string& path, std::string& note)
{
    s_Materials.clear();
    s_IndexOf.clear();
    std::string text;
    return TextTable::ReadFile(path, text, note) && Parse(text, note);
}

const std::vector<Materials::Material>& Materials::All()
{
    return s_Materials;
}

int Materials::Find(const std::string& actor)
{
    const auto found = s_IndexOf.find(actor);
    return found == s_IndexOf.end() ? -1 : found->second;
}

Materials::Plan Materials::MakePlan(const Armor::Plan& armor, const SaveParser::Save& save)
{
    Plan plan;
    plan.needs.resize(s_Materials.size());
    for (size_t i = 0; i < s_Materials.size(); ++i)
    {
        const auto have = save.materials.find(s_Materials[i].actor);
        plan.needs[i].have = have == save.materials.end() ? 0 : have->second;
    }
    const std::vector<Armor::Piece>& pieces = Armor::Pieces();
    for (size_t p = 0; p < pieces.size() && p < armor.pieces.size(); ++p)
    {
        const Armor::Piece& piece = pieces[p];
        const Armor::Status& status = armor.pieces[p];
        const bool own = status.now >= 0;
        const int from = LevelOf(status);
        int price = -1; // where it can be bought now
        for (const Armor::Source& source : piece.sources)
            if (!own && source.chest == 0 && !source.poes && Armor::IsOpen(source, status, save) && (price < 0 || source.price < price))
                price = source.price;
        plan.restRupees += std::max(0, price);
        for (int level = from + 1; level < static_cast<int>(piece.levels.size()); ++level)
        {
            (own ? plan.ownRupees : plan.restRupees) += piece.levels[level].rupees;
            if (own)
                ++(level <= armor.fairies ? plan.upgrades : plan.upgradesLater);
            for (const Armor::Need& need : piece.levels[level].needs)
            {
                const int index = Find(need.item);
                if (index < 0)
                    continue;
                Need& of = plan.needs[index];
                (own ? of.own : of.rest) += need.count;
                const auto same = std::find_if(of.uses.begin(), of.uses.end(), [&](const Use& u) { return u.piece == static_cast<int>(p); });
                if (same != of.uses.end())
                {
                    same->to = level;
                    same->amount += need.count;
                    continue;
                }
                Use use;
                use.piece = static_cast<int>(p);
                use.from = level;
                use.to = level;
                use.amount = need.count;
                use.own = own;
                of.uses.push_back(use);
            }
        }
    }
    for (Need& need : plan.needs)
        std::stable_sort(need.uses.begin(), need.uses.end(), [](const Use& a, const Use& b) {
            return a.own != b.own ? a.own : a.amount > b.amount;
        });
    return plan;
}
