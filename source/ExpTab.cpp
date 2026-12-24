#include "ExpTab.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "Canvas.h"
#include "ItemIcons.h"
#include "Level.h"
#include "Localization.h"
#include "Map.h"
#include "SavefileIO.h"
#include "SwitchStyle.h"

using Label = Localization::Text;

namespace
{
    // What is left in an enemy and whether there is one now, in the order of the groups
    enum Group
    {
        Available,
        BonusLeft, // every defeat that counts is there: what is left is how they are fought
        BloodMoon, // all defeated: they come back
        ByQuest,   // not there at this point of the game
        Higher,    // none is of its rank yet
        Missed,
        Complete,
        GroupCount
    };
    // Quiet, for the points in gold to stay the brightest of the section
    const glm::vec3 GroupColors[GroupCount] = {{0.50f, 0.64f, 0.52f}, {0.40f, 0.62f, 0.64f}, {0.74f, 0.40f, 0.38f}, {0.47f, 0.58f, 0.78f},
                                               {0.80f, 0.60f, 0.38f}, {0.62f, 0.50f, 0.72f}, {0.45f, 0.44f, 0.42f}};
    constexpr int Columns = 4;
    constexpr float Left = 24.0f, Gap = 10.0f;

    std::shared_ptr<const SaveParser::Save> s_Of; // the save the groups were made from
    std::vector<int> s_Rows[GroupCount];          // of Level::Enemies(), those worth the most first
    int s_Group = -1; // -1: the first with enemies
    int s_Cursor = 0, s_Scroll = 0;
    bool s_Request = false;

    std::string Say(Label label)
    {
        return Localization::Get(label);
    }

    const Level::Now& Now()
    {
        return Level::Current(SavefileIO::CurrentState.save);
    }

    const Level::Whereabouts& WhereOf(int enemy)
    {
        static const Level::Whereabouts nowhere;
        const std::map<std::string, Level::Whereabouts>& where = Level::WhereNow(SavefileIO::CurrentState.save);
        const auto found = where.find(Level::Enemies()[enemy].actor);
        return found == where.end() ? nowhere : found->second;
    }

    Group GroupOf(int enemy)
    {
        const Level::Progress& progress = Now().enemies[enemy];
        const Level::Whereabouts& where = WhereOf(enemy);
        if (progress.Complete())
            return Complete;
        if (!where.there.empty())
            return progress.AllDefeats(Level::Enemies()[enemy]) ? BonusLeft : Available;
        return where.defeated > 0 ? BloodMoon : where.absent > 0 ? ByQuest : where.from > 0.0f ? Higher : Missed;
    }

    void KeepGroups()
    {
        if (s_Of == SavefileIO::CurrentState.save)
            return;
        s_Of = SavefileIO::CurrentState.save;
        for (std::vector<int>& rows : s_Rows)
            rows.clear();
        for (int i = 0; i < static_cast<int>(Level::Enemies().size()); ++i)
            s_Rows[GroupOf(i)].push_back(i);
        for (std::vector<int>& rows : s_Rows)
            std::stable_sort(rows.begin(), rows.end(), [](int a, int b) { return Level::Enemies()[a].point > Level::Enemies()[b].point; });
    }

    int Shown()
    {
        if (s_Group >= 0 && !s_Rows[s_Group].empty())
            return s_Group;
        for (int g = 0; g < GroupCount; ++g)
            if (!s_Rows[g].empty())
                return g;
        return 0;
    }

    bool OnMap(int enemy)
    {
        return !WhereOf(enemy).there.empty();
    }

