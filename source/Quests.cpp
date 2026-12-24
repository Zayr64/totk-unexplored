#include "Quests.h"

#include <sstream>

#include "TextTable.h"

namespace
{
    std::vector<Quests::Quest> s_Quests;

    bool ReadPlace(const TextTable::Row& row, size_t at, Data::Layer& layer, Data::Point& position)
    {
        uint32_t number = 0;
        if (!TextTable::ReadHash(row[at], number) || number >= Data::LayerCount ||
            !TextTable::ReadNumber(row[at + 1], position.x) || !TextTable::ReadNumber(row[at + 2], position.height) ||
            !TextTable::ReadNumber(row[at + 3], position.z))
            return false;
        layer = static_cast<Data::Layer>(number);
        return true;
    }

    bool ReadConditionOrNone(const std::string& text, Quests::Condition& condition)
    {
        condition.clear();
        return text == "-" || Quests::ReadCondition(text, condition);
    }

    // quest, id, flag, kind, layer, x, height, z, condition, name, giver, place
    bool ReadQuest(const TextTable::Row& row, Quests::Quest& quest)
    {
        const char* const kinds[] = {"main", "adventure", "shrine", "side"};
        static_assert(sizeof(kinds) / sizeof(kinds[0]) == static_cast<size_t>(Quests::Kind::Count), "Every kind has its word");
        if (row.size() < 12 || !TextTable::ReadHash(row[2], quest.flag) || quest.flag == 0 || row[9].empty() ||
            !ReadPlace(row, 4, quest.layer, quest.position) || !ReadConditionOrNone(row[8], quest.needs))
            return false;
        size_t kind = 0;
        while (kind < sizeof(kinds) / sizeof(kinds[0]) && row[3] != kinds[kind])
            ++kind;
        quest.kind = static_cast<Quests::Kind>(kind);
        quest.name = row[9];
        quest.giver = row[10];
        quest.place = row[11];
        return quest.kind != Quests::Kind::Count;
    }

    bool Take(bool read, const std::vector<TextTable::Row>& rows, std::string& note)
    {
        s_Quests.clear();
        if (!read)
            return false;
        int bad = 0;
        bool kept = false; // the quest the steps that follow belong to
        for (const TextTable::Row& row : rows)
        {
            bool good = false;
            if (row[0] == "quest")
            {
                Quests::Quest quest;
                good = kept = ReadQuest(row, quest);
                if (good)
                    s_Quests.push_back(std::move(quest));
            }
            else if (row[0] == "step" && kept && row.size() >= 3)
            {
                Quests::Step step;
                good = TextTable::ReadHash(row[1], step.value);
                step.text = row[2];
                if (good)
                    s_Quests.back().steps.push_back(std::move(step));
            }
            else if (row[0] == "marker" && kept && row.size() >= 6 && !s_Quests.back().steps.empty())
            {
                Quests::Marker marker;
                good = ReadPlace(row, 1, marker.layer, marker.position) && ReadConditionOrNone(row[5], marker.hidden);
                if (good)
                    s_Quests.back().steps.back().markers.push_back(std::move(marker));
            }
            bad += !good;
        }
        note += ", " + std::to_string(s_Quests.size()) + " quests, " + std::to_string(bad) + " lines not read";
        return true;
    }
}

