#include "Header.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Graphics/Font.h"
#include "Graphics/ShapeBatch.h"
#include "Map.h"
#include "SwitchStyle.h"
#include "Ui.h"

namespace
{
    constexpr float Zoom = 1.25f;
    constexpr float ScreenWidth = 1280.0f / Zoom;
    constexpr float ScreenHeight = 720.0f / Zoom;
    constexpr float BarHeight = 56.0f;
    constexpr float TabScale = 0.46f;
    constexpr float TabBaseline = 36.0f;
    constexpr float Margin = 24.0f;
    constexpr float ChipMargin = 16.0f;
}

float Header::Height()
{
    return (BarHeight + 1.0f) * Zoom;
}

void Header::Render(const std::string& source, const std::string& brief, const glm::vec3* dot)
{
    glm::mat4 projection = glm::ortho(0.0f, ScreenWidth, 0.0f, ScreenHeight, -1.0f, 1.0f);
    glm::mat4 still(1.0f);
    Font& font = Map::m_Font;
    glm::mat4* const oldProjection = font.m_ProjectionMatrix;
    glm::mat4* const oldView = font.m_ViewMatrix;
    font.m_ProjectionMatrix = &projection;
    font.m_ViewMatrix = &still;
    font.BeginBatch();

    ShapeBatch& shapes = Ui::Shapes();
    const float bottom = ScreenHeight - BarHeight;
    shapes.AddRect(0.0f, bottom, ScreenWidth, ScreenHeight, glm::vec4(SwitchStyle::BarRgb, 1.0f));
    shapes.AddRect(0.0f, bottom - 1.0f, ScreenWidth, bottom, SwitchStyle::Hairline);
    SwitchStyle::BarLine(shapes, 0.0f, ScreenWidth, bottom);

    // The other sections come with their data
    const std::string title = SwitchStyle::Title(font, "Map");
    const float baseline = ScreenHeight - TabBaseline;
    const float right = Margin + font.MeasureText(title, TabScale);
    SwitchStyle::TabMark(shapes, Margin, right, baseline);
    font.AddTextToBatch(title, glm::vec2(Margin, baseline), TabScale, SwitchStyle::TabTitleColor(true));

    const float room = ScreenWidth - ChipMargin * 2.0f - right;
    const std::string& text = SwitchStyle::ChipWidth(font, source, dot != nullptr) <= room ? source : brief;
    if (!text.empty())
        SwitchStyle::Chip(shapes, font, text, ScreenWidth - ChipMargin,
                          ScreenHeight - (BarHeight - SwitchStyle::ChipHeight) * 0.5f, true, SwitchStyle::Lift(0.07f), dot);

    Ui::FlushShapes(projection);
    font.RenderBatch();
    font.m_ProjectionMatrix = oldProjection;
    font.m_ViewMatrix = oldView;
}
