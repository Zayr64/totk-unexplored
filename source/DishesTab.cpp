#include "DishesTab.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Armor.h"
#include "Canvas.h"
#include "Cooking.h"
#include "Dishes.h"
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
    enum class Kind
    {
        Effect,
        Stamina, // the cheapest that refills it
        Hearts,  // the cheapest that heals them
        New      // the dishes never made
    };

    // One line of the list
    struct Goal
    {
        Kind kind = Kind::Effect;
        int effect = -1;
        std::string label;
        std::string detail;
        Dishes::Best best;
        Dishes::Target target, hearty;
    };

    // What each effect does, in the order of the list
    const char* const EffectTexts[] = {"AttackUp", "DefenseUp", "AllSpeed", "QuietnessUp", "ResistHot", "ResistCold", "ResistElectric", "ResistBurn",
                                       "MiasmaGuard", "NotSlippy", "SwimSpeedUp", "LightEmission", "AttackUpHot", "AttackUpCold", "AttackUpThunderstorm",
                                       "LifeMaxUp", "LifeRepair", "ExStaminaMaxUp", "StaminaRecover"};
    constexpr int WheelLevels = 5; // of stamina, to a wheel
    const glm::vec4 HeartRed(0.92f, 0.25f, 0.28f, 1.0f), HeartYellow(0.98f, 0.85f, 0.20f, 1.0f);
    const glm::vec3 TimeGreen(0.10f, 0.83f, 0.30f); // the game's
    constexpr float PartLine = 30.0f, RowHeight = 54.0f;

    std::shared_ptr<const SaveParser::Save> s_Of; // the save all this was made from
    bool s_Whole = false;  // the whole pouch, not only what the armor leaves
    std::vector<Goal> s_Goals;
    std::vector<Dishes::ToMake> s_New;
    std::vector<int> s_Have, s_Free; // of each ingredient
    int s_Made = 0;
    int s_MaxHearts = 12, s_MaxStamina = WheelLevels; // quarters, and levels of the effect

    Canvas::List s_List;    // the goals
    bool s_Second = false;  // the other dish of the goal
    bool s_InBook = false;  // the cursor is in the dishes never made
    Canvas::List s_Book;
    bool s_Request = false;

    std::string Say(Label label)
    {
        return Localization::Get(label);
    }

    Label Of(Label first, int i)
    {
        return static_cast<Label>(static_cast<int>(first) + i);
    }

    void MakeGoals()
    {
        s_Goals.clear();
        Goal book;
        book.kind = Kind::New;
        book.label = Say(Label::DishesNew);
        s_Goals.push_back(book);
        int order = 0;
        for (const char* const code : EffectTexts)
        {
            Goal goal;
            goal.effect = Cooking::FindEffect(code);
            goal.kind = std::strcmp(code, "StaminaRecover") == 0 ? Kind::Stamina : Kind::Effect;
            goal.detail = Say(Of(Label::DishesAttack, order++));
            if (goal.effect < 0)
                continue;
            goal.label = Cooking::Effects()[goal.effect].word;
            s_Goals.push_back(goal);
        }
        Goal goal;
        goal.kind = Kind::Hearts;
        goal.label = Say(Label::DishesFullHeal);
        goal.detail = Say(Label::DishesHearts);
        s_Goals.push_back(goal);
    }

    void Cook()
    {
        const Dishes::Stock& stock = s_Whole ? s_Have : s_Free;
        for (Goal& goal : s_Goals)
        {
            if (goal.kind == Kind::Effect)
                goal.best = Dishes::ForEffect(stock, goal.effect);
            else if (goal.kind == Kind::Stamina)
                goal.target = Dishes::Reaching(stock, goal.effect, s_MaxStamina);
            else if (goal.kind == Kind::Hearts)
            {
                goal.target = Dishes::Reaching(stock, -1, s_MaxHearts);
                const int hearty = Cooking::FindEffect("LifeMaxUp");
                goal.hearty = hearty < 0 ? Dishes::Target() : Dishes::Reaching(stock, hearty, 1);
            }
        }
        s_New = Dishes::NeverMade(stock, *s_Of);
        s_Book.cursor = std::max(0, std::min(s_Book.cursor, static_cast<int>(s_New.size()) - 1));
        s_InBook = s_InBook && !s_New.empty();
    }

    void Keep()
    {
        if (s_Of == SavefileIO::CurrentState.save)
            return;
        s_Of = SavefileIO::CurrentState.save;
        if (s_Goals.empty())
            MakeGoals();
        const Materials::Plan plan = Materials::MakePlan(Armor::MakePlan(*s_Of), *s_Of);
        s_Have.clear();
        s_Free.clear();
        for (const Cooking::Item& item : Cooking::Items())
        {
            const auto have = s_Of->materials.find(item.actor);
            const int material = Materials::Find(item.actor);
            s_Have.push_back(have == s_Of->materials.end() ? 0 : have->second);
            s_Free.push_back(material < 0 ? s_Have.back() : plan.needs[material].Free());
        }
        const uint32_t hearts = s_Of->Value(SaveParser::Hash("PlayerStatus.MaxLife")), stamina = s_Of->Value(SaveParser::Hash("PlayerStatus.MaxStamina"));
        s_MaxHearts = hearts > 0 && hearts <= 160 ? static_cast<int>(hearts) : 12;
        float wheels = 0.0f; // a thousand each
        std::memcpy(&wheels, &stamina, sizeof(wheels));
        s_MaxStamina = wheels >= 1000.0f && wheels <= 3000.0f ? static_cast<int>(std::ceil(wheels * WheelLevels / 1000.0f)) : WheelLevels;
        s_Made = 0;
        for (const Cooking::Dish& dish : Cooking::Dishes())
            s_Made += Cooking::IsMade(dish, *s_Of);
        Cook();
    }

    // --- Numbers as text ---

    std::string Clock(int seconds)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
        return text;
    }

    std::string Hearts(int quarters)
    {
        char text[16];
        std::snprintf(text, sizeof(text), quarters % 4 == 0 ? "%.0f" : quarters % 2 == 0 ? "%.1f" : "%.2f", quarters / 4.0);
        return text;
    }

    std::string Wheels(int levels)
    {
        char text[16];
        std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(levels) / WheelLevels);
        return text;
    }

    bool Is(int effect, const char* code)
    {
        return effect >= 0 && Cooking::Effects()[effect].code == code;
    }

    std::string Strength(const Cooking::Result& r)
    {
        if (r.effect < 0)
            return Hearts(r.hearts) + " " + Say(Label::DishesUnitHearts);
        if (Is(r.effect, "LifeMaxUp"))
            return "+" + Hearts(r.level) + " " + Say(Label::DishesUnitYellow);
        if (Is(r.effect, "LifeRepair"))
            return Say(Label::DishesMends) + " " + Hearts(r.level) + " " + Say(Label::DishesUnitHearts);
        if (Is(r.effect, "StaminaRecover"))
            return Wheels(r.level) + " " + Say(Label::DishesUnitWheels);
        if (Is(r.effect, "ExStaminaMaxUp"))
            return "+" + Wheels(r.level) + " " + Say(Label::DishesUnitWheels);
        return Say(Label::DishesLevel) + " " + std::to_string(r.level) + "  " + Clock(r.time);
    }

    void EffectIcon(int effect, float x, float top, float size)
    {
        if (effect < 0 || Is(effect, "LifeMaxUp"))
            ItemIcons::Ui("heart", x, top, size, effect < 0 ? HeartRed : HeartYellow);
        else
            ItemIcons::Ui(Cooking::Effects()[effect].code, x, top, size);
    }

    // The effect, its time in the game's green, and the hearts
    void ResultLine(const Cooking::Result& r, float x, float baseline)
    {
        constexpr float Scale = 0.42f, Icon = 34.0f;
        const float top = baseline - 25.0f;
        if (r.effect >= 0)
        {
            EffectIcon(r.effect, x, top, Icon);
            if (Cooking::IsTimed(r.effect))
            {
                x = Canvas::Text(Say(Label::DishesLevel) + " " + std::to_string(r.level), x + Icon + 6.0f, baseline, Scale, SwitchStyle::Gold) + 16.0f;
                ItemIcons::Ui("clock", x, top + 2.0f, Icon - 4.0f, glm::vec4(TimeGreen, 1.0f));
                x = Canvas::Text(Clock(r.time), x + Icon, baseline, Scale, TimeGreen) + 18.0f;
            }
            else
                x = Canvas::Text(Strength(r), x + Icon + 6.0f, baseline, Scale, SwitchStyle::Gold) + 18.0f;
            if (Is(r.effect, "LifeMaxUp"))
            {
                Canvas::Text(Say(Label::DishesEveryHeart), x, baseline, Scale * 0.9f, SwitchStyle::TextDim);
                return;
            }
        }
        if (r.effect >= 0 && r.hearts == 0)
            return;
        ItemIcons::Ui("heart", x, top, Icon, HeartRed);
        Canvas::Text(Hearts(r.hearts), x + Icon + 6.0f, baseline, Scale, SwitchStyle::Gold);
    }

    // "Critical 30%: +3 hearts or +5:00"
    std::string CriticalText(const Cooking::Result& r)
    {
        const Cooking::Luck luck = Cooking::LuckOf(r);
        std::vector<std::string> options;
        if (luck.hearts > 0)
            options.push_back("+" + Hearts(luck.hearts) + " " + Say(Label::DishesUnitHearts));
        if (luck.level > 0)
        {
            const bool wheels = Is(r.effect, "StaminaRecover") || Is(r.effect, "ExStaminaMaxUp"), hearts = Is(r.effect, "LifeMaxUp") || Is(r.effect, "LifeRepair");
            options.push_back("+" + (wheels   ? Wheels(luck.level) + " " + Say(Label::DishesUnitWheels)
                                     : hearts ? Hearts(luck.level) + " " + Say(Is(r.effect, "LifeMaxUp") ? Label::DishesUnitYellow : Label::DishesUnitHearts)
                                              : std::to_string(luck.level) + " " + Say(Label::DishesCriticalLevel)));
        }
        if (luck.time > 0)
            options.push_back("+" + Clock(luck.time));
        std::string text = Say(Label::DishesCritical) + " " + std::to_string(r.critical) + "%";
        for (size_t i = 0; i < options.size(); ++i)
            text += (i == 0 ? ": " : " " + Say(Label::DishesOr) + " ") + options[i];
        return text;
    }

    // --- A dish to cook ---

    struct Shown
    {
        const Dishes::Found* dish;
        Label title;
        Label hint; // of A, when the other one shows
    };

    std::vector<Shown> ShownOf(const Goal& goal)
    {
        std::vector<Shown> shown;
        if (goal.kind == Kind::Effect && goal.best.best)
        {
            shown.push_back({&goal.best.best, Label::DishesBest, Label::HintBest});
            if (goal.best.cheapest.cost < goal.best.best.cost)
                shown.push_back({&goal.best.cheapest, Label::DishesCheapest, Label::HintCheapest});
        }
        if (goal.kind == Kind::Stamina && goal.target.dish)
            shown.push_back({&goal.target.dish, goal.target.reached ? Label::DishesCheapestStamina : Label::DishesMostStamina, Label::HintCheapest});
        if (goal.kind == Kind::Hearts && goal.target.dish)
            shown.push_back({&goal.target.dish, goal.target.reached ? Label::DishesCheapestHeal : Label::DishesMostHeal, Label::HintCheapest});
        if (goal.kind == Kind::Hearts && goal.hearty.dish)
            shown.push_back({&goal.hearty.dish, Label::DishesAnyHearty, Label::HintYellowHearts});
        return shown;
    }

    // The short result in the list; `found`: whether there is one
    std::string Summary(const Goal& goal, bool& found)
    {
        const std::string nothing = Say(s_Whole ? Label::DishesNothing : Label::DishesNothingFree);
        found = true;
        if (goal.kind == Kind::New)
        {
            const int now = static_cast<int>(std::count_if(s_New.begin(), s_New.end(), [](const Dishes::ToMake& d) { return d.missing == 0; }));
            found = now > 0;
            return s_New.empty() ? std::to_string(s_Made) + "/" + std::to_string(Cooking::Dishes().size()) : std::to_string(now) + " " + Say(Label::DishesToCook);
        }
        const Dishes::Found& dish = goal.kind == Kind::Effect ? goal.best.best : goal.target.dish;
        if (dish)
        {
            Cooking::Result result = dish.result;
            if (goal.kind == Kind::Hearts)
                result.effect = -1;
            return Strength(result);
        }
        found = goal.kind == Kind::Hearts && static_cast<bool>(goal.hearty.dish);
        return found ? Say(Label::DishesHeartyDish) : nothing;
    }

    // Smaller before it takes two lines
    std::vector<std::string> NameLines(const std::string& name, float width, float& scale)
    {
        for (scale = 0.54f; scale > 0.46f && Canvas::TextWidth(name, scale) > width;)
            scale -= 0.02f;
        if (Canvas::TextWidth(name, scale) <= width)
            return {name};
        std::vector<std::string> lines = Canvas::Wrap(name, scale, width);
        lines.resize(std::min<size_t>(lines.size(), 2));
        for (std::string& line : lines)
            line = Canvas::Fit(line, scale, width);
        return lines;
    }

    void DrawDish(const Dishes::Found& dish, const std::string& title, float x, float top, float width)
    {
        const int card = Cooking::DishOf(dish.result);
        const float after = Canvas::Text(Canvas::Fit(title, Canvas::SmallText, width), x, top, Canvas::SmallText, SwitchStyle::Accent) + 14.0f;
        if (card >= 0 && !Cooking::IsMade(Cooking::Dishes()[card], *s_Of))
        {
            const std::string mark = Say(Label::DishesNeverMade);
            const float pill = Canvas::TextWidth(mark, Canvas::SmallText) + 18.0f;
            const float left = after + pill <= x + width ? after : x + width - pill, y = after + pill <= x + width ? top - 17.0f : top + 160.0f;
            Canvas::RoundRect(left, y, pill, 23.0f, 11.5f, glm::vec4(SwitchStyle::Gold, 0.18f));
            Canvas::Text(mark, left + 9.0f, y + 17.0f, Canvas::SmallText, SwitchStyle::Gold);
        }
        float scale = 0.0f, y = top + 34.0f;
        const std::vector<std::string> lines = NameLines(Cooking::NameOf(dish.result), width, scale);
        for (size_t i = 0; i < lines.size(); ++i)
            Canvas::Text(lines[i], x, y + 28.0f * i, scale, SwitchStyle::TextColor);
        y += 28.0f * (lines.size() - 1);

        // As the game shows it in the pouch, on the right of what makes it
        constexpr float Picture = 112.0f;
        ItemIcons::Item(Cooking::PictureOf(dish.result), x + width - Picture, y + 10.0f, Picture);
        const float room = width - Picture - 20.0f;
        for (size_t i = 0; i < dish.items.size(); ++i)
        {
            const int item = dish.items[i];
            if (std::find(dish.items.begin(), dish.items.begin() + i, item) != dish.items.begin() + i)
                continue;
            y += PartLine;
            const int count = static_cast<int>(std::count(dish.items.begin(), dish.items.end(), item));
            // Which come out of what the armor takes
            const int reserved = std::max(0, count - s_Free[item]);
            const std::string held = reserved > 0 ? std::to_string(reserved) + " " + Say(Label::DishesReserved) : std::string();
            const float heldWidth = held.empty() ? 0.0f : Canvas::TextWidth(held, Canvas::SmallText) + 16.0f;
            ItemIcons::Item(Cooking::Items()[item].actor, x + 4.0f, y - 22.0f, 30.0f);
            const float end = Canvas::Text(Canvas::Fit(std::to_string(count) + "x " + Cooking::Items()[item].name, 0.40f, room - 44.0f - heldWidth), x + 44.0f, y,
                                           0.40f, SwitchStyle::TextColor);
            if (!held.empty())
                Canvas::Text(held, end + 16.0f, y, Canvas::SmallText, SwitchStyle::Warn);
        }
        y += 38.0f;
        ResultLine(dish.result, x, y);
        Canvas::Text(Canvas::Fit(CriticalText(dish.result), Canvas::SmallText, width), x, y + 30.0f, Canvas::SmallText, SwitchStyle::TextDim);
    }

    // --- The dishes never made ---

    // "another" when what the dish has already is of the same kind
    std::string NameOf(const Dishes::Part& part, const std::vector<Dishes::Part>& parts)
    {
        for (int t = 0; !part.have && t < Cooking::TagCount; ++t)
            if (part.tags >> t & 1)
            {
                const bool more = std::any_of(parts.begin(), parts.end(), [&](const Dishes::Part& other) { return other.have && (Cooking::Items()[other.item].tags >> t & 1); });
                return Say(more ? Label::DishesAnother : Label::DishesAny) + " " + Say(Of(Label::DishesTagGolem, t));
            }
        return Cooking::Items()[part.item].name;
    }

    void DrawBook(float x, float top, float width)
    {
        s_Book.visible = std::max(1, static_cast<int>((Canvas::Height - Canvas::FooterHeight - 6.0f - top) / RowHeight));
        s_Book.lines = static_cast<int>(s_New.size());
        Canvas::KeepInView(s_Book.cursor, s_Book.scroll, s_Book.lines, s_Book.visible);
        for (int i = s_Book.scroll; i < std::min(s_Book.lines, s_Book.scroll + s_Book.visible); ++i)
        {
            const Dishes::ToMake& make = s_New[i];
            const Cooking::Dish& dish = Cooking::Dishes()[make.dish];
            const float y = top + (i - s_Book.scroll) * RowHeight;
            if (s_InBook && i == s_Book.cursor)
                Canvas::Selected(x - 6.0f, y + 1.0f, width + 12.0f, RowHeight - 3.0f, 6.0f);
            else if (i > s_Book.scroll && !(s_InBook && i == s_Book.cursor + 1))
                Canvas::Rect(x, y - 1.0f, width, 1.0f, SwitchStyle::Lift(0.10f));
            ItemIcons::Item(dish.actor, x, y + 4.0f, RowHeight - 9.0f, glm::vec4(1.0f, 1.0f, 1.0f, make.missing == 0 ? 1.0f : 0.55f));
            float icons = x + width - 2.0f;
            for (size_t p = make.parts.size(); p-- > 0;)
            {
                icons -= 30.0f;
                ItemIcons::Item(Cooking::Items()[make.parts[p].item].actor, icons, y + 2.0f, 27.0f, glm::vec4(1.0f, 1.0f, 1.0f, make.parts[p].have ? 1.0f : 0.4f));
            }
            const float left = x + RowHeight + 2.0f, room = x + width - 2.0f - left;
            Canvas::Text(Canvas::Fit(dish.name, 0.40f, icons - 12.0f - left), left, y + 22.0f, 0.40f, make.missing == 0 ? SwitchStyle::TextColor : SwitchStyle::TextDim);
            // What is missing stands out, and comes first
            std::vector<Dishes::Part> parts = make.parts;
            std::stable_partition(parts.begin(), parts.end(), [](const Dishes::Part& part) { return !part.have; });
            float at = left;
            for (size_t p = 0; p <= parts.size(); ++p)
            {
                const bool last = p == parts.size();
                const std::string how = dish.how == Cooking::How::Fire     ? Say(Label::DishesOnFire)
                                        : dish.how == Cooking::How::Cold   ? Say(Label::DishesInCold)
                                        : dish.how == Cooking::How::Spring ? Say(Label::DishesInSpring)
                                                                           : std::string();
                if (last && how.empty())
                    break;
                const std::string text = last ? " " + how : NameOf(parts[p], parts) + (p + 1 < parts.size() ? ", " : "");
                const std::string fit = Canvas::Fit(text, Canvas::SmallText, left + room - at);
                at = Canvas::Text(fit, at, y + 43.0f, Canvas::SmallText, last || parts[p].have ? SwitchStyle::TextDim : SwitchStyle::Warn);
                if (fit != text)
                    break;
            }
        }
        Canvas::ScrollBar(top, s_Book.visible * RowHeight, s_Book.lines, s_Book.visible, s_Book.scroll);
    }

    // The places of what is missing for the dish under the cursor
    std::vector<PlaceLayer::Set> Missing()
    {
        std::vector<PlaceLayer::Set> sets;
        for (const Dishes::Part& part : s_New[s_Book.cursor].parts)
        {
            const int material = part.have ? -1 : Materials::Find(Cooking::Items()[part.item].actor);
            if (material >= 0)
                Origins::AddTo(sets, material, std::string(), Origins::Of(material, s_Of));
        }
        return sets;
    }

    // Whether there are any, looked for once for each dish
    bool HasPlaces()
    {
        static const SaveParser::Save* of = nullptr;
        static int dish = -1;
        static bool has = false;
        const int now = s_New[s_Book.cursor].dish;
        if (of != s_Of.get() || dish != now)
        {
            of = s_Of.get();
            dish = now;
            has = !Missing().empty();
        }
        return has;
    }
}

