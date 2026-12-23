#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include "ObjectTypes.h"

// The layers of the map at a pixel a metre, drawn over the pictures of the app when zoomed in. They are of the game, so
// they are not in the app: it reads them from sdmc:/switch/totk-companion/map-hd/ (tools/data/map_hd.cpp makes them),
// where there is a folder of chunks for each layer. Without them, or without memory, the picture of the app stays.
namespace MapHd
{
    void Init();
    void Update(Data::Layer layer, const glm::vec2& center, float zoom, float halfWidth, float halfHeight);
    void Render(glm::mat4* projection, glm::mat4* view);
    void Destroy();
}
