#pragma once

#include <vector>

#include <glm/vec2.hpp>

#include "ObjectTypes.h"
#include "TypeInfo.h"

class TexturedQuad;

// The types of objects of the layer shown: icon, how many were found, name and a switch to show them on the map.
class Legend
{
public:
    Legend();
    ~Legend();

    void SetLayer(Data::Layer layer); // lays out the cells of the types this layer has
    void Update();
    void Render();
    bool IsPositionOn(const glm::vec2& position) const;
    float Width() const;

    bool Shows(Data::ObjectType type) const { return m_Show[static_cast<int>(type)]; }

    bool m_IsOpen = true;
    bool m_Show[Data::TypeCount] = {};

private:
    struct Cell
    {
        Data::ObjectType type;
        glm::vec2 corner; // top left
    };

    void Toggle(Data::ObjectType type);
    void Count();
    void DrawCell(const Cell& cell, bool selected);

    std::vector<Cell> m_Cells;
    int m_Rows = 1;
    int m_Selected = 0; // a cell
    Data::Layer m_Layer = Data::Layer::Surface;
    TexturedQuad* m_Icons[Data::TypeCount][Data::MostLooks] = {}; // the chests have two, side by side
    int m_FoundCount[Data::TypeCount] = {};
    int m_TotalCount[Data::TypeCount] = {};
    int m_PrevTouchCount = 0;
};
