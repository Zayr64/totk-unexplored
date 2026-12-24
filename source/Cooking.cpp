#include "Cooking.h"

#include <algorithm>
#include <unordered_map>

#include "TextTable.h"

namespace
{
    std::vector<Cooking::Effect> s_Effects;
    std::vector<Cooking::Item> s_Items;
    std::vector<Cooking::Rule> s_Rules;
    std::vector<Cooking::Dish> s_Dishes;
    std::unordered_map<std::string, int> s_ItemOf;
    std::unordered_map<std::string, int> s_DishOf;

    const char* const TagNames[] = {"CookGolem", "CookForeign", "CookOre", "CookInsect", "CookEnemy", "CookMeat",
                                    "CookFish", "CookFruit", "CookMushroom", "CookPlant", "CookSpice"};
    static_assert(sizeof(TagNames) / sizeof(TagNames[0]) == Cooking::TagCount, "Every tag has its name");
    const char* const HowNames[] = {"pot", "elixir", "fire", "cold", "spring"};

    const std::string Elixir = "Item_Cook_C_17", Tonic = "Item_Cook_C_16", RockHard = "Item_Cook_O_02";
    constexpr int SecondsEach = 30;  // of an effect with time, for each ingredient
    constexpr int FailureHearts = 4; // a quarter of them each

    struct System
    {
        int heartRate = 2, mostHearts = 160;
        int luckyHearts = 12, luckyTime = 300; // of a critical success
        std::string failure;
        int critical[Cooking::MostItems] = {}; // percent, by how many kinds
    };
    System s_System;

    bool ReadCount(const std::string& text, int& value)
    {
        const bool less = !text.empty() && text[0] == '-';
        uint32_t number = 0;
        if (!TextTable::ReadHash(less ? text.substr(1) : text, number) || number > 1000000)
            return false;
        value = less ? -static_cast<int>(number) : static_cast<int>(number);
        return true;
    }

    bool ReadTag(const std::string& name, uint32_t& tags)
    {
        const auto found = std::find(std::begin(TagNames), std::end(TagNames), name);
        if (found == std::end(TagNames))
            return false;
        tags |= 1u << (found - std::begin(TagNames));
        return true;
    }

    bool ReadSystem(const TextTable::Row& row)
    {
        if (row.size() != 6 + Cooking::MostItems || !ReadCount(row[1], s_System.heartRate) || !ReadCount(row[2], s_System.mostHearts) ||
            !ReadCount(row[3], s_System.luckyHearts) || !ReadCount(row[4], s_System.luckyTime))
            return false;
        s_System.failure = row[5];
        for (int i = 0; i < Cooking::MostItems; ++i)
            if (!ReadCount(row[6 + i], s_System.critical[i]))
                return false;
        return true;
    }

    bool ReadEffect(const TextTable::Row& row)
    {
        Cooking::Effect effect;
        if (row.size() != 8 || !ReadCount(row[3], effect.time) || !ReadCount(row[4], effect.least) || !ReadCount(row[5], effect.most) ||
            !TextTable::ReadNumber(row[6], effect.rate) || !ReadCount(row[7], effect.add))
            return false;
        effect.code = row[1];
        effect.word = row[2];
        s_Effects.push_back(effect);
        return true;
    }

    bool ReadItem(const TextTable::Row& row)
    {
        Cooking::Item item;
        if (row.size() != 11 || row[1].empty() || !ReadCount(row[3], item.hearts) || !ReadCount(row[5], item.level) || !ReadCount(row[6], item.time) ||
            !ReadCount(row[7], item.extraHearts) || !ReadCount(row[8], item.critical) || !ReadCount(row[9], item.price))
            return false;
        item.effect = Cooking::FindEffect(row[4]);
        if (item.effect < 0 && row[4] != "-")
            return false;
        for (const std::string& tag : TextTable::List(row[10]))
            if (!ReadTag(tag, item.tags))
                return false;
        item.actor = row[1];
        item.name = row[2];
        if (!s_ItemOf.insert({item.actor, static_cast<int>(s_Items.size())}).second)
            return false;
        s_Items.push_back(item);
        return true;
    }

    bool ReadRule(const TextTable::Row& row)
    {
        Cooking::Rule rule;
        if (row.size() < 6 || row.size() > 5 + Cooking::MostItems || !ReadCount(row[3], rule.hearts) || !ReadCount(row[4], rule.time))
            return false;
        rule.single = row[1] == "1";
        rule.result = row[2];
        for (size_t i = 5; i < row.size(); ++i)
        {
            Cooking::Slot slot;
            for (const std::string& target : TextTable::List(row[i]))
            {
                if (target[0] == '#' && !ReadTag(target.substr(1), slot.tags))
                    return false;
                if (target[0] != '#')
                    slot.items.push_back(Cooking::FindItem(target));
            }
            if (std::count(slot.items.begin(), slot.items.end(), -1) > 0 || (slot.tags == 0 && slot.items.empty()))
                return false;
            rule.slots.push_back(slot);
        }
        s_Rules.push_back(rule);
        return true;
    }

