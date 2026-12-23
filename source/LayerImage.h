#pragma once

#include <glm/mat4x4.hpp>

#include "ObjectTypes.h"

// The pictures of the three layers, romfs:/map/. Each is loaded the first time it shows, and stays while there is memory.
namespace LayerImage
{
    void Render(Data::Layer layer, glm::mat4* projection, glm::mat4* view);
    void Destroy();
}