bool Quests::ReadCondition(const std::string& text, Condition& condition)
{
    condition.clear();
    std::istringstream words(text);
    std::string word;
    int depth = 0;
    while (words >> word)
    {
        Term term;
        if (word == "&" || word == "|")
        {
            term.kind = word == "&" ? Term::Kind::And : Term::Kind::Or;
            if (--depth < 1)
                return false;
        }
        else if (word == "!")
        {
            term.kind = Term::Kind::Not;
            if (depth < 1)
                return false;
        }
        else
        {
            const size_t equals = word.find('=');
            term.kind = word[0] == 'e' ? Term::Kind::Value : word[0] == 'l' ? Term::Kind::InList : Term::Kind::Flag;
            if ((word[0] != 'b') != (equals != std::string::npos) || (word[0] != 'e' && word[0] != 'b' && word[0] != 'l') ||
                !TextTable::ReadHash(word.substr(1, equals == std::string::npos ? equals : equals - 1), term.flag))
                return false;
            if (term.kind != Term::Kind::Flag)
                for (const std::string& value : TextTable::List(word.substr(equals + 1)))
                {
                    term.values.push_back(0);
                    if (!TextTable::ReadHash(value, term.values.back()))
                        return false;
                }
            if (term.kind == Term::Kind::InList && (term.values.size() != 1 || term.values[0] > 31))
                return false;
            ++depth;
        }
        condition.push_back(std::move(term));
    }
    return depth == 1;
}

bool Quests::Holds(const Condition& condition, const SaveParser::Save& save)
{
    std::vector<bool> stack;
    for (const Term& term : condition)
    {
        if (term.kind == Term::Kind::Flag)
            stack.push_back(save.Value(term.flag) != 0);
        else if (term.kind == Term::Kind::InList)
        {
            const auto list = save.lists.find(term.flag);
            stack.push_back(list != save.lists.end() && (list->second >> term.values[0] & 1));
        }
        else if (term.kind == Term::Kind::Value)
        {
            const uint32_t now = save.Value(term.flag);
            bool any = false;
            for (const uint32_t value : term.values)
                any = any || value == now;
            stack.push_back(any);
        }
        else if (term.kind == Term::Kind::Not)
            stack.back() = !stack.back();
        else
        {
            const bool last = stack.back();
            stack.pop_back();
            stack.back() = term.kind == Term::Kind::And ? stack.back() && last : stack.back() || last;
        }
    }
    return !stack.empty() && stack.back();
}

bool Quests::Parse(const std::string& text, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Parse(text, "TOTK_COMPANION_QUESTS", 1, rows, note);
    return Take(read, rows, note);
}

bool Quests::Load(const std::string& path, std::string& note)
{
    std::vector<TextTable::Row> rows;
    const bool read = TextTable::Load(path, "TOTK_COMPANION_QUESTS", 1, rows, note);
    return Take(read, rows, note);
}

const std::vector<Quests::Quest>& Quests::All()
{
    return s_Quests;
}

int Quests::StepOf(const Quest& quest, const SaveParser::Save& save)
{
    const uint32_t now = save.Value(quest.flag);
    if (now == CompleteValue)
        return Done;
    for (size_t i = 0; i < quest.steps.size(); ++i)
        if (quest.steps[i].value == now)
            return static_cast<int>(i);
    return NotTaken; // NotReady, Ready, or a save of a version without it
}

bool Quests::CanBeTaken(const Quest& quest, const SaveParser::Save& save)
{
    return save.Value(quest.flag) == ReadyValue || quest.needs.empty() || Holds(quest.needs, save);
}

bool Quests::HasMarker(const Step& step, const SaveParser::Save& save)
{
    for (const Marker& marker : step.markers)
        if (marker.hidden.empty() || !Holds(marker.hidden, save))
            return true;
    return false;
}

int Quests::WaitsFor(const Quest& quest, const SaveParser::Save& save, Until& until)
{
    // Only what all has to hold: with "or" and "not" there is no one thing to name
    for (const Term& term : quest.needs)
        if (term.kind == Term::Kind::Or || term.kind == Term::Kind::Not)
            return -1;
    for (const Term& term : quest.needs)
    {
        if (term.kind != Term::Kind::Value || Holds({term}, save))
            continue;
        for (size_t i = 0; i < s_Quests.size(); ++i)
        {
            if (s_Quests[i].flag != term.flag)
                continue;
            const bool all = term.values.size() > s_Quests[i].steps.size(); // any step, and done
            until = term.values.size() == 1 && term.values[0] == CompleteValue ? Until::Done
                    : all                                                      ? Until::Taken
                                                                               : Until::Step;
            return static_cast<int>(i);
        }
    }
    return -1;
}