    bool ReadDish(const TextTable::Row& row)
    {
        Cooking::Dish dish;
        if (row.size() != 6 || !TextTable::ReadHash(row[3], dish.flag))
            return false;
        const auto how = std::find(std::begin(HowNames), std::end(HowNames), row[4]);
        if (how == std::end(HowNames))
            return false;
        dish.how = static_cast<Cooking::How>(how - std::begin(HowNames));
        if (dish.how != Cooking::How::Pot)
        {
            dish.from = dish.how == Cooking::How::Elixir ? Cooking::FindEffect(row[5]) : Cooking::FindItem(row[5]);
            if (dish.from < 0)
                return false;
        }
        dish.actor = row[1];
        dish.name = row[2];
        s_DishOf[dish.actor] = static_cast<int>(s_Dishes.size());
        s_Dishes.push_back(dish);
        return true;
    }

    bool ReadRow(const TextTable::Row& row)
    {
        return row[0] == "system" ? ReadSystem(row)
               : row[0] == "effect" ? ReadEffect(row)
               : row[0] == "item" ? ReadItem(row)
               : row[0] == "recipe" ? ReadRule(row)
               : row[0] == "dish" ? ReadDish(row)
                                  : false;
    }

    // Whether each slot can have an ingredient of its own, by trying to move those already placed
    bool Place(const Cooking::Rule& rule, const int* kinds, int count, int slot, int* slotOf, bool* seen)
    {
        for (int k = 0; k < count; ++k)
        {
            if (seen[k] || !rule.slots[slot].Takes(kinds[k]))
                continue;
            seen[k] = true;
            if (slotOf[k] < 0 || Place(rule, kinds, count, slotOf[k], slotOf, seen))
            {
                slotOf[k] = slot;
                return true;
            }
        }
        return false;
    }

    void Clear()
    {
        s_Effects.clear();
        s_Items.clear();
        s_Rules.clear();
        s_Dishes.clear();
        s_ItemOf.clear();
        s_DishOf.clear();
        s_System = System();
    }
}

bool Cooking::Parse(const std::string& text, std::string& note)
{
    Clear();
    std::vector<TextTable::Row> rows;
    if (!TextTable::Parse(text, "TOTK_COMPANION_RECIPES", 1, rows, note))
        return false;
    int bad = 0;
    for (const TextTable::Row& row : rows)
        bad += !ReadRow(row);
    note += ", " + std::to_string(s_Rules.size()) + " rules, " + std::to_string(s_Dishes.size()) + " dishes";
    if (bad > 0)
        note += ", " + std::to_string(bad) + " lines not read";
    return !s_Rules.empty() && !s_Dishes.empty();
}

bool Cooking::Load(const std::string& path, std::string& note)
{
    Clear();
    std::string text;
    return TextTable::ReadFile(path, text, note) && Parse(text, note);
}

const std::vector<Cooking::Effect>& Cooking::Effects() { return s_Effects; }
const std::vector<Cooking::Item>& Cooking::Items() { return s_Items; }
const std::vector<Cooking::Rule>& Cooking::Rules() { return s_Rules; }
const std::vector<Cooking::Dish>& Cooking::Dishes() { return s_Dishes; }

int Cooking::FindItem(const std::string& actor)
{
    const auto found = s_ItemOf.find(actor);
    return found == s_ItemOf.end() ? -1 : found->second;
}

int Cooking::FindEffect(const std::string& code)
{
    for (size_t i = 0; i < s_Effects.size(); ++i)
        if (s_Effects[i].code == code)
            return static_cast<int>(i);
    return -1;
}

bool Cooking::Slot::Takes(int item) const
{
    return (s_Items[item].tags & tags) != 0 || std::find(items.begin(), items.end(), item) != items.end();
}

bool Cooking::IsFairy(int item)
{
    return s_Items[item].actor == "Animal_Insect_F";
}

bool Cooking::IsTimed(int effect)
{
    return effect >= 0 && s_Effects[effect].time > 0;
}

