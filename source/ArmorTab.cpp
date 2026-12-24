#include "ArmorTab.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "Armor.h"
#include "Canvas.h"
#include "Chests.h"
#include "ItemIcons.h"
#include "Localization.h"
#include "Map.h"
#include "SavefileIO.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"

using Armor::State;
using Label = Localization::Text;

namespace
{
    const std::string Star = "\xE2\x98\x85";
    const std::string Dot = " \xC2\xB7 ";
    const glm::vec3 StarOff(0.36f, 0.34f, 0.30f);

    // How a piece to get is got, in the order of the list
    enum Way
    {
        ForSale,
        InChest,
        SaleLater,
        OtherWay,
        WayCount
    };

    Armor::Plan s_Plan;
    std::shared_ptr<const SaveParser::Save> s_PlanOf; // the save it was made from
    Canvas::List s_List;
    int s_Group = -1; // a State; -1: the first with pieces
    int s_Request = -1;

    std::string Say(Label label)
    {
        return Localization::Get(label);
    }

    Label After(Label first, int index)
    {
        return static_cast<Label>(static_cast<int>(first) + index);
    }

    void KeepPlan()
    {
        if (s_PlanOf == SavefileIO::CurrentState.save)
            return;
        s_PlanOf = SavefileIO::CurrentState.save;
        s_Plan = Armor::MakePlan(*s_PlanOf);
    }

    std::vector<int> Groups()
    {
        std::vector<int> groups;
        for (int state = 0; state < static_cast<int>(State::Count); ++state)
            if (std::any_of(s_Plan.pieces.begin(), s_Plan.pieces.end(),
                            [&](const Armor::Status& s) { return static_cast<int>(s.state) == state; }))
                groups.push_back(state);
        return groups;
    }

    // The group shown: the one chosen while it has pieces, else the first
    int Group(const std::vector<int>& groups)
    {
        return std::find(groups.begin(), groups.end(), s_Group) != groups.end() || groups.empty() ? s_Group : groups[0];
    }

    bool ToGet(State state)
    {
        return state == State::Missing || state == State::NotCarried;
    }

    // A place that has nothing to do with the piece now: who sells it again only to who had it, or a chest opened
    bool Hidden(const Armor::Source& source, const Armor::Status& status)
    {
        return source.chest != 0 ? status.ever >= 0 : source.stock == Armor::Source::Stock::AfterHad && status.ever < 0;
    }

    Way WayOf(int piece)
    {
        Way way = OtherWay;
        for (const Armor::Source& source : Armor::Pieces()[piece].sources)
        {
            if (Hidden(source, s_Plan.pieces[piece]))
                continue;
            const Way here = source.chest != 0 ? InChest
                             : Armor::IsOpen(source, s_Plan.pieces[piece], *s_PlanOf) ? ForSale
                                                                                      : SaleLater;
            way = std::min(way, here);
        }
        return way;
    }

    // The pieces of the group shown, in the list's order
    std::vector<int> Rows(int group)
    {
        std::vector<int> rows;
        for (int i = 0; i < static_cast<int>(s_Plan.pieces.size()); ++i)
            if (static_cast<int>(s_Plan.pieces[i].state) == group)
                rows.push_back(i);
        if (ToGet(static_cast<State>(group)))
            std::stable_sort(rows.begin(), rows.end(), [](int a, int b) { return WayOf(a) < WayOf(b); });
        return rows;
    }

    bool OnMap(int piece)
    {
        const Armor::Status& status = s_Plan.pieces[piece];
        const std::vector<Armor::Source>& sources = Armor::Pieces()[piece].sources;
        return ToGet(status.state) && std::any_of(sources.begin(), sources.end(), [&](const Armor::Source& s) {
            return Armor::IsOpen(s, status, *s_PlanOf);
        });
    }

    // One for each star the piece can have, gold up to the best level had
    float StarsWidth(const Armor::Piece& piece, float scale)
    {
        return piece.MaxStars() * (Canvas::TextWidth(Star, scale) + 1.0f);
    }

    void Stars(int piece, float x, float baseline, float scale)
    {
        for (int i = 0; i < Armor::Pieces()[piece].MaxStars(); ++i)
            x = Canvas::Text(Star, x, baseline, scale, i < s_Plan.pieces[piece].ever ? SwitchStyle::Gold : StarOff) + 1.0f;
    }

    int Have(const std::string& item)
    {
        const auto found = s_PlanOf->materials.find(item);
        return found == s_PlanOf->materials.end() ? 0 : found->second;
    }

