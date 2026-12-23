#include "Legend.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "Data.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Graphics/Texture2D.h"
#include "Map.h"
#include "SavefileIO.h"
#include "SwitchStyle.h"
#include "TypeInfo.h"
#include "Ui.h"

namespace
{
    constexpr int Columns = 2;
    constexpr int MostRows = 10; // the surface has 19 types
    constexpr float ColumnGap = 12.0f;
    constexpr float RowGap = 5.0f;
    constexpr float TopMargin = 18.0f;
    constexpr float RowRadius = SwitchStyle::Corner(8.0f);

    // As wide as those of the BotW Companion, two in the width of a panel
    float ColumnWidth()
    {
        return (Ui::PanelInner() - ColumnGap) / 2.0f;
    }

    // As tall in every layer, whatever its number of types
    float RowHeight()
    {
        const float height = Ui::Top() - (Ui::Bottom() + Ui::FooterHeight + 8.0f);
        return std::max(30.0f, std::floor((height - TopMargin) / MostRows) - RowGap);
    }
}

Legend::Legend()
{
    for (int type = 0; type < Data::TypeCount; ++type)
    {
        // Those of the quests are one icon in two colours: the first is enough
        const Data::ObjectType which = static_cast<Data::ObjectType>(type);
        const int looks = which == Data::ObjectType::RareChest ? Data::LooksOf(which) : 1;
        for (int look = 0; look < looks; ++look)
        {
            TexturedQuad* icon = m_Icons[type][look] = new TexturedQuad();
            icon->Create(Data::IconOf(which, look));
            icon->m_ProjectionMatrix = Ui::Projection();
            if (icon->m_Texture && icon->m_Texture->m_Height > 0)
                icon->m_Scale = (looks > 1 ? 25.0f : 27.0f) / static_cast<float>(icon->m_Texture->m_Height);
        }
    }
    SetLayer(Data::Layer::Surface);
}

Legend::~Legend()
{
    for (TexturedQuad*(&looks)[Data::MostLooks] : m_Icons)
        for (TexturedQuad* icon : looks)
            delete icon;
}

float Legend::Width() const
{
    return Ui::PanelMargin * 2.0f + ColumnWidth() * Columns + ColumnGap * (Columns - 1);
}

void Legend::SetLayer(Data::Layer layer)
{
    const bool first = m_Cells.empty();
    const Data::ObjectType selected = first ? Data::ObjectType::Count : m_Cells[m_Selected].type;
    m_Layer = layer;

    bool present[Data::TypeCount] = {};
    for (const Data::Object& object : Data::Objects())
        present[static_cast<int>(object.type)] |= object.layer == layer;
    m_Cells.clear();
    for (const Data::ObjectType type : Data::LegendOrder())
        if (present[static_cast<int>(type)])
            m_Cells.push_back({type, glm::vec2(0.0f)});

    const int count = static_cast<int>(m_Cells.size());
    m_Rows = std::max(1, (count + Columns - 1) / Columns);
    int same = -1;
    for (int i = 0; i < count; ++i)
    {
        m_Cells[i].corner = glm::vec2(Ui::PanelLeft() + (ColumnWidth() + ColumnGap) * (i / m_Rows),
                                      Ui::Top() - TopMargin - (RowHeight() + RowGap) * (i % m_Rows));
        if (m_Cells[i].type == selected)
            same = i;
    }
    // The type selected stays so when this layer has it too
    m_Selected = same >= 0 ? same : std::max(0, std::min(m_Selected, count - 1));
}

void Legend::Toggle(Data::ObjectType type)
{
    bool& show = m_Show[static_cast<int>(type)];
    show = !show;
}

void Legend::Update()
{
    const u64 pressed = padGetButtonsDown(Map::m_Pad);
    const int count = static_cast<int>(m_Cells.size());
    if (count == 0)
        return;

    HidTouchScreenState state = {0};
    if (hidGetTouchScreenStates(&state, 1) && static_cast<int>(state.count) != m_PrevTouchCount)
    {
        m_PrevTouchCount = state.count;
        if (state.count == 1)
        {
            const glm::vec2 touch = Ui::FromScreen(glm::vec2(state.touches[0].x - Map::m_CameraWidth / 2,
                                                             -(state.touches[0].y - Map::m_CameraHeight / 2)));
            for (int i = 0; i < count; ++i)
            {
                const glm::vec2& corner = m_Cells[i].corner;
                if (touch.x > corner.x && touch.x < corner.x + ColumnWidth() && touch.y < corner.y && touch.y > corner.y - RowHeight())
                {
                    m_Selected = i;
                    Toggle(m_Cells[i].type);
                    break;
                }
            }
        }
    }

    // Up and down go through the columns, around; left and right to the same row of the next column
    if (pressed & HidNpadButton_Down)
        m_Selected = (m_Selected + 1) % count;
    if (pressed & HidNpadButton_Up)
        m_Selected = (m_Selected + count - 1) % count;
    if ((pressed & HidNpadButton_Right) && m_Selected / m_Rows < (count - 1) / m_Rows)
        m_Selected = std::min(m_Selected + m_Rows, count - 1);
    if ((pressed & HidNpadButton_Left) && m_Selected >= m_Rows)
        m_Selected -= m_Rows;
    if (pressed & HidNpadButton_A)
        Toggle(m_Cells[m_Selected].type);
}

