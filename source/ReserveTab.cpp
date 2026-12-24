#include "ReserveTab.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "Armor.h"
#include "Canvas.h"
#include "ItemIcons.h"
#include "Localization.h"
#include "Map.h"
#include "Materials.h"
#include "Origins.h"
#include "SavefileIO.h"
#include "SwitchStyle.h"

using Label = Localization::Text;

namespace
{
    enum Group
    {
        ForUpgrades, // short for the armor in the pouch
        ForNewArmor, // and for the one that is not
        Enough,
        NoUse, // no armor left takes it
        GroupCount
    };
    constexpr float SourceLine = 24.0f, UseLine = 27.0f;

    std::shared_ptr<const SaveParser::Save> s_PlanOf; // the save it was made from
    Armor::Plan s_Armor;
    Materials::Plan s_Plan;
    std::vector<int> s_Rows; // of Materials::All(), in the list's order
    std::vector<int> s_GroupOf; // of each row
    int s_Counts[GroupCount] = {};
    Canvas::List s_List;
    bool s_Request = false;

    std::vector<Origins::Origin> s_Origins; // where the material shown comes from
    int s_OriginsOf = -1;                   // the material

    std::string Say(Label label)
    {
        return Localization::Get(label);
    }

    Group GroupOf(const Materials::Need& need)
    {
        return need.have < need.own               ? ForUpgrades
               : need.have < need.own + need.rest ? ForNewArmor
               : need.own + need.rest > 0         ? Enough
                                                  : NoUse;
    }

    void KeepPlan()
    {
        if (s_PlanOf == SavefileIO::CurrentState.save)
            return;
        s_PlanOf = SavefileIO::CurrentState.save;
        s_OriginsOf = -1;
        s_Armor = Armor::MakePlan(*s_PlanOf);
        s_Plan = Materials::MakePlan(s_Armor, *s_PlanOf);
        s_Rows.clear();
        for (int i = 0; i < static_cast<int>(s_Plan.needs.size()); ++i)
            s_Rows.push_back(i);
        // The most missing first, then the most free
        const auto amount = [](int row) {
            const Materials::Need& need = s_Plan.needs[row];
            return need.have < need.own + need.rest ? need.Goal() - need.have : need.Free();
        };
        std::stable_sort(s_Rows.begin(), s_Rows.end(), [&](int a, int b) {
            const Group first = GroupOf(s_Plan.needs[a]), second = GroupOf(s_Plan.needs[b]);
            return first != second ? first < second : amount(a) > amount(b);
        });
        s_GroupOf.clear();
        std::fill(std::begin(s_Counts), std::end(s_Counts), 0);
        for (const int row : s_Rows)
        {
            s_GroupOf.push_back(GroupOf(s_Plan.needs[row]));
            ++s_Counts[s_GroupOf.back()];
        }
    }

    void KeepOrigins(int index)
    {
        if (index == s_OriginsOf)
            return;
        s_OriginsOf = index;
        s_Origins = Origins::Of(index, s_PlanOf);
    }

    // "3/45", or what is left over of what is enough, as "+12"
    std::string AmountText(const Materials::Need& need, bool detail)
    {
        const Group group = GroupOf(need);
        if (group == NoUse)
            return Canvas::Number(need.have);
        if (group == Enough && need.Free() > 0)
            return detail ? Canvas::Number(need.Free()) + " " + Say(Label::ReserveSpare) : "+" + Canvas::Number(need.Free());
        return Canvas::Number(need.have) + "/" + Canvas::Number(need.Goal());
    }

    glm::vec3 BarColor(Group group)
    {
        return group == ForUpgrades ? SwitchStyle::Warn : group == ForNewArmor ? SwitchStyle::TextDim : SwitchStyle::Good;
    }

    glm::vec3 AmountColor(Group group)
    {
        return group == ForUpgrades ? SwitchStyle::Warn : group == ForNewArmor ? SwitchStyle::TextColor : group == Enough ? SwitchStyle::Good : SwitchStyle::TextDim;
    }

