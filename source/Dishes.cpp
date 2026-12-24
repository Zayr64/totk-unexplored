#include "Dishes.h"

#include <algorithm>
#include <unordered_map>

using Cooking::Item;
using Cooking::MostItems;
using Cooking::Result;

namespace
{
    const std::string Elixir = "Item_Cook_C_17";
    constexpr size_t MostCandidates = 32; // of a search: their set is a number of 32 bits
    constexpr size_t SlotChoices = 5;     // the cheapest tried in each place of a rule

    // What sells for next to nothing because it is one of a kind
    bool IsPrized(const Item& item) { return item.price <= 1; }

    // The extract makes the dish a matter of luck, and the fairy is worth more alive
    bool LeftOut(int item)
    {
        static const std::string Extract = "Item_Material_08";
        return Cooking::IsFairy(item) || IsPrized(Cooking::Items()[item]) || Cooking::Items()[item].actor == Extract;
    }

    // The ingredients of a search, each once
    struct Candidates
    {
        std::vector<int> items;

        // The best of the stock that pass, up to `most`
        template <typename Filter, typename Better>
        void Add(const Dishes::Stock& stock, size_t most, Filter filter, Better better)
        {
            std::vector<int> passing;
            for (size_t i = 0; i < stock.size(); ++i)
            {
                const int item = static_cast<int>(i);
                if (stock[i] > 0 && !LeftOut(item) && filter(Cooking::Items()[i]) && std::find(items.begin(), items.end(), item) == items.end())
                    passing.push_back(item);
            }
            std::stable_sort(passing.begin(), passing.end(), [&](int a, int b) { return better(Cooking::Items()[a], Cooking::Items()[b]); });
            passing.resize(std::min({passing.size(), most, MostCandidates - items.size()}));
            items.insert(items.end(), passing.begin(), passing.end());
        }
    };

    bool IsEnemy(const Item& item) { return (item.tags & Cooking::Enemy) != 0; }
    bool IsFood(const Item& item) { return (item.tags & (Cooking::Enemy | Cooking::Ore | Cooking::Insect | Cooking::Golem | Cooking::Foreign)) == 0; }
    bool MoreHearts(const Item& a, const Item& b) { return a.hearts > b.hearts; }
    bool Cheaper(const Item& a, const Item& b) { return a.price < b.price; }
    bool Stronger(const Item& a, const Item& b) { return a.level > b.level; }
    bool MoreTime(const Item& a, const Item& b) { return a.time > b.time; }

    // Every pot of up to five of the candidates, within the stock
    class Search
    {
    public:
        Search(const Candidates& candidates, const Dishes::Stock& stock) : m_Items(candidates.items)
        {
            for (const int item : m_Items)
                m_Left.push_back(stock[item]);
        }

        // `visit(sum, cost, set)`: what has been added up, and which candidates are in the pot
        template <typename Visit>
        void Run(Visit visit)
        {
            Go(Cooking::Sum(), 0, 0, 0, visit);
        }

        // What the pot gives; the rule of each set of ingredients is looked for once
        Result Finish(const Cooking::Sum& sum, uint32_t set)
        {
            const auto known = m_Rules.find(set);
            if (known != m_Rules.end())
                return Cooking::Finish(sum, known->second);
            int kinds[MostItems], count = 0;
            for (size_t i = 0; i < m_Items.size(); ++i)
                if (set >> i & 1)
                    kinds[count++] = m_Items[i];
            const int rule = Cooking::RuleFor(kinds, count);
            m_Rules[set] = rule;
            return Cooking::Finish(sum, rule);
        }

    private:
        template <typename Visit>
        void Go(const Cooking::Sum& sum, int cost, uint32_t set, size_t from, Visit& visit)
        {
            for (size_t i = from; i < m_Items.size(); ++i)
            {
                if (m_Left[i] == 0)
                    continue;
                Cooking::Sum more = sum;
                more.Add(m_Items[i]);
                const int price = cost + Cooking::Items()[m_Items[i]].price;
                const uint32_t with = set | 1u << i;
                visit(more, price, with);
                if (more.count == MostItems)
                    continue;
                --m_Left[i];
                Go(more, price, with, i, visit);
                ++m_Left[i];
            }
        }

        std::vector<int> m_Items;
        std::vector<int> m_Left;
        std::unordered_map<uint32_t, int> m_Rules;
    };

    Dishes::Found Keep(const Cooking::Sum& sum, const Result& result, int cost)
    {
        Dishes::Found found;
        found.items.assign(sum.items, sum.items + sum.count);
        found.result = result;
        found.cost = cost;
        return found;
    }

    // What can go in a place of a rule
    struct Choice
    {
        int item;
        bool have;
    };

