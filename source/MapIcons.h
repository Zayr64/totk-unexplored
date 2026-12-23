#pragma once

#include <string>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include "Graphics/Mesh.hpp"
#include "Graphics/Shader.h"
#include "Graphics/Texture2D.h"

// The icons of one type of object on the map, drawn in one call.
class MapIcons
{
public:
    // `count`: the most icons there can be.
    void Init(const std::string& path, int count);
    void Destroy();

    void Clear();
    void Add(const glm::vec2& position, float height); // in units of the map
    void Render(const glm::mat4& projection, const glm::mat4& view);

    static void DestroyShader(); // after the last one is gone

private:
    static Shader s_Shader;

    Texture2D* m_Texture = nullptr;
    Mesh<TextureVertex> m_Mesh;
};
