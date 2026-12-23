#include "LayerBar.h"

#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Graphics/Texture2D.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"
#include "Ui.h"

namespace
{
    constexpr float CellWidth = 80.0f;
    constexpr float CellHeight = 62.0f;
    constexpr float Margin = 16.0f;
    constexpr float Padding = 8.0f; // above the first and under the last
    constexpr float IconSize = 28.0f;
    constexpr float Height = CellHeight * Data::LayerCount + Padding * 2.0f;

    // From the top, as the world is
    const Data::Layer Order[] = {Data::Layer::Sky, Data::Layer::Surface, Data::Layer::Depths};
    TexturedQuad* s_Icons[Data::LayerCount] = {};

    // The top left corner of the bar, at the middle of the right edge
    glm::vec2 Corner()
    {
        const float middle = (Ui::Top() + Ui::Bottom() + Ui::FooterHeight) * 0.5f;
        return glm::vec2(Ui::Right() - Margin - CellWidth, middle + Height * 0.5f);
    }

    glm::vec2 CellCorner(int place)
    {
        return Corner() - glm::vec2(0.0f, Padding + CellHeight * place);
    }
}

void LayerBar::Init()
{
    for (const Data::Layer layer : Order)
    {
        TexturedQuad*& icon = s_Icons[static_cast<int>(layer)];
        icon = new TexturedQuad();
        icon->Create(Data::LayerIcon(layer));
        icon->m_ProjectionMatrix = Ui::Projection();
        if (icon->m_Texture && icon->m_Texture->m_Height > 0)
            icon->m_Scale = IconSize / static_cast<float>(icon->m_Texture->m_Height);
    }
}

void LayerBar::Destroy()
{
    for (TexturedQuad*& icon : s_Icons)
    {
        delete icon;
        icon = nullptr;
    }
}

void LayerBar::Render(Data::Layer shown)
{
    ShapeBatch& shapes = Ui::Shapes();
    const glm::vec2 corner = Corner();
    shapes.AddRect(corner.x, corner.y - Height, corner.x + CellWidth, corner.y, Ui::Colors::Panel);
    SwitchStyle::PanelFrame(shapes, corner.x, corner.y - Height, corner.x + CellWidth, corner.y, 4.0f);
    for (int place = 0; place < Data::LayerCount; ++place)
    {
        const Data::Layer layer = Order[place];
        const bool active = layer == shown;
        const glm::vec2 cell = CellCorner(place);
        const glm::vec3 color = SwitchStyle::TabTitleColor(active);
        const float center = cell.y - CellHeight * 0.5f;
        const std::string name = Data::LayerName(layer);
        const float nameWidth = Ui::TextWidth(name, Ui::SmallText);
        if (active)
            shapes.AddRect(cell.x + 7.0f, cell.y - CellHeight + 3.0f, cell.x + CellWidth - 7.0f, cell.y - 3.0f,
                           SwitchStyle::Lift(0.10f));
        TexturedQuad& icon = *s_Icons[static_cast<int>(layer)];
        icon.m_Tint = glm::vec4(color, 1.0f);
        icon.m_Position = glm::vec2(cell.x + CellWidth * 0.5f, center + 8.0f);
        Ui::Text(name, glm::vec2(cell.x + (CellWidth - nameWidth) * 0.5f, center - 21.0f), Ui::SmallText, color);
    }
    Ui::FlushShapes();
    for (TexturedQuad* icon : s_Icons)
        icon->Render();
}

bool LayerBar::LayerAt(const glm::vec2& point, Data::Layer& layer)
{
    for (int place = 0; place < Data::LayerCount; ++place)
    {
        const glm::vec2 cell = CellCorner(place);
        if (point.x >= cell.x && point.x < cell.x + CellWidth && point.y <= cell.y && point.y > cell.y - CellHeight)
        {
            layer = Order[place];
            return true;
        }
    }
    return false;
}
