#include "Canvas.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <glm/gtc/matrix_transform.hpp>
#include <switch.h>

#include "Graphics/Font.h"
#include "Graphics/ShapeBatch.h"
#include "ItemIcons.h"
#include "Map.h"

namespace
{
    constexpr float ListFrame = 3.0f; // of its frame, from its edges

    glm::mat4 s_Projection(1.0f);
    glm::mat4 s_Still(1.0f);
    glm::mat4* s_OldProjection = nullptr;
    glm::mat4* s_OldView = nullptr;
    int s_HeldFrames = 0;

    Font& TheFont()
    {
        return Map::m_Font;
    }

    std::vector<std::string> Words(const std::string& text)
    {
        std::vector<std::string> words;
        size_t start = 0;
        while (start < text.size())
        {
            const size_t end = std::min(text.find(' ', start), text.size());
            if (end > start)
                words.push_back(text.substr(start, end - start));
            start = end + 1;
        }
        return words;
    }

    // A button as the console draws it; without its symbol, its name. Its width.
    float Key(const std::string& name, float x, bool draw)
    {
        const std::string glyphs = SwitchStyle::ButtonGlyphs(TheFont(), name);
        if (glyphs.empty())
        {
            const float width = Canvas::TextWidth(name, Canvas::SmallText) + 16.0f;
            if (draw)
            {
                Canvas::RoundRect(x, Canvas::Height - Canvas::FooterHeight + 10.0f, width, Canvas::FooterHeight - 20.0f, 7.0f,
                                  SwitchStyle::Lift(0.16f));
                Canvas::Text(name, x + 8.0f, Canvas::Height - 16.0f, Canvas::SmallText, SwitchStyle::TextColor);
            }
            return width;
        }
        const float scale = SwitchStyle::GlyphScale(TheFont(), 23.0f);
        if (draw)
            TheFont().AddTextToBatch(glyphs, glm::vec2(x, SwitchStyle::GlyphBaseline(TheFont(), scale, Canvas::FooterHeight * 0.5f)),
                                     scale, glm::vec3(0.93f, 0.95f, 0.96f));
        return Canvas::TextWidth(glyphs, scale);
    }
}

void Canvas::Begin()
{
    s_Projection = glm::ortho(0.0f, Width, 0.0f, Height, -1.0f, 1.0f);
    Font& font = TheFont();
    s_OldProjection = font.m_ProjectionMatrix;
    s_OldView = font.m_ViewMatrix;
    font.m_ProjectionMatrix = &s_Projection;
    font.m_ViewMatrix = &s_Still;
    font.BeginBatch();
}

void Canvas::End()
{
    Font& font = TheFont();
    Ui::FlushShapes(s_Projection);
    ItemIcons::Flush(s_Projection, Height);
    font.RenderBatch();
    font.m_ProjectionMatrix = s_OldProjection;
    font.m_ViewMatrix = s_OldView;
}

void Canvas::Rect(float x, float top, float width, float height, const glm::vec4& color)
{
    Ui::Shapes().AddRect(x, Height - top - height, x + width, Height - top, color);
}

void Canvas::RoundRect(float x, float top, float width, float height, float radius, const glm::vec4& color)
{
    // The round ends of bars and dots stay round
    const float corner = radius < height * 0.5f - 0.1f ? SwitchStyle::Corner(radius) : radius;
    Ui::Shapes().AddRoundedRect(x, Height - top - height, x + width, Height - top, corner, color);
}

float Canvas::Text(const std::string& text, float x, float baseline, float scale, const glm::vec3& color)
{
    TheFont().AddTextToBatch(text, glm::vec2(x, Height - baseline), scale, color);
    return x + TextWidth(text, scale);
}

void Canvas::TextRight(const std::string& text, float right, float baseline, float scale, const glm::vec3& color)
{
    TheFont().AddTextToBatch(text, glm::vec2(right - TextWidth(text, scale), Height - baseline), scale, color);
}

float Canvas::TextWidth(const std::string& text, float scale)
{
    return TheFont().MeasureText(text, scale);
}

