#include "Header.h"

#include "Canvas.h"
#include "Graphics/Font.h"
#include "Graphics/ShapeBatch.h"
#include "ItemIcons.h"
#include "Map.h"
#include "SwitchStyle.h"
#include "Ui.h"

namespace
{
    constexpr float TabScale = 0.46f;
    constexpr float TabBaseline = 36.0f;
    constexpr float TabGap = 20.0f;
    constexpr float IconSize = 30.0f;
    constexpr float Margin = 24.0f;
    constexpr float ChipMargin = 16.0f;

    // Each section with the icon of the game's pause menu for it, when it is on the SD card
    struct Tab
    {
        const char* title;
        const char* icon;
    };
    const Tab Tabs[] = {{"Map", "tab-map"}, {"Dishes", "tab-dishes"}, {"Reserve", "tab-reserve"}, {"Armor", "tab-armor"}, {"EXP", "tab-exp"}};
    static_assert(sizeof(Tabs) / sizeof(Tabs[0]) == Header::SectionCount, "Every section has its tab");
}

float Header::Height()
{
    return (Canvas::HeaderHeight + 1.0f) * Canvas::Zoom;
}

void Header::Render(int section, const std::vector<int>& sections, int rupees, const std::string& source, const std::string& brief, const glm::vec3* dot)
{
    Font& font = ::Map::m_Font;
    ShapeBatch& shapes = Ui::Shapes();
    Canvas::Rect(0.0f, 0.0f, Canvas::Width, Canvas::HeaderHeight, glm::vec4(SwitchStyle::BarRgb, 1.0f));
    Canvas::Rect(0.0f, Canvas::HeaderHeight, Canvas::Width, 1.0f, SwitchStyle::Hairline);
    SwitchStyle::BarLine(shapes, 0.0f, Canvas::Width, Canvas::Height - Canvas::HeaderHeight);

    float x = Margin;
    for (const int i : sections)
    {
        const float left = x;
        const glm::vec3 color = SwitchStyle::TabTitleColor(i == section);
        if (ItemIcons::HasUi(Tabs[i].icon))
        {
            ItemIcons::Ui(Tabs[i].icon, x, TabBaseline - (SwitchStyle::CapHeight(font, TabScale) + IconSize) * 0.5f, IconSize, glm::vec4(color, 1.0f));
            x += IconSize + 5.0f;
        }
        x = Canvas::Text(SwitchStyle::Title(font, Tabs[i].title), x, TabBaseline, TabScale, color);
        if (i == section)
            SwitchStyle::TabMark(shapes, left, x, Canvas::Height - TabBaseline);
        x += TabGap;
    }

    const bool showRupees = rupees >= 0 && ItemIcons::HasUi("rupee");
    const std::string amount = Canvas::Number(rupees);
    const float rupeesWidth = showRupees ? Canvas::TextWidth(amount, TabScale) + 56.0f : 0.0f;
    const float room = Canvas::Width - ChipMargin - x - rupeesWidth;
    const std::string& text = SwitchStyle::ChipWidth(font, source, dot != nullptr) <= room ? source : brief;
    float right = Canvas::Width - ChipMargin;
    if (!text.empty())
        right -= SwitchStyle::Chip(shapes, font, text, right, Canvas::Height - (Canvas::HeaderHeight - SwitchStyle::ChipHeight) * 0.5f,
                                   true, SwitchStyle::Lift(0.07f), dot) + 16.0f;
    if (showRupees)
    {
        Canvas::TextRight(amount, right, 37.0f, TabScale, SwitchStyle::TextColor);
        ItemIcons::Ui("rupee", right - Canvas::TextWidth(amount, TabScale) - 36.0f, 12.0f, 30.0f);
    }
}