    std::string Decimal(float number)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(number));
        return text;
    }

    // The ranks an enemy goes through: those of a variant, which counts as another, are the other's
    std::vector<const std::vector<Level::Rank>*> Families()
    {
        std::vector<const std::vector<Level::Rank>*> families;
        for (const std::vector<Level::Rank>& family : Level::Families())
            if (family[0].counts == family[0].actor)
                families.push_back(&family);
        return families;
    }

    // Each family at the rank it has now, and the level of the next one
    void FamilyCards(float top)
    {
        constexpr float Height = 60.0f;
        const std::vector<const std::vector<Level::Rank>*> families = Families();
        const float count = static_cast<float>(families.size());
        const float width = (Canvas::Width - 2.0f * Left - Gap * (count - 1.0f)) / count;
        const float level = Now().enemyLevel;
        for (size_t i = 0; i < families.size(); ++i)
        {
            const std::vector<Level::Rank>& family = *families[i];
            const int rank = Level::FirstRankAt(family, level);
            const float x = Left + static_cast<float>(i) * (width + Gap);
            Canvas::RoundRect(x, top, width, Height, 10.0f, Canvas::CardColor);
            ItemIcons::Enemy(family[rank].counts, x + 8.0f, top + 8.0f, 44.0f);
            const float textLeft = x + 58.0f, room = width - 64.0f;
            if (rank + 1 == static_cast<int>(family.size()))
            {
                Canvas::Text(Canvas::Fit(Say(Label::ExpTopRank), Canvas::SmallText, room), textLeft, top + 35.0f, Canvas::SmallText, SwitchStyle::Good);
                continue;
            }
            const std::string next = Say(Label::ExpNextRank) + " " + std::to_string(static_cast<int>(std::lround(family[rank].until)));
            Canvas::Text(Canvas::Fit(next, Canvas::SmallText, room), textLeft, top + 30.0f, Canvas::SmallText, SwitchStyle::TextColor);
            const float from = rank > 0 ? family[rank - 1].until : 0.0f;
            const float part = std::max(0.0f, std::min(1.0f, (level - from) / (family[rank].until - from)));
            Canvas::RoundRect(textLeft, top + 40.0f, room, 6.0f, 3.0f, SwitchStyle::Lift(0.10f));
            if (part > 0.0f)
                Canvas::RoundRect(textLeft, top + 40.0f, std::max(6.0f, room * part), 6.0f, 3.0f, glm::vec4(SwitchStyle::Gold, 1.0f));
        }
    }

    void Tile(int enemy, Group group, float x, float top, float width, float height, bool selected)
    {
        const Level::Enemy& data = Level::Enemies()[enemy];
        const Level::Progress& progress = Now().enemies[enemy];
        const bool dim = group == Complete || group == Missed;
        if (selected)
            Canvas::Selected(x, top, width, height, 10.0f);
        else
            Canvas::RoundRect(x, top, width, height, 10.0f, dim ? SwitchStyle::Lift(0.02f) : Canvas::CardColor);
        ItemIcons::Enemy(data.actor, x + 10.0f, top + 7.0f, 42.0f, glm::vec4(1.0f, 1.0f, 1.0f, dim ? 0.6f : 1.0f));
        const float left = x + 62.0f;
        // With no room for it all, what tells it from another of the same name, "(Depths)", goes in the last line
        const float room = width - 70.0f;
        const bool fits = Canvas::TextWidth(data.name, Canvas::SmallText) * Canvas::LeastShrink <= room;
        const size_t which = fits ? std::string::npos : data.name.find(" (");
        Canvas::TextIn(data.name.substr(0, which), left, top + 18.0f, Canvas::SmallText, room,
                       dim ? SwitchStyle::TextDim : SwitchStyle::TextColor);
        // A dot for each defeat that counts, filled for those done
        for (int i = 0; i < std::min(data.most, 10); ++i)
            Canvas::RoundRect(left + 13.0f * static_cast<float>(i), top + 24.0f, 9.0f, 9.0f, 4.5f,
                              i < progress.defeats ? glm::vec4(dim ? SwitchStyle::TextDim : SwitchStyle::Gold, 1.0f) : SwitchStyle::Lift(0.10f));
        const float points = progress.base + progress.bonus;
        const float after = Canvas::Text(Canvas::Number(static_cast<int>(points)), left, top + 50.0f, Canvas::SmallText,
                                         points > 0.0f && !dim ? SwitchStyle::Gold : SwitchStyle::TextDim);
        const std::string rest = group == Higher ? Say(Label::ExpFromLevel) + " " + std::to_string(static_cast<int>(std::lround(WhereOf(enemy).from)))
                                                 : Say(Label::Of) + " " + Canvas::Number(static_cast<int>(progress.most));
        const float end = Canvas::Text(rest, after + 8.0f, top + 50.0f, Canvas::SmallText, SwitchStyle::TextDim);
        if (which == std::string::npos)
            return;
        const std::string kind = data.name.substr(which + 1);
        if (Canvas::TextWidth(kind, Canvas::SmallText) * Canvas::LeastShrink <= left + room - end - 8.0f)
            Canvas::TextIn(kind, end + 8.0f, top + 50.0f, Canvas::SmallText, left + room - end - 8.0f, SwitchStyle::TextDim);
    }
}

bool ExpTab::HasData()
{
    return !Level::Enemies().empty();
}

bool ExpTab::TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first)
{
    if (!s_Request)
        return false;
    s_Request = false;
    sets.clear();
    const std::vector<int>& rows = s_Rows[Shown()];
    for (size_t i = 0; i < rows.size(); ++i)
    {
        if (!OnMap(rows[i]))
            continue;
        const Level::Enemy& enemy = Level::Enemies()[rows[i]];
        if (static_cast<int>(i) == s_Cursor)
            first = static_cast<int>(sets.size());
        PlaceLayer::Set set;
        set.name = enemy.name;
        set.amount = std::to_string(Now().enemies[rows[i]].defeats) + "/" + std::to_string(enemy.most);
        set.picture = ItemIcons::EnemyPath(enemy.actor);
        set.places = WhereOf(rows[i]).there;
        sets.push_back(std::move(set));
    }
    return !sets.empty();
}

