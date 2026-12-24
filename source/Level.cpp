#include "Level.h"

#include <algorithm>
#include <cstdlib>
#include <unordered_map>

#include "TextTable.h"

namespace
{
    struct Step
    {
        std::string actor;
        float until;
        bool plus;
    };

    struct Rates
    {
        float enemy = 0.0f, weapon = 0.0f, noDamage = 0.0f, headshot = 0.0f, guard = 0.0f, boss = 0.0f;
    } s_Rates;
    std::vector<Level::Enemy> s_Enemies;
    std::vector<std::vector<Level::Rank>> s_Families;
    std::vector<std::vector<Step>> s_Series;
    std::unordered_map<std::string, std::string> s_WeaponNames;

    std::vector<std::string> Parts(const std::string& text, size_t most)
    {
        std::vector<std::string> parts;
        size_t start = 0;
        for (;;)
        {
            const size_t end = parts.size() + 1 < most ? text.find(':', start) : std::string::npos;
            parts.push_back(text.substr(start, end == std::string::npos ? end : end - start));
            if (end == std::string::npos)
                return parts;
            start = end + 1;
        }
    }

    bool ReadEnemy(const TextTable::Row& row)
    {
        Level::Enemy enemy;
        float most = 0.0f;
        if (row.size() != 11 || !TextTable::ReadNumber(row[3], enemy.point) || !TextTable::ReadNumber(row[4], most) || most < 1.0f ||
            !TextTable::ReadHash(row[6], enemy.defeats) || !TextTable::ReadHash(row[7], enemy.noDamage) ||
            !TextTable::ReadHash(row[8], enemy.headshots) || !TextTable::ReadHash(row[9], enemy.guards) ||
            !TextTable::ReadHash(row[10], enemy.dodges))
            return false;
        enemy.actor = row[1];
        enemy.name = row[2];
        enemy.most = static_cast<int>(most);
        enemy.boss = row[5] == "1";
        s_Enemies.push_back(enemy);
        return true;
    }

    bool ReadFamily(const TextTable::Row& row)
    {
        std::vector<Level::Rank> family;
        for (size_t i = 1; i < row.size(); ++i)
        {
            const std::vector<std::string> parts = Parts(row[i], 4);
            Level::Rank rank;
            if (parts.size() != 4 || !TextTable::ReadNumber(parts[1], rank.until))
                return false;
            rank.actor = parts[0];
            rank.counts = parts[2];
            rank.name = parts[3];
            family.push_back(rank);
        }
        if (family.empty())
            return false;
        s_Families.push_back(family);
        return true;
    }

    bool ReadSeries(const TextTable::Row& row)
    {
        std::vector<Step> series;
        for (size_t i = 1; i < row.size(); ++i)
        {
            const std::vector<std::string> parts = Parts(row[i], 3);
            Step step;
            if (parts.size() != 3 || !TextTable::ReadNumber(parts[1], step.until))
                return false;
            step.actor = parts[0];
            step.plus = parts[2] != "0";
            series.push_back(step);
        }
        if (series.empty())
            return false;
        s_Series.push_back(series);
        return true;
    }

    bool ReadRates(const TextTable::Row& row)
    {
        float* const rates[] = {&s_Rates.enemy, &s_Rates.weapon, &s_Rates.noDamage, &s_Rates.headshot, &s_Rates.guard, &s_Rates.boss};
        if (row.size() != 7)
            return false;
        for (size_t i = 0; i < 6; ++i)
            if (!TextTable::ReadNumber(row[i + 1], *rates[i]))
                return false;
        return true;
    }

    // From the first step of `actor` that the level is past, on to the one that holds it. -1: it stays as it is.
    template <typename Steps>
    int Pick(const Steps& steps, const std::string& actor, float level, const std::string& (*of)(const typename Steps::value_type&))
    {
        const int last = static_cast<int>(steps.size()) - 1;
        for (int from = 0; from < last; ++from)
        {
            if (of(steps[from]) != actor || !(steps[from].until < level))
                continue;
            int to = from + 1;
            while (to < last && steps[to].until < level)
                ++to;
            return to;
        }
        return -1;
    }
}

bool Level::Parse(const std::string& text, std::string& note)
{
    s_Rates = Rates();
    s_Enemies.clear();
    s_Families.clear();
    s_Series.clear();
    s_WeaponNames.clear();
    std::vector<TextTable::Row> rows;
    if (!TextTable::Parse(text, "TOTK_COMPANION_LEVEL", 1, rows, note))
        return false;
    int bad = 0;
    for (const TextTable::Row& row : rows)
    {
        bool read = false;
        if (row[0] == "rate")
            read = ReadRates(row);
        else if (row[0] == "enemy")
            read = ReadEnemy(row);
        else if (row[0] == "family")
            read = ReadFamily(row);
        else if (row[0] == "series")
            read = ReadSeries(row);
        else if (row[0] == "weapon" && row.size() == 3)
            read = s_WeaponNames.insert({row[1], row[2]}).second;
        bad += !read;
    }
    note += ", " + std::to_string(s_Enemies.size()) + " enemies";
    if (bad > 0)
        note += ", " + std::to_string(bad) + " lines not read";
    if (s_Rates.enemy > 0.0f && !s_Enemies.empty())
        return true;
    s_Enemies.clear();
    return false;
}

bool Level::Load(const std::string& path, std::string& note)
{
    std::string text;
    if (TextTable::ReadFile(path, text, note))
        return Parse(text, note);
    s_Enemies.clear();
    return false;
}