    // Its picture, its name, and how many there are of how many it takes. The y of the next one.
    float NeedRow(const std::string& item, int need, float x, float y, float width)
    {
        const int have = item.empty() ? s_PlanOf->rupees : Have(item);
        if (item.empty())
            ItemIcons::Ui("rupee", x + 1.0f, y - 21.0f, 24.0f);
        else
            ItemIcons::Item(item, x, y - 22.0f, 26.0f);
        const std::string amount = Canvas::Number(have) + "/" + Canvas::Number(need);
        const std::string name = item.empty() ? Say(Label::Rupees) : Armor::MaterialName(item);
        Canvas::TextIn(name, x + 38.0f, y, Canvas::RowText, width - 48.0f - Canvas::TextWidth(amount, Canvas::RowText),
                       SwitchStyle::TextColor);
        Canvas::TextRight(amount, x + width, y, Canvas::RowText, have >= need ? SwitchStyle::Good : SwitchStyle::Warn);
        return y + 32.0f;
    }

    // A line of the places where a piece is got: several of the same kind are one
    struct Line
    {
        std::string who;
        std::string where;
        int price = 0;
        bool poes = false;
        bool open = false;
        int count = 1;
    };

    std::vector<Line> Lines(int piece)
    {
        std::vector<Line> lines;
        const Armor::Status& status = s_Plan.pieces[piece];
        for (const Armor::Source& source : Armor::Pieces()[piece].sources)
        {
            if (Hidden(source, status))
                continue;
            Line line;
            line.open = Armor::IsOpen(source, status, *s_PlanOf);
            line.price = source.price;
            line.poes = source.poes;
            line.who = source.who.empty() ? Say(Label::ArmorStatue) : source.who;
            line.where = source.place.empty() ? Data::LayerName(source.layer) : source.place;
            if (source.chest != 0)
            {
                line.who = Say(Label::ArmorChest);
                for (const Chests::Chest& chest : Chests::Rare())
                    if (chest.id == source.chest && !chest.cave.empty())
                        line.where = chest.cave;
            }
            const auto same = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return l.who == line.who && l.open == line.open; });
            if (same == lines.end())
                lines.push_back(line);
            else
                ++same->count;
        }
        for (Line& line : lines)
            if (line.count > 1)
                line.where = std::to_string(line.count) + " " + Say(Label::ArmorPlaces);
        return lines;
    }

    std::string StateText(int index)
    {
        const Armor::Piece& piece = Armor::Pieces()[index];
        const Armor::Status& status = s_Plan.pieces[index];
        const std::string next = Star + std::to_string(status.now + 1);
        switch (status.state)
        {
        case State::UpgradeNow: return Say(Label::ArmorReadyFor) + " " + next;
        case State::NeedsFairy: return next + ": " + Say(Label::ArmorNeedsFairy);
        case State::Missing: return Say(Label::ArmorMissing);
        case State::NotCarried: return Say(Label::ArmorHadNotCarried);
        case State::Short:
        {
            const std::vector<Armor::Need>& needs = piece.levels[status.now + 1].needs;
            const bool materials = std::any_of(needs.begin(), needs.end(), [](const Armor::Need& n) { return Have(n.item) < n.count; });
            return next + ": " + Say(materials ? Label::ArmorShortMaterials : Label::ArmorShortRupees);
        }
        default: return Say(piece.MaxStars() > 0 ? Label::ArmorAllStars : Label::ArmorNoUpgrades);
        }
    }

    glm::vec3 StateColor(State state)
    {
        return state == State::UpgradeNow ? SwitchStyle::Good
               : state == State::Short    ? SwitchStyle::Warn
               : state == State::Complete ? SwitchStyle::Gold
               : state == State::Missing  ? SwitchStyle::TextColor
                                          : SwitchStyle::TextDim;
    }

    void Detail(int index, float x, float top, float width)
    {
        constexpr float Box = 104.0f, TextLeft = 122.0f, NameScale = 0.48f;
        const Armor::Piece& piece = Armor::Pieces()[index];
        const Armor::Status& status = s_Plan.pieces[index];
        const float bottom = Canvas::Height - Canvas::FooterHeight;
        Canvas::RoundRect(x, top, Box, Box, 12.0f, Canvas::CardColor);
        ItemIcons::Item(piece.actor, x + 8.0f, top + 8.0f, Box - 16.0f, glm::vec4(1.0f, 1.0f, 1.0f, status.now < 0 ? 0.5f : 1.0f));
        float y = top + 30.0f;
        for (const std::string& line : Canvas::Wrap(piece.name, NameScale, width - TextLeft))
        {
            Canvas::Text(line, x + TextLeft, y, NameScale, SwitchStyle::TextColor);
            y += 27.0f;
        }
        const std::string slot = Say(After(Label::ArmorHead, piece.slot));
        Canvas::Text(Canvas::Fit(piece.effect.empty() ? slot : slot + Dot + piece.effect, Canvas::SmallText, width - TextLeft),
                     x + TextLeft, y - 1.0f, Canvas::SmallText, SwitchStyle::TextDim);
        Stars(index, x + TextLeft, y + 32.0f, NameScale);
        y = std::max(top + Box, y + 32.0f) + 34.0f;

        Canvas::Text(StateText(index), x, y, 0.42f, StateColor(status.state));
        if (status.shares)
        {
            y += 26.0f;
            Canvas::Text(Say(Label::ArmorShares), x, y, Canvas::SmallText, SwitchStyle::TextDim);
        }
        if (status.state == State::Complete)
            return;
        if (!ToGet(status.state))
        {
            const Armor::Level& next = piece.levels[status.now + 1];
            y += 46.0f;
            for (const Armor::Need& need : next.needs)
                y = NeedRow(need.item, need.count, x, y, width);
            NeedRow(std::string(), next.rupees, x, y, width);
            return;
        }
        // Who has it, and the price; under it where
        const std::vector<Line> lines = Lines(index);
        if (lines.empty())
            Canvas::Text(Say(Label::ArmorOtherWay), x, y + 32.0f, Canvas::RowText, SwitchStyle::TextDim);
        for (const Line& line : lines)
        {
            if (y + 58.0f > bottom)
                break;
            const std::string price = line.price > 0 ? Canvas::Number(line.price) + (line.poes ? " " + Say(Label::Poes) : "") : "";
            const float priceWidth = price.empty() ? 0.0f : Canvas::TextWidth(price, Canvas::RowText) + 30.0f;
            y += 32.0f;
            Canvas::RoundRect(x, y - 13.0f, 8.0f, 8.0f, 4.0f, glm::vec4(line.open ? SwitchStyle::Accent : SwitchStyle::TextDim, 1.0f));
            Canvas::Text(Canvas::Fit(line.who, Canvas::RowText, width - 32.0f - priceWidth), x + 20.0f, y, Canvas::RowText,
                         line.open ? SwitchStyle::TextColor : SwitchStyle::TextDim);
            if (!price.empty())
                Canvas::TextRight(price, x + width, y, Canvas::RowText, SwitchStyle::Gold);
            if (!price.empty() && !line.poes)
                ItemIcons::Ui("rupee", x + width - priceWidth + 4.0f, y - 19.0f, 22.0f);
            y += 22.0f;
            Canvas::Text(Canvas::Fit(line.open ? line.where : Say(Label::ArmorNotForSaleYet) + Dot + line.where, Canvas::SmallText,
                                     width - 20.0f), x + 20.0f, y, Canvas::SmallText, SwitchStyle::TextDim);
        }
    }
}