void Cooking::Sum::Add(int item)
{
    const Item& of = s_Items[item];
    const bool first = std::find(items, items + count, item) == items + count;
    items[count++] = item;
    kinds += first;
    hearts += of.hearts;
    fairy = fairy || IsFairy(item);
    if (of.effect >= 0)
    {
        effect = effect == -1 || effect == of.effect ? of.effect : -2;
        level += of.level;
        ++carriers;
    }
    // Monster parts add their time each; a spice, once, as the hearts
    if (first || (of.tags & Enemy))
        time += of.time;
    if (first)
        extraHearts += of.extraHearts;
    critical = std::max(critical, of.critical);
}

int Cooking::RuleFor(const int* kinds, int count)
{
    for (size_t r = 0; r < s_Rules.size(); ++r)
    {
        const Rule& rule = s_Rules[r];
        const int slots = static_cast<int>(rule.slots.size());
        if (rule.single != (count == 1) || slots > count)
            continue;
        int slotOf[MostItems] = {-1, -1, -1, -1, -1};
        bool fits = true;
        for (int s = 0; s < slots && fits; ++s)
        {
            bool seen[MostItems] = {};
            fits = Place(rule, kinds, count, s, slotOf, seen);
        }
        if (fits)
            return static_cast<int>(r);
    }
    return -1;
}

void Cooking::Strength(const Sum& sum, int& level, int& time)
{
    level = time = 0;
    if (sum.effect < 0)
        return;
    const Effect& effect = s_Effects[sum.effect];
    level = std::max(effect.least, std::min(effect.most, static_cast<int>(static_cast<float>(sum.level) * effect.rate + 0.0001f)));
    if (effect.time > 0)
        time = SecondsEach * sum.count + effect.time * sum.carriers + sum.time;
}

Cooking::Result Cooking::Finish(const Sum& sum, int rule)
{
    Result result;
    result.actor = rule < 0 ? s_System.failure : s_Rules[rule].result;
    result.failure = result.actor == s_System.failure || result.actor == RockHard;
    if (result.failure)
    {
        result.hearts = FailureHearts;
        return result;
    }
    result.hearts = std::max(0, std::min(s_System.mostHearts, sum.hearts * s_System.heartRate + sum.extraHearts + s_Rules[rule].hearts));
    result.critical = std::min(100, sum.critical + s_System.critical[std::max(1, sum.kinds) - 1]);
    if (sum.effect < 0 || result.actor == Tonic)
        return result;
    result.effect = sum.effect;
    Strength(sum, result.level, result.time);
    result.time += result.time > 0 ? s_Rules[rule].time : 0;
    return result;
}

Cooking::Result Cooking::Cook(const std::vector<int>& items)
{
    Sum sum;
    for (size_t i = 0; i < items.size() && i < static_cast<size_t>(MostItems); ++i)
        sum.Add(items[i]);
    int kinds[MostItems], count = 0;
    for (int i = 0; i < sum.count; ++i)
        if (std::find(kinds, kinds + count, sum.items[i]) == kinds + count)
            kinds[count++] = sum.items[i];
    return Finish(sum, count > 0 ? RuleFor(kinds, count) : -1);
}

Cooking::Luck Cooking::LuckOf(const Result& result)
{
    Luck luck;
    if (result.failure)
        return luck;
    const Effect* effect = result.effect >= 0 ? &s_Effects[result.effect] : nullptr;
    const bool hearty = effect != nullptr && effect->code == "LifeMaxUp"; // it heals everything as it is
    if (!hearty)
        luck.hearts = std::min(s_System.luckyHearts, s_System.mostHearts - result.hearts);
    if (effect != nullptr)
        luck.level = std::min(effect->add, effect->most - result.level);
    if (result.time > 0)
        luck.time = s_System.luckyTime;
    return luck;
}

int Cooking::DishOf(const Result& result)
{
    const auto known = s_DishOf.find(PictureOf(result));
    return known == s_DishOf.end() ? -1 : known->second;
}

std::string Cooking::PictureOf(const Result& result)
{
    const std::string own = result.effect >= 0 ? result.actor + "_" + s_Effects[result.effect].code : std::string();
    return result.actor == Elixir && s_DishOf.count(own) > 0 ? own : result.actor;
}

std::string Cooking::NameOf(const Result& result)
{
    const int dish = DishOf(result);
    const std::string name = dish < 0 ? "Elixir" : s_Dishes[dish].name;
    const bool whole = dish >= 0 && s_Dishes[dish].how == How::Elixir; // those of the book have the word already
    return result.effect < 0 || whole ? name : s_Effects[result.effect].word + " " + name;
}

bool Cooking::IsMade(const Dish& dish, const SaveParser::Save& save)
{
    return save.Value(dish.flag) != 0;
}
