#include "Armor.h"

#include <algorithm>
#include <map>

#include "Quests.h"
#include "TextTable.h"

namespace
{
    std::vector<Armor::Piece> s_Pieces;
    std::map<std::string, std::string> s_Materials;
    std::vector<uint32_t> s_Fairies;

    bool ReadInt(const std::string& text, int& value)
    {
        uint32_t number = 0;
        if (!TextTable::ReadHash(text, number) || number > 1000000)
            return false;
        value = static_cast<int>(number);
        return true;
    }

    bool ReadPlace(const TextTable::Row& row, size_t at, Armor::Source& source)
    {
        uint32_t layer = 0;
        if (row.size() < at + 4 || !TextTable::ReadHash(row[at], layer) || layer >= Data::LayerCount ||
            !TextTable::ReadNumber(row[at + 1], source.position.x) || !TextTable::ReadNumber(row[at + 2], source.position.height) ||
            !TextTable::ReadNumber(row[at + 3], source.position.z))
            return false;
        source.layer = static_cast<Data::Layer>(layer);
        return true;
    }

    // level, flag, defense, rupees, item:count,...
    bool ReadLevel(const TextTable::Row& row, Armor::Level& level)
    {
        if (row.size() < 5 || !TextTable::ReadHash(row[1], level.had) || !ReadInt(row[2], level.defense) ||
            !ReadInt(row[3], level.rupees))
            return false;
        for (const std::string& part : TextTable::List(row[4]))
        {
            const size_t colon = part.find(':');
            Armor::Need need;
            if (colon == std::string::npos || !ReadInt(part.substr(colon + 1), need.count))
                return false;
            need.item = part.substr(0, colon);
            level.needs.push_back(std::move(need));
        }
        return true;
    }

    // shop, who, place, price, rupees or poes, now, again or f<flag>, layer, x, height, z
    bool ReadShop(const TextTable::Row& row, Armor::Source& source)
    {
        if (row.size() < 10 || !ReadInt(row[3], source.price) || !ReadPlace(row, 6, source))
            return false;
        source.who = row[1];
        source.place = row[2];
        source.poes = row[4] == "poes";
        if (row[5] == "again")
            source.stock = Armor::Source::Stock::AfterHad;
        else if (row[5] != "now")
        {
            source.stock = Armor::Source::Stock::Flag;
            return row[5][0] == 'f' && TextTable::ReadHash(row[5].substr(1), source.flag);
        }
        return true;
    }

    bool Take(bool read, const std::vector<TextTable::Row>& rows, std::string& note)
    {
        s_Pieces.clear();
        s_Materials.clear();
        s_Fairies.clear();
        if (!read)
            return false;
        int bad = 0;
        std::string set;
        for (const TextTable::Row& row : rows)
        {
            const std::string& kind = row[0];
            Armor::Piece* const piece = s_Pieces.empty() ? nullptr : &s_Pieces.back();
            bool good = false;
            if (kind == "material" && row.size() >= 3)
                good = s_Materials.emplace(row[1], row[2]).second;
            else if (kind == "fairy" && row.size() >= 2)
            {
                s_Fairies.push_back(0);
                good = TextTable::ReadHash(row[1], s_Fairies.back());
            }
            else if (kind == "set" && row.size() >= 2)
            {
                set = row[1];
                good = true;
            }
            else if (kind == "piece" && row.size() >= 5)
            {
                Armor::Piece read;
                good = ReadInt(row[2], read.slot) && read.slot < 3;
                read.actor = row[1];
                read.name = row[3];
                read.effect = row[4];
                read.set = set;
                s_Pieces.push_back(std::move(read));
            }
            else if (kind == "level" && piece != nullptr)
            {
                Armor::Level level;
                good = ReadLevel(row, level);
                piece->levels.push_back(std::move(level));
            }
            else if ((kind == "chest" || kind == "shop") && piece != nullptr)
            {
                Armor::Source source;
                good = kind == "shop" ? ReadShop(row, source)
                                      : row.size() >= 6 && TextTable::ReadId(row[1], source.chest) && ReadPlace(row, 2, source);
                if (good)
                    piece->sources.push_back(std::move(source));
            }
            bad += !good;
        }
        // A piece without a level says nothing
        const auto empty = std::remove_if(s_Pieces.begin(), s_Pieces.end(), [](const Armor::Piece& p) { return p.levels.empty(); });
        bad += static_cast<int>(s_Pieces.end() - empty);
        s_Pieces.erase(empty, s_Pieces.end());
        note += ", " + std::to_string(s_Pieces.size()) + " pieces, " + std::to_string(bad) + " lines not read";
        return !s_Pieces.empty();
    }