bool ArmorTab::HasData()
{
    return !Armor::Pieces().empty();
}

int ArmorTab::TakeRequest()
{
    const int request = s_Request;
    s_Request = -1;
    return request;
}

void ArmorTab::Update(const PadState& pad)
{
    if (!SavefileIO::CurrentState.loadedSavefile)
        return;
    KeepPlan();
    const u64 pressed = padGetButtonsDown(&pad);
    const std::vector<int> groups = Groups();
    const int count = static_cast<int>(groups.size());
    if (count > 0 && (pressed & (HidNpadButton_ZL | HidNpadButton_ZR)))
    {
        const int at = static_cast<int>(std::find(groups.begin(), groups.end(), Group(groups)) - groups.begin());
        s_Group = groups[(at + (pressed & HidNpadButton_ZR ? 1 : count - 1)) % count];
        s_List = Canvas::List();
        return; // its lines are known once it is drawn
    }
    const std::vector<int> rows = Rows(Group(groups));
    if (rows.empty())
        return;
    Canvas::MoveInList(s_List, static_cast<int>(rows.size()), pressed, padGetButtons(&pad));
    if ((pressed & HidNpadButton_A) && OnMap(rows[s_List.cursor]))
        s_Request = rows[s_List.cursor];
}

void ArmorTab::Render()
{
    std::vector<Ui::Hint> hints = {{"L R", Say(Label::HintSection), 1}};
    if (!SavefileIO::CurrentState.loadedSavefile)
    {
        Canvas::Message(Say(Label::ReadingSave));
        Canvas::Footer(hints);
        return;
    }
    KeepPlan();
    const auto part = [](int done, int all) { return all > 0 ? static_cast<float>(done) / static_cast<float>(all) : 0.0f; };
    const auto of = [](int all) { return Say(Label::Of) + " " + std::to_string(all); };
    const int pieces = static_cast<int>(s_Plan.pieces.size());
    const float cards = Canvas::StatCards(
        {{Say(Label::ArmorPieces), std::to_string(s_Plan.had), SwitchStyle::TextColor, of(pieces), part(s_Plan.had, pieces), 1.0f},
         {Say(Label::ArmorStars), std::to_string(s_Plan.stars), SwitchStyle::Gold, of(s_Plan.maxStars), part(s_Plan.stars, s_Plan.maxStars), 1.0f},
         {Say(Label::ArmorUpgradeNow), std::to_string(s_Plan.ready), s_Plan.ready > 0 ? SwitchStyle::Good : SwitchStyle::TextDim,
          s_Plan.readyAtOnce < s_Plan.ready ? Say(Label::ArmorMaterialsFor) + " " + std::to_string(s_Plan.readyAtOnce) : std::string(), -1.0f, 1.0f},
         {Say(Label::GreatFairies), std::to_string(s_Plan.fairies), SwitchStyle::TextColor, of(s_Plan.maxFairies), -1.0f, 0.7f}},
        Canvas::HeaderHeight + 14.0f);

    // The groups, a chip each, the one shown lit
    const std::vector<int> groups = Groups();
    const int group = Group(groups);
    float x = 24.0f, top = cards + 14.0f;
    for (const int g : groups)
    {
        const auto count = std::count_if(s_Plan.pieces.begin(), s_Plan.pieces.end(),
                                         [&](const Armor::Status& s) { return static_cast<int>(s.state) == g; });
        const std::string label = Say(After(Label::ArmorUpgradeNow, g)) + "  " + std::to_string(count);
        const float width = Canvas::TextWidth(label, Canvas::SmallText) + 24.0f;
        Canvas::RoundRect(x, top, width, 32.0f, 16.0f, g == group ? SwitchStyle::Lift(0.16f) : Canvas::CardColor);
        Canvas::Text(label, x + 12.0f, top + 22.0f, Canvas::SmallText, g == group ? SwitchStyle::Gold : SwitchStyle::TextDim);
        x += width + 6.0f;
    }
#ifdef COMPANION_LOG_CARDS
    if (x > Canvas::Width - 18.0f)
        printf("CHIPSOVER\t%.1f\n", x);
#endif
    top += 44.0f;

    // Those to get, under how they are got
    const std::vector<int> rows = Rows(group);
    std::vector<int> groupOf;
    int ways[WayCount] = {};
    for (const int row : rows)
    {
        groupOf.push_back(ToGet(static_cast<State>(group)) ? WayOf(row) : 0);
        ++ways[groupOf.back()];
    }
    std::vector<std::string> titles;
    for (int way = 0; way < WayCount; ++way)
        titles.push_back(ToGet(static_cast<State>(group)) ? Say(After(Label::ArmorForSale, way)) + "   " + std::to_string(ways[way]) : std::string());
    Canvas::GroupedList(s_List, groupOf, titles, top, Canvas::Height - Canvas::FooterHeight, [&](int i, float y) {
        const Armor::Piece& piece = Armor::Pieces()[rows[i]];
        const bool carried = s_Plan.pieces[rows[i]].now >= 0;
        const float stars = piece.MaxStars() > 0 ? StarsWidth(piece, 0.34f) + 10.0f : 0.0f;
        ItemIcons::Item(piece.actor, 20.0f, y + 4.0f, 26.0f, glm::vec4(1.0f, 1.0f, 1.0f, carried ? 1.0f : 0.5f));
        Canvas::TextIn(piece.name, 56.0f, y + 23.0f, Canvas::RowText, Canvas::ListWidth - 86.0f - stars,
                     carried ? SwitchStyle::TextColor : SwitchStyle::TextDim);
        Stars(rows[i], Canvas::ListWidth - 16.0f - stars, y + 23.0f, 0.34f);
    });
    if (!rows.empty())
        Detail(rows[s_List.cursor], Canvas::ListWidth + 32.0f, top, Canvas::Width - Canvas::ListWidth - 64.0f);

    hints.push_back({"Up/Down", Say(Label::HintMove), 0});
    if (s_List.lines > s_List.visible)
        hints.push_back({"Left/Right", Say(Label::HintPage), 2});
    if (groups.size() > 1)
        hints.push_back({"ZL ZR", Say(Label::HintGroup), 3});
    if (!rows.empty() && OnMap(rows[s_List.cursor]))
        hints.push_back({"A", Say(Label::HintShowOnMap), 3});
    if (Map::CanSync())
        hints.push_back({"-", Say(Label::HintSync), 1});
    hints.push_back({"+", Say(Label::HintExit), 2});
    Canvas::Footer(hints);
}