void ExpTab::Update(const PadState& pad)
{
    if (!SavefileIO::CurrentState.loadedSavefile)
        return;
    KeepGroups();
    const u64 pressed = padGetButtonsDown(&pad);
    if (pressed & (HidNpadButton_ZL | HidNpadButton_ZR))
    {
        int group = Shown();
        do
            group = (group + (pressed & HidNpadButton_ZR ? 1 : GroupCount - 1)) % GroupCount;
        while (s_Rows[group].empty());
        s_Group = group;
        s_Cursor = s_Scroll = 0;
    }
    const std::vector<int>& rows = s_Rows[Shown()];
    Canvas::MoveInGrid(s_Cursor, static_cast<int>(rows.size()), Columns, pressed, padGetButtons(&pad));
    s_Request = (pressed & HidNpadButton_A) && !rows.empty() && OnMap(rows[s_Cursor]);
}

void ExpTab::Render()
{
    std::vector<Ui::Hint> hints = {{"L R", Say(Label::HintSection), 1}};
    if (!SavefileIO::CurrentState.loadedSavefile)
    {
        Canvas::Message(Say(Label::ReadingSave));
        Canvas::Footer(hints);
        return;
    }
    KeepGroups();
    const Level::Now& now = Now();
    const std::string enemies = std::to_string(now.kinds) + " " + Say(Label::Of) + " " + std::to_string(Level::Enemies().size()) + " " + Say(Label::ExpEnemies);
    float y = Canvas::StatCards({{Say(Label::ExpPoints) + ", " + enemies, Canvas::Number(static_cast<int>(now.points)), SwitchStyle::Gold,
                                  Say(Label::Of) + " " + Canvas::Number(static_cast<int>(now.mostPoints)), now.points / now.mostPoints, 2.4f},
                                 {Say(Label::ExpEnemyLevel), Decimal(now.enemyLevel), SwitchStyle::TextColor, std::string(), -1.0f, 1.0f},
                                 {Say(Label::ExpWeaponLevel), Decimal(now.weaponLevel), SwitchStyle::TextColor, std::string(), -1.0f, 1.0f}},
                                Canvas::HeaderHeight + 14.0f) + 12.0f;
    FamilyCards(y);
    y += 70.0f;

    const int shown = Shown();
    float x = Left;
    int groups = 0;
    for (int g = 0; g < GroupCount; ++g)
    {
        if (s_Rows[g].empty())
            continue;
        ++groups;
        const std::string label = Say(static_cast<Label>(static_cast<int>(Label::ExpAvailable) + g)) + "  " + std::to_string(s_Rows[g].size());
        const float width = Canvas::TextWidth(label, Canvas::SmallText) + 42.0f;
        Canvas::RoundRect(x, y, width, 32.0f, 16.0f, g == shown ? SwitchStyle::Lift(0.16f) : Canvas::CardColor);
        Canvas::RoundRect(x + 13.0f, y + 11.0f, 10.0f, 10.0f, 5.0f, glm::vec4(GroupColors[g], 1.0f));
        Canvas::Text(label, x + 30.0f, y + 22.0f, Canvas::SmallText, g == shown ? SwitchStyle::Gold : SwitchStyle::TextDim);
        x += width + 6.0f;
    }
#ifdef COMPANION_LOG_CARDS
    if (x > Canvas::Width - 18.0f)
        printf("CHIPSOVER\t%.1f\n", x);
#endif
    y += 40.0f;
    if (shown == BonusLeft)
    {
        Canvas::Text(Say(Label::ExpHowBonus), Left + 4.0f, y + 16.0f, Canvas::SmallText, SwitchStyle::TextDim);
        y += 26.0f;
    }

    const std::vector<int>& rows = s_Rows[shown];
    constexpr float Height = 56.0f, Step = Height + 5.0f;
    const float width = (Canvas::Width - 2.0f * Left - Gap * (Columns - 1)) / Columns;
    const int lines = (static_cast<int>(rows.size()) + Columns - 1) / Columns;
    const int visible = std::max(1, static_cast<int>((Canvas::Height - Canvas::FooterHeight - y) / Step));
    Canvas::KeepInView(s_Cursor / Columns, s_Scroll, lines, visible);
    for (int i = s_Scroll * Columns; i < static_cast<int>(rows.size()) && i < (s_Scroll + visible) * Columns; ++i)
        Tile(rows[i], static_cast<Group>(shown), Left + static_cast<float>(i % Columns) * (width + Gap),
             y + static_cast<float>(i / Columns - s_Scroll) * Step, width, Height, i == s_Cursor);
    Canvas::ScrollBar(y, static_cast<float>(visible) * Step - 5.0f, lines, visible, s_Scroll);

    hints.push_back({"Up/Down", Say(Label::HintMove), 0});
    if (groups > 1)
        hints.push_back({"ZL ZR", Say(Label::HintGroup), 3});
    if (!rows.empty() && OnMap(rows[s_Cursor]))
        hints.push_back({"A", Say(Label::HintShowOnMap), 3});
    if (Map::CanSync())
        hints.push_back({"-", Say(Label::HintSync), 1});
    hints.push_back({"+", Say(Label::HintExit), 2});
    Canvas::Footer(hints);
}
