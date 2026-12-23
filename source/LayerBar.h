#pragma once

#include <glm/vec2.hpp>

#include "ObjectTypes.h"

// The three layers of the map, the one shown marked: over the map, where a touch changes to another.
namespace LayerBar
{
    void Init();
    void Destroy();
    void Render(Data::Layer shown);
    // Whether a point of the virtual screen (Ui) is on it, and the layer there.
    bool LayerAt(const glm::vec2& point, Data::Layer& layer);
}
