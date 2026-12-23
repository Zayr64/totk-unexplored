#include "AimList.h"

#include <algorithm>
#include <memory>
#include <string>

#include "Data.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Graphics/Texture2D.h"
#include "Map.h"
#include "ObjectInfo.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"
#include "Ui.h"

namespace
{
    constexpr int MostLines = 6;
    constexpr float LineHeight = 27.0f;
    constexpr float Icon = 21.0f;

    std::unique_ptr<TexturedQuad> s_Icons[Data::TypeCount][Data::MostLooks]; // made when first needed

    struct Line
    {
        std::string text;
        Data::ObjectType type;
        int look;
        int count;
    };

    TexturedQuad& PictureOf(Data::ObjectType type, int look)
    {
        std::unique_ptr<TexturedQuad>& icon = s_Icons[static_cast<int>(type)][look];
        if (icon == nullptr)
        {
            icon.reset(new TexturedQuad());
            icon->Create(Data::IconOf(type, look));
            if (icon->m_Texture != nullptr && icon->m_Texture->m_Height > 0)
                icon->m_Scale = Icon / static_cast<float>(icon->m_Texture->m_Height);
        }
        icon->m_ProjectionMatrix = Ui::Projection();
        return *icon;
    }
}

void AimList::Destroy()
{
    for (auto& looks : s_Icons)
        for (auto& icon : looks)
            icon.reset();
}

void AimList::Render(const std::vector<int>& objects)
{
    if (objects.size() < 2)
        return;
    // Those that read the same are one line, with how many there are
    std::vector<Line> lines;
    for (const int object : objects)
    {
        const Data::ObjectType type = Data::Objects()[object].type;
        const std::string name = ObjectInfo::NameOf(object);
        const auto same = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return l.type == type && l.text == name; });
        if (same == lines.end())
            lines.push_back({name, type, Map::LookOf(object), 1});
        else
            ++same->count;
    }
    const int shown = static_cast<int>(lines.size()) > MostLines ? MostLines - 1 : static_cast<int>(lines.size());
    int others = 0;
    float width = 0.0f;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
    {
        if (lines[i].count > 1)
            lines[i].text += "  x" + std::to_string(lines[i].count);
        if (i < shown)
            width = std::max(width, Ui::TextWidth(lines[i].text, Ui::SmallText));
        else
            others += lines[i].count;
    }
    const int rows = shown + (others > 0);
    const float left = Map::m_ViewShift / Ui::Zoom + 34.0f, right = left + width + 54.0f;
    const float height = rows * LineHeight + 12.0f, top = height * 0.5f;
    Ui::Shapes().AddRoundedRect(left, top - height, right, top, SwitchStyle::Corner(8.0f), SwitchStyle::MapPanel);
    Ui::FlushShapes();
    for (int i = 0; i < rows; ++i)
    {
        const float middle = top - 6.0f - (i + 0.5f) * LineHeight;
        const float baseline = middle - SwitchStyle::CapHeight(Map::m_Font, Ui::SmallText) * 0.5f;
        if (i == shown)
        {
            Ui::Text("+" + std::to_string(others), glm::vec2(left + 40.0f, baseline), Ui::SmallText, Ui::Colors::TextDim);
            break;
        }
        TexturedQuad& icon = PictureOf(lines[i].type, lines[i].look);
        icon.m_Position = glm::vec2(left + 22.0f, middle);
        icon.Render();
        Ui::Text(lines[i].text, glm::vec2(left + 40.0f, baseline), Ui::SmallText, i == 0 ? Ui::Colors::Gold : Ui::Colors::Text);
    }
}