    // What going up one level takes, the rupees among the materials
    std::vector<Armor::Need> NeedsOf(const Armor::Level& level)
    {
        std::vector<Armor::Need> needs = level.needs;
        needs.push_back({std::string(), level.rupees});
        return needs;
    }

    int Have(const std::map<std::string, int>& stock, const std::string& item)
    {
        const auto found = stock.find(item);
        return found == stock.end() ? 0 : found->second;
    }
}

bool Armor::Parse(const std::string& text, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Parse(text, "TOTK_COMPANION_ARMOR", 1, rows, note);
    return Take(read, rows, note);
}

bool Armor::Load(const std::string& path, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Load(path, "TOTK_COMPANION_ARMOR", 1, rows, note);
    return Take(read, rows, note);
}

const std::vector<Armor::Piece>& Armor::Pieces()
{
    return s_Pieces;
}

const std::string& Armor::MaterialName(const std::string& item)
{
    const auto found = s_Materials.find(item);
    return found == s_Materials.end() ? item : found->second;
}

Armor::Plan Armor::MakePlan(const SaveParser::Save& save)
{
    Plan plan;
    plan.maxFairies = static_cast<int>(s_Fairies.size());
    for (const uint32_t flag : s_Fairies)
        plan.fairies += save.Value(flag) == Quests::CompleteValue;
    std::map<std::string, int> stock = save.materials;
    stock[std::string()] = save.rupees;

    std::map<std::string, int> wanted; // by the pieces that can go up now
    for (const Piece& piece : s_Pieces)
    {
        Status status;
        for (int i = 0; i < static_cast<int>(piece.levels.size()); ++i)
        {
            if (save.Value(piece.levels[i].had) != 0)
                status.ever = i;
            if (save.armor.count(piece.levels[i].had) != 0)
                status.now = i;
        }
        status.ever = std::max(status.ever, status.now);
        if (status.now < 0)
            status.state = status.ever < 0 ? State::Missing : State::NotCarried;
        else if (status.now == piece.MaxStars())
            status.state = State::Complete;
        else if (plan.fairies <= status.now)
            status.state = State::NeedsFairy;
        else
        {
            const std::vector<Need> needs = NeedsOf(piece.levels[status.now + 1]);
            const bool all = std::all_of(needs.begin(), needs.end(), [&](const Need& n) { return Have(stock, n.item) >= n.count; });
            status.state = all ? State::UpgradeNow : State::Short;
            if (all)
                for (const Need& need : needs)
                    wanted[need.item] += need.count;
            plan.ready += all;
        }
        plan.had += status.ever >= 0;
        plan.stars += std::max(0, status.ever);
        plan.maxStars += piece.MaxStars();
        plan.pieces.push_back(status);
    }
    // How many together, the ones that ask for less first; and which of them take from the others
    std::vector<size_t> ready;
    for (size_t i = 0; i < plan.pieces.size(); ++i)
        if (plan.pieces[i].state == State::UpgradeNow)
            ready.push_back(i);
    const auto next = [&](size_t i) -> const Level& { return s_Pieces[i].levels[plan.pieces[i].now + 1]; };
    std::stable_sort(ready.begin(), ready.end(), [&](size_t a, size_t b) { return next(a).rupees < next(b).rupees; });
    std::map<std::string, int> left = stock;
    for (const size_t i : ready)
    {
        const std::vector<Need> needs = NeedsOf(next(i));
        bool fits = true;
        for (const Need& need : needs)
        {
            fits = fits && Have(left, need.item) >= need.count;
            plan.pieces[i].shares = plan.pieces[i].shares || (need.count > 0 && wanted[need.item] > Have(stock, need.item));
        }
        if (!fits)
            continue;
        ++plan.readyAtOnce;
        for (const Need& need : needs)
            left[need.item] -= need.count;
    }
    return plan;
}

bool Armor::IsOpen(const Source& source, const Status& status, const SaveParser::Save& save)
{
    if (source.chest != 0)
        return status.ever < 0; // it gives it once
    return source.stock == Source::Stock::Now || (source.stock == Source::Stock::AfterHad && status.ever >= 0) ||
           (source.stock == Source::Stock::Flag && save.Value(source.flag) != 0);
}