    void Bar(const Materials::Need& need, float x, float top, float width, float height)
    {
        Canvas::RoundRect(x, top, width, height, height * 0.5f, SwitchStyle::Lift(0.10f));
        const float part = need.Goal() > 0 ? std::min(1.0f, static_cast<float>(need.have) / static_cast<float>(need.Goal())) : 0.0f;
        if (part > 0.0f)
            Canvas::RoundRect(x, top, std::max(height, width * part), height, height * 0.5f, glm::vec4(BarColor(GroupOf(need)), 1.0f));
    }

    void OriginsColumn(float x, float y, float width, float bottom)
    {
        Canvas::Text(Say(Label::ReserveFrom), x, y, Canvas::SmallText, SwitchStyle::TextDim);
        if (s_Origins.empty())
        {
            Canvas::Text(Say(Label::ReserveNowhere), x, y + SourceLine + 2.0f, Canvas::SmallText, SwitchStyle::TextDim);
            return;
        }
        y += 2.0f;
        for (size_t i = 0; i < s_Origins.size(); ++i)
        {
            y += SourceLine;
            const size_t left = s_Origins.size() - i;
            if (left > 1 && y + SourceLine > bottom)
            {
                Canvas::Text("+" + std::to_string(left), x, y, Canvas::SmallText, SwitchStyle::TextDim);
                return;
            }
            const Origins::Origin& origin = s_Origins[i];
            const std::string count = Canvas::Number(static_cast<int>(origin.places.size()));
            const bool none = origin.places.empty();
            // Its chance stays whole
            const size_t chance = origin.label.back() == '%' ? origin.label.rfind(' ') : origin.label.size();
            Canvas::TextIn(origin.label.substr(0, chance), x, y, Canvas::SmallText, width - Canvas::TextWidth(count, Canvas::SmallText) - 12.0f,
                           none ? SwitchStyle::TextDim : SwitchStyle::Accent, origin.label.substr(chance));
            Canvas::TextRight(count, x + width, y, Canvas::SmallText, none ? SwitchStyle::TextDim : SwitchStyle::TextColor);
        }
    }

    // The armor that takes it: the picture, the amount, the piece and the stars
    void UsesColumn(const Materials::Need& need, float x, float y, float width, float bottom)
    {
        const std::string star = "\xE2\x98\x85";
        size_t next = 0;
        for (const bool own : {true, false})
        {
            const size_t end = own ? std::count_if(need.uses.begin(), need.uses.end(), [](const Materials::Use& u) { return u.own; }) : need.uses.size();
            if (next == end)
                continue;
            if (y > bottom)
                return;
            const float after = Canvas::Text(Say(own ? Label::ReserveUpgrades : Label::ReserveArmorToGet), x, y, Canvas::SmallText,
                                             own && need.have < need.own ? SwitchStyle::Warn : SwitchStyle::TextDim);
            Canvas::Text(Canvas::Number(own ? need.own : need.rest), after + 10.0f, y, Canvas::SmallText, SwitchStyle::TextDim);
            y += 28.0f;
            // The second title and a line of its own keep their room
            const float limit = own && end < need.uses.size() ? bottom - 28.0f - UseLine : bottom;
            for (; next < end; ++next)
            {
                if (y > limit || (end - next > 1 && y + UseLine > limit))
                {
                    Canvas::Text("+" + std::to_string(end - next), x, y, Canvas::SmallText, SwitchStyle::TextDim);
                    y += UseLine;
                    next = end;
                    break;
                }
                const Materials::Use& use = need.uses[next];
                const Armor::Piece& piece = Armor::Pieces()[use.piece];
                const std::string stars = star + std::to_string(use.from) + (use.to > use.from ? "-" + std::to_string(use.to) : std::string());
                const std::string amount = Canvas::Number(use.amount);
                const float starsWidth = Canvas::TextWidth(stars, Canvas::SmallText);
                ItemIcons::Item(piece.actor, x, y - 19.0f, 24.0f);
                Canvas::TextRight(amount, x + 62.0f, y, Canvas::SmallText, SwitchStyle::TextColor);
                Canvas::TextIn(piece.name, x + 72.0f, y, Canvas::SmallText, width - 72.0f - starsWidth - 8.0f,
                             own ? SwitchStyle::TextColor : SwitchStyle::TextDim);
                Canvas::TextRight(stars, x + width, y, Canvas::SmallText, own ? SwitchStyle::Gold : SwitchStyle::TextDim);
                y += UseLine;
            }
            y += 6.0f;
        }
    }