std::string Canvas::Fit(const std::string& text, float scale, float width)
{
    if (TextWidth(text, scale) <= width)
        return text;
#ifdef COMPANION_LOG_CARDS
    printf("TEXTCUT\t%.1f\t%.1f\t%s\n", TextWidth(text, scale), width, text.c_str());
#endif
    std::string cut = text;
    while (!cut.empty() && TextWidth(cut + "...", scale) > width)
        do // a letter, which can be of more than one byte
            cut.pop_back();
        while (!cut.empty() && (text[cut.size()] & 0xC0) == 0x80);
    return cut + "...";
}

float Canvas::TextIn(const std::string& text, float x, float baseline, float scale, float width, const glm::vec3& color, const std::string& tail)
{
    const float whole = TextWidth(text + tail, scale);
    if (whole > width)
        scale *= std::max(LeastShrink, width / whole * 0.995f);
    return Text(Fit(text, scale, width - TextWidth(tail, scale)) + tail, x, baseline, scale, color);
}

std::vector<std::string> Canvas::Wrap(const std::string& text, float scale, float width)
{
    std::vector<std::string> lines;
    std::string line;
    for (const std::string& word : Words(text))
    {
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && TextWidth(longer, scale) > width)
        {
            lines.push_back(line);
            line = word;
        }
        else
            line = longer;
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

std::string Canvas::Number(int number)
{
    const std::string digits = std::to_string(std::abs(number));
    std::string text = number < 0 ? "-" : "";
    for (size_t i = 0; i < digits.size(); ++i)
    {
        if (i > 0 && (digits.size() - i) % 3 == 0)
            text += ',';
        text += digits[i];
    }
    return text;
}

float Canvas::StatCards(const std::vector<Stat>& stats, float top)
{
    constexpr float Gap = 12.0f, Left = 24.0f, CardHeight = 64.0f;
    float weights = 0.0f;
    for (const Stat& stat : stats)
        weights += stat.weight;
    const float room = Width - 2.0f * Left - Gap * (static_cast<float>(stats.size()) - 1.0f);
    float x = Left;
    for (const Stat& stat : stats)
    {
        const float width = room * stat.weight / weights, right = x + width - 16.0f;
        RoundRect(x, top, width, CardHeight, 10.0f, CardColor);
        Text(Fit(stat.label, SmallText, width - 32.0f), x + 16.0f, top + 23.0f, SmallText, SwitchStyle::TextDim);
        float after = Text(stat.value, x + 16.0f, top + 52.0f, 0.54f, stat.color);
        if (!stat.extra.empty())
            after = Text(Fit(stat.extra, SmallText, right - after - 10.0f), after + 10.0f, top + 51.0f, SmallText, SwitchStyle::TextDim);
        const float bar = right - after - 14.0f;
        if (stat.bar >= 0.0f && bar > 40.0f)
        {
            RoundRect(after + 14.0f, top + 41.0f, bar, 8.0f, 4.0f, SwitchStyle::Lift(0.12f));
            if (stat.bar > 0.0f)
                RoundRect(after + 14.0f, top + 41.0f, std::max(8.0f, bar * std::min(1.0f, stat.bar)), 8.0f, 4.0f, glm::vec4(stat.color, 1.0f));
        }
        x += width + Gap;
    }
    return top + CardHeight;
}

void Canvas::GroupedList(List& list, const std::vector<int>& groupOf, const std::vector<std::string>& titles, float top,
                         float bottom, const std::function<void(int, float)>& drawItem)
{
    Rect(0.0f, top, ListWidth, bottom - top, SwitchStyle::Panel);
    SwitchStyle::PanelFrame(Ui::Shapes(), 0.0f, Height - bottom, ListWidth, Height - top, ListFrame);
    std::vector<int> lines; // an item, or -1 - its group for a title
    std::vector<int> lineOf(groupOf.size(), 0);
    for (size_t i = 0; i < groupOf.size(); ++i)
    {
        if ((i == 0 || groupOf[i] != groupOf[i - 1]) && !titles[groupOf[i]].empty())
            lines.push_back(-1 - groupOf[i]);
        lineOf[i] = static_cast<int>(lines.size());
        lines.push_back(static_cast<int>(i));
    }
    list.lines = static_cast<int>(lines.size());
    list.visible = std::max(1, static_cast<int>((bottom - top - 8.0f) / ListLine));
    if (groupOf.empty())
        return;
    list.cursor = std::max(0, std::min(list.cursor, static_cast<int>(groupOf.size()) - 1));
    // The cursor in the window, with the title over the first of a group
    const int line = lineOf[list.cursor];
    const int first = line > 0 && lines[line - 1] < 0 ? line - 1 : line;
    list.scroll = std::max(line - list.visible + 1, std::min(list.scroll, first));
    list.scroll = std::max(0, std::min(list.scroll, list.lines - list.visible));

    for (int l = list.scroll; l < std::min(list.lines, list.scroll + list.visible); ++l)
    {
        const float y = top + 4.0f + (l - list.scroll) * ListLine;
        if (lines[l] < 0)
        {
            Text(titles[-1 - lines[l]], 20.0f, y + 26.0f, SmallText, SwitchStyle::TextDim);
            continue;
        }
        if (lines[l] == list.cursor)
        {
            // The console's frame, inside the row: the rows touch each other
            constexpr float Inset = 4.0f;
            const float left = 6.0f + Inset, right = ListWidth - 12.0f - Inset, low = Height - y - ListLine + Inset, high = Height - y - Inset;
            SwitchStyle::SelectionFrame(Ui::Shapes(), left, low, right, high, 4.0f, Ui::Frame(), glm::vec3(SwitchStyle::Panel), Inset, 2.0f);
            Ui::Shapes().AddRoundedRect(left, low, right, high, 4.0f, SwitchStyle::RowSelected);
        }
        drawItem(lines[l], y);
    }
    if (list.lines > list.visible)
    {
        const float height = list.visible * ListLine, x = ListWidth - ListFrame - 9.0f;
        const float thumb = std::max(28.0f, height * list.visible / list.lines);
        RoundRect(x, top + 4.0f, 5.0f, height, 2.5f, SwitchStyle::Lift(0.10f));
        RoundRect(x, top + 4.0f + (height - thumb) * list.scroll / (list.lines - list.visible), 5.0f, thumb, 2.5f,
                  glm::vec4(SwitchStyle::Accent, 0.95f));
    }
}

void Canvas::MoveInList(List& list, int items, unsigned long long pressed, unsigned long long held)
{
    const u64 vertical = HidNpadButton_AnyUp | HidNpadButton_AnyDown, horizontal = HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
    s_HeldFrames = held & (vertical | horizontal) ? s_HeldFrames + 1 : 0;
    const auto now = [&](u64 button, int every) {
        return (pressed & button) != 0 || ((held & button) != 0 && s_HeldFrames > 18 && s_HeldFrames % every == 0);
    };
    int move = now(HidNpadButton_AnyDown, 4) ? 1 : now(HidNpadButton_AnyUp, 4) ? -1 : 0;
    // Not while a stick is also pushed up or down: a diagonal is not a page.
    if (move == 0 && !(held & vertical) && list.lines > list.visible)
    {
        const int page = std::max(1, list.visible - 1);
        move = now(HidNpadButton_AnyRight, 12) ? page : now(HidNpadButton_AnyLeft, 12) ? -page : 0;
        list.scroll += move; // the window goes with the cursor; the list keeps both inside when it draws
    }
    list.cursor = std::max(0, std::min(items - 1, list.cursor + move));
}

void Canvas::MoveInGrid(int& cursor, int items, int columns, unsigned long long pressed, unsigned long long held)
{
    const u64 all = HidNpadButton_AnyUp | HidNpadButton_AnyDown | HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
    s_HeldFrames = held & all ? s_HeldFrames + 1 : 0;
    const auto now = [&](u64 button) {
        return (pressed & button) != 0 || ((held & button) != 0 && s_HeldFrames > 18 && s_HeldFrames % 5 == 0);
    };
    if (now(HidNpadButton_AnyDown) && cursor / columns < (items - 1) / columns)
        cursor += columns; // held to the last one when the line under has fewer
    else if (now(HidNpadButton_AnyUp) && cursor >= columns)
        cursor -= columns;
    else if (now(HidNpadButton_AnyRight))
        ++cursor;
    else if (now(HidNpadButton_AnyLeft))
        --cursor;
    cursor = std::max(0, std::min(items - 1, cursor));
}

void Canvas::KeepInView(int line, int& scroll, int lines, int visible)
{
    scroll = std::max(line - visible + 1, std::min(scroll, line));
    scroll = std::max(0, std::min(scroll, lines - visible));
}

void Canvas::ScrollBar(float top, float height, int lines, int visible, int scroll)
{
    if (lines <= visible)
        return;
    const float x = Width - 14.0f, thumb = std::max(28.0f, height * visible / lines);
    RoundRect(x, top, 5.0f, height, 2.5f, SwitchStyle::Lift(0.10f));
    RoundRect(x, top + (height - thumb) * scroll / (lines - visible), 5.0f, thumb, 2.5f, glm::vec4(SwitchStyle::Accent, 0.95f));
}

void Canvas::Selected(float x, float top, float width, float height, float radius)
{
    SwitchStyle::SelectionFrame(Ui::Shapes(), x, Height - top - height, x + width, Height - top, SwitchStyle::Corner(radius), Ui::Frame(),
                                glm::vec3(SwitchStyle::Background), 0.0f, 2.0f);
    RoundRect(x, top, width, height, radius, SwitchStyle::RowSelected);
}

void Canvas::Footer(const std::vector<Ui::Hint>& allHints)
{
    constexpr float KeyGap = 7.0f, Gap = 18.0f, Between = 3.0f;
    Rect(0.0f, Height - FooterHeight, Width, FooterHeight, glm::vec4(SwitchStyle::BarRgb, 1.0f));
    Rect(0.0f, Height - FooterHeight, Width, 1.0f, SwitchStyle::Hairline);
    std::vector<Ui::Hint> hints = allHints;
    const auto total = [&]() {
        float width = -Gap;
        for (const Ui::Hint& hint : hints)
        {
            for (const std::string& key : Words(hint.buttons))
                width += Key(key, 0.0f, false) + Between;
            width += KeyGap - Between + TextWidth(hint.label, SmallText) + Gap;
        }
        return width;
    };
    // Those that matter least go first when there is no room for all
    while (hints.size() > 1 && total() > Width - 48.0f)
        hints.erase(std::min_element(hints.begin(), hints.end(), [](const Ui::Hint& a, const Ui::Hint& b) { return a.keep < b.keep; }));
#ifdef COMPANION_LOG_CARDS
    std::string shown, wanted;
    for (const Ui::Hint& hint : hints)
        shown += hint.buttons + "=" + hint.label + "|";
    for (const Ui::Hint& hint : allHints)
        wanted += hint.buttons + "=" + hint.label + "|";
    Ui::LogHints(shown, wanted);
#endif
    const float baseline = Height - FooterHeight * 0.5f + SwitchStyle::CapHeight(TheFont(), SmallText) * 0.5f;
    float x = Width - 24.0f - total();
    for (const Ui::Hint& hint : hints)
    {
        for (const std::string& key : Words(hint.buttons))
            x += Key(key, x, true) + Between;
        x = Text(hint.label, x + KeyGap - Between, baseline, SmallText, SwitchStyle::TextColor) + Gap;
    }
}

void Canvas::Toast()
{
    std::string text;
    bool warning = false;
    if (!Ui::CurrentToast(text, warning))
        return;
    constexpr float Tall = 34.0f;
    const float width = TextWidth(text, SmallText) + 52.0f;
    const float x = (Width - width) * 0.5f, top = Height - FooterHeight - 13.0f - Tall, middle = top + Tall * 0.5f;
    Begin();
    RoundRect(x, top, width, Tall, Tall * 0.5f, glm::vec4(0.02f, 0.03f, 0.04f, 0.92f));
    Ui::Shapes().AddCircle(glm::vec2(x + 20.0f, Height - middle), 4.6f, glm::vec4(warning ? SwitchStyle::Warn : SwitchStyle::Good, 1.0f));
    Text(text, x + 32.0f, middle + SwitchStyle::CapHeight(TheFont(), SmallText) * 0.5f, SmallText, SwitchStyle::TextColor);
    End();
}

void Canvas::Message(const std::string& text)
{
    Text(text, (Width - TextWidth(text, 0.44f)) * 0.5f, Height * 0.5f, 0.44f, SwitchStyle::TextDim);
}