    class Finder
    {
    public:
        Finder(const Dishes::Stock& stock, int dish) : m_Stock(stock), m_Dish(Cooking::Dishes()[dish]) { m_Best.dish = dish; }

        void Try(const std::vector<Cooking::Slot>& slots)
        {
            m_Slots = &slots;
            m_Choices.clear();
            for (const Cooking::Slot& slot : slots)
                m_Choices.push_back(ChoicesOf(slot));
            Go(0, 0, 0);
        }

        const Dishes::ToMake& Best() const { return m_Best; }

    private:
        // Those of the stock, the cheapest first, then some it could be
        std::vector<Choice> ChoicesOf(const Cooking::Slot& slot) const
        {
            std::vector<int> fits;
            for (size_t i = 0; i < Cooking::Items().size(); ++i)
                if (slot.Takes(static_cast<int>(i)) && !IsPrized(Cooking::Items()[i]))
                    fits.push_back(static_cast<int>(i));
            std::stable_sort(fits.begin(), fits.end(), [](int a, int b) { return Cheaper(Cooking::Items()[a], Cooking::Items()[b]); });
            std::vector<Choice> choices;
            for (const bool have : {true, false})
            {
                size_t left = SlotChoices;
                for (const int item : fits)
                    if ((m_Stock[item] > 0) == have && left > 0)
                    {
                        choices.push_back({item, have});
                        --left;
                    }
            }
            return choices;
        }

        void Go(size_t at, int missing, int cost)
        {
            const bool found = !m_Best.parts.empty();
            if (found && (missing > m_Best.missing || (missing == m_Best.missing && cost >= m_Best.cost)))
                return;
            if (at == m_Slots->size())
            {
                if (!Gives())
                    return;
                m_Best.missing = missing;
                m_Best.cost = cost;
                m_Best.parts = m_Parts;
                return;
            }
            for (const Choice& choice : m_Choices[at])
            {
                // Not more than there are, and nothing twice among what is missing
                const int used = static_cast<int>(std::count_if(m_Parts.begin(), m_Parts.end(), [&](const Dishes::Part& p) { return p.item == choice.item; }));
                if (used > 0 && used >= (choice.have ? m_Stock[choice.item] : 1))
                    continue;
                Dishes::Part part;
                part.item = choice.item;
                part.have = choice.have;
                part.tags = choice.have ? 0 : (*m_Slots)[at].tags;
                m_Parts.push_back(part);
                Go(at + 1, missing + !choice.have, cost + (choice.have ? Cooking::Items()[choice.item].price : 0));
                m_Parts.pop_back();
            }
        }

        // Another rule before it may take the same ingredients
        bool Gives() const
        {
            if (m_Dish.how != Cooking::How::Pot && m_Dish.how != Cooking::How::Elixir)
                return true;
            std::vector<int> items;
            for (const Dishes::Part& part : m_Parts)
                items.push_back(part.item);
            const Result result = Cooking::Cook(items);
            return m_Dish.how == Cooking::How::Pot ? result.actor == m_Dish.actor : result.actor == Elixir && result.effect == m_Dish.from;
        }

        const Dishes::Stock& m_Stock;
        const Cooking::Dish& m_Dish;
        const std::vector<Cooking::Slot>* m_Slots = nullptr;
        std::vector<std::vector<Choice>> m_Choices;
        std::vector<Dishes::Part> m_Parts;
        Dishes::ToMake m_Best;
    };
}

Dishes::Best Dishes::ForEffect(const Stock& stock, int effect)
{
    Best out;
    Candidates candidates;
    candidates.Add(stock, 16, [&](const Item& i) { return i.effect == effect && i.level > 0; }, Stronger);
    if (candidates.items.empty())
        return out;
    // What only adds: time or hearts; a monster part, which an elixir needs; and the cheapest food to fill the pot
    const auto plain = [](const Item& i) { return i.effect < 0; };
    candidates.Add(stock, 3, [&](const Item& i) { return plain(i) && !IsEnemy(i) && i.time > 0; }, MoreTime);
    candidates.Add(stock, 2, [&](const Item& i) { return plain(i) && !IsEnemy(i) && i.time > 0; }, Cheaper);
    candidates.Add(stock, 2, [&](const Item& i) { return plain(i) && IsEnemy(i); }, MoreTime);
    candidates.Add(stock, 1, [&](const Item& i) { return plain(i) && IsEnemy(i); }, Cheaper);
    candidates.Add(stock, 2, [&](const Item& i) { return plain(i) && IsFood(i) && i.hearts > 0; }, MoreHearts);
    candidates.Add(stock, 1, [&](const Item& i) { return plain(i) && IsFood(i); }, Cheaper);

    Search search(candidates, stock);
    search.Run([&](const Cooking::Sum& sum, int cost, uint32_t set) {
        if (sum.effect != effect)
            return;
        // Most pots are left out before looking for their rule
        int level = 0, time = 0;
        Cooking::Strength(sum, level, time);
        const bool stronger = !out.best || level > out.best.result.level;
        if (!stronger && level < out.best.result.level)
            return;
        const bool better = stronger || time > out.best.result.time || (time == out.best.result.time && cost <= out.best.cost);
        const bool cheaper = stronger || cost <= out.cheapest.cost;
        if (!better && !cheaper)
            return;
        const Result result = search.Finish(sum, set);
        if (result.effect != effect || result.failure)
            return;
        // At the same price: more time, then more hearts
        if (stronger || time > out.best.result.time || (time == out.best.result.time && (cost < out.best.cost || (cost == out.best.cost && result.hearts > out.best.result.hearts))))
            out.best = Keep(sum, result, cost);
        if (stronger || cost < out.cheapest.cost ||
            (cost == out.cheapest.cost && (time > out.cheapest.result.time || (time == out.cheapest.result.time && result.hearts > out.cheapest.result.hearts))))
            out.cheapest = Keep(sum, result, cost);
    });
    return out;
}