const std::vector<Level::Enemy>& Level::Enemies()
{
    return s_Enemies;
}

const std::vector<std::vector<Level::Rank>>& Level::Families()
{
    return s_Families;
}

Level::Now Level::Compute(const SaveParser::Save& save)
{
    Now now;
    const auto times = [&save](uint32_t flag) { return static_cast<float>(static_cast<int32_t>(save.Value(flag))); };
    for (const Enemy& enemy : s_Enemies)
    {
        Progress progress;
        progress.most = enemy.point * static_cast<float>(enemy.most) * 2.0f;
        now.mostPoints += progress.most;
        const int defeats = static_cast<int32_t>(save.Value(enemy.defeats));
        if (defeats > 0)
        {
            progress.defeats = std::min(defeats, enemy.most);
            progress.base = enemy.point * static_cast<float>(progress.defeats);
            float bonus = enemy.point * times(enemy.guards) * s_Rates.guard;
            bonus += enemy.point * times(enemy.headshots) * s_Rates.headshot;
            bonus += enemy.point * times(enemy.dodges); // the game has no rate for it
            bonus += enemy.point * times(enemy.noDamage) * s_Rates.noDamage;
            if (enemy.boss)
                bonus *= s_Rates.boss;
            progress.bonus = std::max(0.0f, std::min(progress.base, bonus));
            now.points = (now.points + progress.base) + progress.bonus;
            ++now.kinds;
        }
        now.enemies.push_back(progress);
    }
    now.enemyLevel = now.points * s_Rates.enemy;
    now.weaponLevel = now.points * s_Rates.weapon;
    return now;
}

const Level::Rank& Level::RankAt(const std::vector<Rank>& family, const std::string& counts, float enemyLevel)
{
    const int to = Pick(family, counts, enemyLevel, +[](const Rank& r) -> const std::string& { return r.counts; });
    if (to >= 0)
        return family[to];
    const auto own = std::find_if(family.begin(), family.end(), [&](const Rank& r) { return r.counts == counts; });
    return own == family.end() ? family[0] : *own;
}

int Level::FirstRankAt(const std::vector<Rank>& family, float enemyLevel)
{
    int rank = 0;
    while (rank + 1 < static_cast<int>(family.size()) && family[rank].until < enemyLevel)
        ++rank;
    return rank;
}

bool Level::WeaponAt(const std::string& actor, float weaponLevel, Weapon& weapon)
{
    const auto known = s_WeaponNames.find(actor);
    if (known == s_WeaponNames.end())
        return false;
    weapon.name = known->second;
    weapon.bonus = false;
    for (const std::vector<Step>& series : s_Series)
    {
        const int to = Pick(series, actor, weaponLevel, +[](const Step& s) -> const std::string& { return s.actor; });
        if (to < 0)
            continue;
        const auto name = s_WeaponNames.find(series[to].actor);
        if (name != s_WeaponNames.end())
            weapon.name = name->second;
        weapon.bonus = series[to].plus;
        break;
    }
    return true;
}

std::map<std::string, Level::Whereabouts> Level::Find(const SaveParser::Save& save, float enemyLevel)
{
    std::map<std::string, Whereabouts> found;
    std::map<std::string, bool> placed; // those of the families, by the actor it is placed as
    for (int key = 0; key < Places::KeyCount(); ++key)
    {
        const std::string& actor = Places::KeyAt(key);
        if (actor.compare(0, 6, "Enemy_") != 0 && actor.compare(0, 11, "MiasmaSwarm") != 0)
            continue;
        for (const Places::Group& group : Places::GroupsOf(key))
        {
            const bool ranked = group.family > 0 && group.family <= static_cast<int>(s_Families.size());
            const bool present = Places::IsPresent(group, save);
            Whereabouts& of = found[ranked ? RankAt(s_Families[group.family - 1], actor, enemyLevel).counts : actor];
            bool left = false;
            for (uint32_t i = 0; i < group.count; ++i)
            {
                switch (Places::StateOf(group, i, present, save))
                {
                case Places::State::There: of.there.push_back(Places::At(group, i)); break;
                case Places::State::Done: ++of.defeated; break;
                case Places::State::Absent: ++of.absent; break;
                case Places::State::Gone: ++of.gone; continue;
                }
                left = true;
            }
            if (ranked && left)
                placed[actor] = true;
        }
    }
    // The next ranks: from the level where the one before them ends, for the enemies that are to become them
    for (const std::vector<Rank>& family : s_Families)
    {
        bool before = false;
        for (size_t i = 1; i < family.size(); ++i)
        {
            before = before || placed.count(family[i - 1].counts) != 0;
            Whereabouts& of = found[family[i].counts];
            if (before && family[i - 1].until >= enemyLevel && of.there.empty() && of.defeated == 0 && of.absent == 0 && of.from == 0.0f)
                of.from = family[i - 1].until;
        }
    }
    return found;
}

const Level::Now& Level::Current(const std::shared_ptr<const SaveParser::Save>& save)
{
    static std::shared_ptr<const SaveParser::Save> of;
    static Now now;
    if (of != save)
    {
        of = save;
        now = Compute(*save);
    }
    return now;
}

const std::map<std::string, Level::Whereabouts>& Level::WhereNow(const std::shared_ptr<const SaveParser::Save>& save)
{
    static std::shared_ptr<const SaveParser::Save> of;
    static std::map<std::string, Whereabouts> where;
    if (of != save)
    {
        of = save;
        where = Find(*save, Current(save).enemyLevel);
    }
    return where;
}