    void Detail(int index, float x, float top, float width)
    {
        const Materials::Material& material = Materials::All()[index];
        const Materials::Need& need = s_Plan.needs[index];
        const float bottom = Canvas::Height - Canvas::FooterHeight - 14.0f;
        const std::string amount = AmountText(need, true);
        constexpr float NameScale = 0.48f;
        ItemIcons::Item(material.actor, x, top + 2.0f, 48.0f);
        Canvas::TextIn(material.name, x + 60.0f, top + 34.0f, NameScale, width - 60.0f - Canvas::TextWidth(amount, 0.46f) - 16.0f,
                       SwitchStyle::TextColor);
        Canvas::TextRight(amount, x + width, top + 34.0f, 0.46f, AmountColor(GroupOf(need)));
        Bar(need, x, top + 60.0f, width, 10.0f);
        const float y = top + 104.0f;
        KeepOrigins(index);
        if (need.uses.empty())
        {
            OriginsColumn(x, y, width * 0.6f, bottom);
            return;
        }
        const float from = width * 0.43f;
        OriginsColumn(x, y, from, bottom);
        UsesColumn(need, x + from + 26.0f, y, width - from - 26.0f, bottom);
    }

    bool OnMap(int index)
    {
        KeepOrigins(index);
        return !s_Origins.empty() && !s_Origins[0].places.empty();
    }
}

bool ReserveTab::HasData()
{
    return !Materials::All().empty();
}

bool ReserveTab::TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first)
{
    if (!s_Request)
        return false;
    s_Request = false;
    sets.clear();
    first = 0;
    const int index = s_Rows[s_List.cursor];
    Origins::AddTo(sets, index, AmountText(s_Plan.needs[index], false), s_Origins);
    return !sets.empty();
}

void ReserveTab::Update(const PadState& pad)
{
    if (!SavefileIO::CurrentState.loadedSavefile)
        return;
    KeepPlan();
    if (s_Rows.empty())
        return;
    const u64 pressed = padGetButtonsDown(&pad);
    const int count = static_cast<int>(s_Rows.size());
    if (pressed & (HidNpadButton_ZL | HidNpadButton_ZR))
    {
        // The first of the next group; back, of this one or of the one before
        int at = s_List.cursor;
        const int group = s_GroupOf[at];
        if (pressed & HidNpadButton_ZR)
        {
            while (at < count && s_GroupOf[at] == group)
                ++at;
            at %= count;
        }
        else
        {
            if (at == 0 || s_GroupOf[at - 1] != group)
                at = (at + count - 1) % count;
            while (at > 0 && s_GroupOf[at - 1] == s_GroupOf[at])
                --at;
        }
        s_List.cursor = at;
        s_List.scroll = count * 2; // the list brings it down to the cursor, which stays at the top
        return;
    }
    Canvas::MoveInList(s_List, count, pressed, padGetButtons(&pad));
    s_Request = (pressed & HidNpadButton_A) && OnMap(s_Rows[s_List.cursor]);
}