Dishes::Target Dishes::Reaching(const Stock& stock, int effect, int least)
{
    Target out;
    Candidates candidates;
    const int hearty = Cooking::FindEffect("LifeMaxUp");
    if (effect < 0)
    {
        // Those that heal the most and those that heal the most for what they are worth
        const auto food = [&](const Item& i) { return IsFood(i) && i.hearts > 0 && i.effect != hearty; };
        candidates.Add(stock, 6, food, MoreHearts);
        candidates.Add(stock, 6, food, [](const Item& a, const Item& b) { return a.hearts * std::max(1, b.price) > b.hearts * std::max(1, a.price); });
    }
    else
    {
        const auto with = [&](const Item& i) { return i.effect == effect && i.level > 0; };
        candidates.Add(stock, 8, with, Stronger);
        candidates.Add(stock, 8, with, Cheaper);
        candidates.Add(stock, 1, [](const Item& i) { return i.effect < 0 && IsEnemy(i); }, Cheaper);
    }
    Search search(candidates, stock);
    search.Run([&](const Cooking::Sum& sum, int cost, uint32_t set) {
        if (effect >= 0 && sum.effect != effect)
            return;
        if (out.reached && cost > out.dish.cost)
            return;
        const Result result = search.Finish(sum, set);
        if (result.failure || (effect >= 0 ? result.effect != effect : result.effect == hearty && hearty >= 0))
            return;
        const auto amount = [&](const Result& r) { return effect < 0 ? r.hearts : r.level; };
        const int now = amount(result), before = amount(out.dish.result);
        const bool reached = now >= least;
        // The cheapest that gets there, then the one that wastes less; or the one that gets the closest
        const bool better = !out.dish || (reached != out.reached ? reached
                                          : reached              ? cost < out.dish.cost || (cost == out.dish.cost && now < before)
                                                                 : now > before || (now == before && cost < out.dish.cost));
        if (!better)
            return;
        out.dish = Keep(sum, result, cost);
        out.reached = reached;
    });
    return out;
}

std::vector<Dishes::ToMake> Dishes::NeverMade(const Stock& stock, const SaveParser::Save& save)
{
    std::vector<ToMake> all;
    const std::vector<Cooking::Dish>& dishes = Cooking::Dishes();
    for (size_t d = 0; d < dishes.size(); ++d)
    {
        const Cooking::Dish& dish = dishes[d];
        if (Cooking::IsMade(dish, save))
            continue;
        Finder finder(stock, static_cast<int>(d));
        if (dish.how == Cooking::How::Pot)
        {
            for (const Cooking::Rule& rule : Cooking::Rules())
                if (rule.result == dish.actor)
                    finder.Try(rule.slots);
        }
        else if (dish.how == Cooking::How::Elixir)
        {
            std::vector<Cooking::Slot> slots(2);
            for (size_t i = 0; i < Cooking::Items().size(); ++i)
                if (Cooking::Items()[i].effect == dish.from && (Cooking::Items()[i].tags & Cooking::Insect))
                    slots[0].items.push_back(static_cast<int>(i));
            slots[1].tags = Cooking::Enemy;
            finder.Try(slots);
        }
        else
        {
            std::vector<Cooking::Slot> slots(1);
            slots[0].items.push_back(dish.from);
            finder.Try(slots);
        }
        if (!finder.Best().parts.empty())
            all.push_back(finder.Best());
    }
    std::stable_sort(all.begin(), all.end(), [](const ToMake& a, const ToMake& b) {
        return a.missing != b.missing ? a.missing < b.missing : a.missing == 0 && a.cost < b.cost;
    });
    return all;
}