void Legend::Count()
{
    std::fill(std::begin(m_FoundCount), std::end(m_FoundCount), 0);
    std::fill(std::begin(m_TotalCount), std::end(m_TotalCount), 0);
    const std::vector<Data::Object>& objects = Data::Objects();
    int quest = -1; // those of a quest are one after the other
    for (size_t i = 0; i < objects.size(); ++i)
    {
        if (objects[i].layer != m_Layer)
            continue;
        if (objects[i].type == Data::ObjectType::ActiveQuest)
        {
            // How many are in progress with a marker in this layer, whatever the number of its markers
            if (!Map::m_Found[i] && objects[i].detail != quest)
            {
                quest = objects[i].detail;
                ++m_TotalCount[static_cast<int>(objects[i].type)];
            }
            continue;
        }
        const int type = static_cast<int>(objects[i].type);
        ++m_TotalCount[type];
        m_FoundCount[type] += Map::m_Found[i];
    }
}

void Legend::Render()
{
    Ui::PanelBackground(Width());
    Count();
    for (size_t i = 0; i < m_Cells.size(); ++i)
        DrawCell(m_Cells[i], static_cast<int>(i) == m_Selected);
    Ui::FlushShapes();
    for (const Cell& cell : m_Cells)
        for (TexturedQuad* icon : m_Icons[static_cast<int>(cell.type)])
            if (icon != nullptr)
                icon->Render();
}

void Legend::DrawCell(const Cell& cell, bool selected)
{
    const int type = static_cast<int>(cell.type);
    const bool on = m_Show[type];
    const float left = cell.corner.x, right = left + ColumnWidth();
    const float top = cell.corner.y, bottom = top - RowHeight();
    ShapeBatch& shapes = Ui::Shapes();
    if (selected)
        SwitchStyle::SelectionFrame(shapes, left, bottom, right, top, RowRadius, Ui::Frame(), glm::vec3(Ui::Colors::Panel));
    shapes.AddRoundedRect(left, bottom, right, top, RowRadius, on ? SwitchStyle::TileOn : SwitchStyle::TileOff);
    SwitchStyle::Toggle(shapes, right - 9.0f, top - 10.0f, on);
    const int found = m_FoundCount[type], total = m_TotalCount[type];
    const bool number = cell.type == Data::ObjectType::ActiveQuest; // not a part of a whole

    // Icon and count on the first line, the name under them. A type that is off looks faded.
    const float line = 14.0f; // the middle of the first line
    float textLeft = left + 40.0f;
    for (int look = 0; look < Data::MostLooks && m_Icons[type][look] != nullptr; ++look)
    {
        m_Icons[type][look]->m_Position = glm::vec2(left + 22.0f + 12.0f * look, top - line);
        m_Icons[type][look]->m_Tint = glm::vec4(1.0f, 1.0f, 1.0f, on ? 1.0f : 0.4f);
        textLeft = left + 40.0f + 9.0f * look;
    }
    const glm::vec3& color = on ? Ui::Colors::Text : Ui::Colors::TextDim;
    // Until the save is read there is nothing to count
    const std::string count = !SavefileIO::CurrentState.loadedSavefile ? "-"
                              : number ? std::to_string(total)
                                       : std::to_string(found) + "/" + std::to_string(total);
    const std::string name = Data::InfoOf(cell.type).plural;
    const float nameWidth = Ui::TextWidth(name, Ui::SmallText), room = ColumnWidth() - 20.0f;
    const float nameScale = Ui::SmallText * std::min(1.0f, room / nameWidth); // the longest is a little smaller
#ifdef COMPANION_LOG_CARDS
    if (nameWidth > room * 1.05f)
        printf("CELLOVER\t%.1f\t%.1f\t%s\n", nameWidth, room, name.c_str());
#endif
    Ui::Text(count, glm::vec2(textLeft, top - line - 7.0f), 0.38f, color);
    Ui::Text(name, glm::vec2(left + 10.0f, top - 37.0f), nameScale, color);
}

bool Legend::IsPositionOn(const glm::vec2& position) const
{
    return position.x > Ui::Left() && position.x < Ui::Left() + Width() && position.y > Ui::Bottom() && position.y < Ui::Top();
}