void ReserveTab::Render()
{
    std::vector<Ui::Hint> hints = {{"L R", Say(Label::HintSection), 1}};
    if (!SavefileIO::CurrentState.loadedSavefile)
    {
        Canvas::Message(Say(Label::ReadingSave));
        Canvas::Footer(hints);
        return;
    }
    KeepPlan();
    const int rupees = s_PlanOf->rupees;
    const std::string later = s_Plan.upgradesLater > 0 ? "+" + std::to_string(s_Plan.upgradesLater) + " " + Say(Label::ReserveAfterFairy) : std::string();
    const float top = Canvas::StatCards(
        {{Say(Label::GreatFairies), std::to_string(s_Armor.fairies), SwitchStyle::TextColor, Say(Label::Of) + " " + std::to_string(s_Armor.maxFairies), -1.0f, 0.7f},
         {Say(Label::ReserveUpgradesLeft), std::to_string(s_Plan.upgrades), SwitchStyle::TextColor, later, -1.0f, 1.25f},
         {Say(Label::ReserveRupeesUpgrades), Canvas::Number(s_Plan.ownRupees), rupees >= s_Plan.ownRupees ? SwitchStyle::Good : SwitchStyle::Gold, std::string(), -1.0f, 1.0f},
         {Say(Label::ReserveRupeesArmor), Canvas::Number(s_Plan.restRupees),
          rupees >= s_Plan.ownRupees + s_Plan.restRupees ? SwitchStyle::Good : SwitchStyle::Gold, std::string(), -1.0f, 1.0f}},
        Canvas::HeaderHeight + 14.0f) + 14.0f;

    std::vector<std::string> titles;
    for (int g = 0; g < GroupCount; ++g)
        titles.push_back(Say(static_cast<Label>(static_cast<int>(Label::ReserveForUpgrades) + g)) + "   " + std::to_string(s_Counts[g]));
    Canvas::GroupedList(s_List, s_GroupOf, titles, top, Canvas::Height - Canvas::FooterHeight, [&](int i, float y) {
        constexpr float BarWidth = 64.0f, BarRight = Canvas::ListWidth - 26.0f - 86.0f;
        const Materials::Material& material = Materials::All()[s_Rows[i]];
        const Materials::Need& need = s_Plan.needs[s_Rows[i]];
        // The few names with no room for it go without their bar
        const float room = BarRight - BarWidth - 12.0f - 56.0f;
        const bool any = need.own + need.rest > 0, bar = any && Canvas::TextWidth(material.name, Canvas::RowText) * Canvas::LeastShrink <= room;
        ItemIcons::Item(material.actor, 20.0f, y + 4.0f, 26.0f, glm::vec4(1.0f, 1.0f, 1.0f, need.have > 0 ? 1.0f : 0.5f));
        Canvas::TextIn(material.name, 56.0f, y + 23.0f, Canvas::RowText, bar ? room : BarRight - (any ? 0.0f : -40.0f) - 56.0f,
                       need.have > 0 || any ? SwitchStyle::TextColor : SwitchStyle::TextDim);
        if (bar)
            Bar(need, BarRight - BarWidth, y + 13.0f, BarWidth, 8.0f);
        Canvas::TextRight(AmountText(need, false), Canvas::ListWidth - 26.0f, y + 23.0f, Canvas::SmallText, AmountColor(GroupOf(need)));
    });
    if (s_Rows.empty())
    {
        Canvas::Footer(hints);
        return;
    }
    const int shown = s_Rows[s_List.cursor];
    Detail(shown, Canvas::ListWidth + 32.0f, top, Canvas::Width - Canvas::ListWidth - 64.0f);
    hints.push_back({"Up/Down", Say(Label::HintMove), 0});
    hints.push_back({"Left/Right", Say(Label::HintPage), 1});
    hints.push_back({"ZL ZR", Say(Label::HintGroup), 3});
    if (OnMap(shown))
        hints.push_back({"A", Say(Label::HintShowOnMap), 3});
    if (Map::CanSync())
        hints.push_back({"-", Say(Label::HintSync), 1});
    hints.push_back({"+", Say(Label::HintExit), 2});
    Canvas::Footer(hints);
}