bool DishesTab::HasData()
{
    return !Cooking::Dishes().empty();
}

bool DishesTab::TakeRequest(std::vector<PlaceLayer::Set>& sets, int& first)
{
    if (!s_Request)
        return false;
    s_Request = false;
    first = 0;
    sets = Missing();
    return !sets.empty();
}

void DishesTab::Update(const PadState& pad)
{
    if (!SavefileIO::CurrentState.loadedSavefile)
        return;
    Keep();
    const u64 pressed = padGetButtonsDown(&pad);
    if (pressed & HidNpadButton_Y)
    {
        s_Whole = !s_Whole;
        s_Second = false;
        Cook();
        return;
    }
    if (s_InBook)
    {
        const int count = static_cast<int>(s_New.size());
        if (pressed & HidNpadButton_B)
            s_InBook = false;
        else if (pressed & (HidNpadButton_ZL | HidNpadButton_ZR))
        {
            // To the first that misses one more ingredient, or as many as the ones before
            const auto start = [&](int at) {
                while (at > 0 && s_New[at - 1].missing == s_New[at].missing)
                    --at;
                return at;
            };
            int at = s_Book.cursor;
            if (pressed & HidNpadButton_ZR)
            {
                while (at < count && s_New[at].missing == s_New[s_Book.cursor].missing)
                    ++at;
                at %= count;
            }
            else
                at = start(at) < at ? start(at) : start((at + count - 1) % count);
            s_Book.cursor = at;
            s_Book.scroll = at; // at the top
        }
        else
        {
            Canvas::MoveInList(s_Book, count, pressed, padGetButtons(&pad));
            s_Request = (pressed & HidNpadButton_A) && HasPlaces();
        }
        return;
    }
    const int before = s_List.cursor;
    Canvas::MoveInList(s_List, static_cast<int>(s_Goals.size()), pressed, padGetButtons(&pad));
    if (s_List.cursor != before)
        s_Second = false;
    else if (pressed & HidNpadButton_A)
    {
        const Goal& goal = s_Goals[s_List.cursor];
        if (goal.kind == Kind::New)
            s_InBook = !s_New.empty();
        else if (ShownOf(goal).size() > 1)
            s_Second = !s_Second;
    }
}

