#include "LayerImage.h"

#include <string>

#include "FreeMemory.h"
#include "Graphics/Quad.h"
#include "Graphics/Texture2D.h"
#include "Log.h"
#include "Map.h"
#include "TypeInfo.h"

namespace
{
    // Under this the pictures of the layers not shown leave: one takes 11 MB, and the console is left with 97 to 128 MB. The
    // map in high resolution keeps to what is left (MapHd.cpp).
    constexpr uint64_t LowMemory = 64ull * 1024 * 1024;

    TexturedQuad* s_Images[Data::LayerCount] = {};

    const char* const Files[] = {"romfs:/map/depths.png", "romfs:/map/surface.png", "romfs:/map/sky.png"};
}

void LayerImage::Render(Data::Layer layer, glm::mat4* projection, glm::mat4* view)
{
    TexturedQuad*& image = s_Images[static_cast<int>(layer)];
    if (image == nullptr)
    {
        if (FreeMemory::Bytes() < LowMemory)
            for (TexturedQuad*& other : s_Images)
            {
                delete other;
                other = nullptr;
            }
        image = new TexturedQuad();
        image->Create(Files[static_cast<int>(layer)]);
        image->m_ProjectionMatrix = projection;
        image->m_ViewMatrix = view;
        if (image->m_Texture && image->m_Texture->m_Width > 0)
            image->m_Scale = Map::HalfWidth * 2.0f / static_cast<float>(image->m_Texture->m_Width);
        else
            Log("MAP: no picture of the layer:", Data::LayerName(layer));
    }
    image->Render();
}

void LayerImage::Destroy()
{
    for (TexturedQuad*& image : s_Images)
    {
        delete image;
        image = nullptr;
    }
}