void DishesTab::Render()
{
    std::vector<Ui::Hint> hints = {{"L R", Say(Label::HintSection), 1}};
    if (!SavefileIO::CurrentState.loadedSavefile)
    {
        Canvas::Message(Say(Label::ReadingSave));
        Canvas::Footer(hints);
        return;
    }
    Keep();
    const float top = Canvas::HeaderHeight + 1.0f;
    Canvas::GroupedList(s_List, std::vector<int>(s_Goals.size(), 0), {std::string()}, top, Canvas::Height - Canvas::FooterHeight, [&](int i, float y) {
        const Goal& goal = s_Goals[i];
        if (goal.kind == Kind::New)
            ItemIcons::Ui("tab-dishes", 20.0f, y + 3.0f, 28.0f);
        else
            EffectIcon(goal.kind == Kind::Hearts ? -1 : goal.effect, 20.0f, y + 3.0f, 28.0f);
        const float after = Canvas::Text(goal.label, 60.0f, y + 24.0f, 0.42f, SwitchStyle::TextColor);
        bool found = false;
        const std::string summary = Summary(goal, found);
        Canvas::TextRight(Canvas::Fit(summary, Canvas::RowText, Canvas::ListWidth - 26.0f - after - 14.0f), Canvas::ListWidth - 26.0f, y + 24.0f, Canvas::RowText,
                          found ? SwitchStyle::Gold : SwitchStyle::TextDim);
    });

    const Goal& goal = s_Goals[s_List.cursor];
    const float x = Canvas::ListWidth + 32.0f, width = Canvas::Width - x - 32.0f;
    float y = top + 32.0f;
    std::string heading = goal.label + " (" + goal.detail + ")";
    if (goal.kind == Kind::New)
        heading = Say(Label::DishesMade) + " " + std::to_string(s_Made) + " " + Say(Label::Of) + " " + std::to_string(Cooking::Dishes().size());
    Canvas::Text(Canvas::Fit(heading, 0.40f, width), x, y, 0.40f, SwitchStyle::TextDim);
    if (s_InBook)
        Canvas::TextRight(std::to_string(s_Book.cursor + 1) + "/" + std::to_string(s_New.size()), x + width, y, Canvas::SmallText, SwitchStyle::TextDim);
    if (s_Whole)
    {
        y += 24.0f;
        Canvas::Text(Canvas::Fit(Say(Label::DishesWhole), Canvas::SmallText, width), x, y, Canvas::SmallText, SwitchStyle::Warn);
    }
    const std::vector<Shown> shown = ShownOf(goal);
    if (goal.kind == Kind::New && !s_New.empty())
        DrawBook(x, y + 14.0f, width);
    else if (shown.empty())
    {
        const std::string none = Say(goal.kind == Kind::New ? Label::DishesAllMade : s_Whole ? Label::DishesNonePouch : Label::DishesNoneFree);
        for (const std::string& line : Canvas::Wrap(none, 0.42f, width))
            Canvas::Text(line, x, y += 46.0f, 0.42f, SwitchStyle::TextColor);
    }
    else
    {
        const size_t i = s_Second && shown.size() > 1 ? 1 : 0;
        const std::string number = shown.size() > 1 ? "   " + std::to_string(i + 1) + " " + Say(Label::Of) + " " + std::to_string(shown.size()) : std::string();
        DrawDish(*shown[i].dish, Say(shown[i].title) + number, x, y + 42.0f, width);
        if (shown.size() > 1)
            hints.push_back({"A", Say(shown[1 - i].hint), 3});
    }
    hints.push_back({"Up/Down", Say(Label::HintMove), 0});
    if (s_InBook)
    {
        hints.push_back({"ZL ZR", Say(Label::HintGroup), 1});
        if (HasPlaces())
            hints.push_back({"A", Say(Label::HintShowOnMap), 3});
        hints.push_back({"B", Say(Label::HintBack), 2});
    }
    else if (goal.kind == Kind::New && !s_New.empty())
        hints.push_back({"A", Say(Label::HintSeeList), 3});
    hints.push_back({"Y", Say(s_Whole ? Label::HintWholePouch : Label::HintFreeOnly), 2});
    if (Map::CanSync())
        hints.push_back({"-", Say(Label::HintSync), 1});
    hints.push_back({"+", Say(Label::HintExit), 2});
    Canvas::Footer(hints);
}
