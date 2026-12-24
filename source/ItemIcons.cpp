#include "ItemIcons.h"

#include <map>
#include <unistd.h>
#include <vector>

#include <glad/glad.h>

#include "App.h"
#include "Graphics/Shader.h"
#include "Graphics/Texture2D.h"

namespace
{
    const std::string Folder = APP_FOLDER "/icons/";

    struct Draw
    {
        const Texture2D* texture;
        float x, top, size;
        glm::vec4 tint;
    };

    Shader s_Shader;
    unsigned int s_VertexArray = 0;
    unsigned int s_Vertices = 0;
    bool s_Ready = false;
    std::map<std::string, Texture2D*> s_Textures; // nullptr: the file is missing
    std::vector<Draw> s_Queue;

    const Texture2D* Get(const std::string& path)
    {
        const auto known = s_Textures.find(path);
        if (known != s_Textures.end())
            return known->second;
        Texture2D* texture = nullptr;
        if (s_Ready && access(path.c_str(), R_OK) == 0)
        {
            texture = new Texture2D(path);
            if (texture->m_Width <= 0)
            {
                delete texture;
                texture = nullptr;
            }
        }
        s_Textures[path] = texture;
        return texture;
    }

    std::string UiPath(const std::string& name)
    {
        return Folder + "ui/" + name + ".png";
    }

    void Queue(const std::string& path, float x, float top, float size, const glm::vec4& tint)
    {
        const Texture2D* texture = Get(path);
        if (texture != nullptr)
            s_Queue.push_back({texture, x, top, size, tint});
    }
}

void ItemIcons::Init()
{
    const std::string vertex = R"text(
        #version 330 core
        layout (location = 0) in vec2 corner;
        uniform mat4 u_Projection;
        uniform vec4 u_Rect;
        out vec2 uv;
        void main()
        {
            uv = corner;
            gl_Position = u_Projection * vec4(u_Rect.xy + corner * u_Rect.zw, 0.0, 1.0);
        }
    )text";
    const std::string fragment = R"text(
        #version 330 core
        in vec2 uv;
        uniform sampler2D tex;
        uniform vec4 u_Tint;
        out vec4 color;
        void main()
        {
            color = texture(tex, uv) * u_Tint;
        }
    )text";
    s_Shader = ShaderLoader::CreateShaderFromSource(vertex, fragment);
    const float corners[] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
    glGenVertexArrays(1, &s_VertexArray);
    glGenBuffers(1, &s_Vertices);
    glBindVertexArray(s_VertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, s_Vertices);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
    s_Ready = true;
}

void ItemIcons::Destroy()
{
    for (auto& entry : s_Textures)
        delete entry.second;
    s_Textures.clear();
    s_Queue.clear();
    if (!s_Ready)
        return;
    glDeleteBuffers(1, &s_Vertices);
    glDeleteVertexArrays(1, &s_VertexArray);
    s_Shader.Delete();
    s_Ready = false;
}

std::string ItemIcons::ItemPath(const std::string& code)
{
    return Folder + "items/" + code + ".png";
}

std::string ItemIcons::EnemyPath(const std::string& code)
{
    return Folder + "enemies/" + code + ".png";
}

bool ItemIcons::HasItem(const std::string& code)
{
    return Get(ItemPath(code)) != nullptr;
}

bool ItemIcons::HasUi(const std::string& name)
{
    return Get(UiPath(name)) != nullptr;
}

void ItemIcons::Item(const std::string& code, float x, float top, float size, const glm::vec4& tint)
{
    Queue(ItemPath(code), x, top, size, tint);
}

void ItemIcons::Enemy(const std::string& code, float x, float top, float size, const glm::vec4& tint)
{
    Queue(EnemyPath(code), x, top, size, tint);
}

void ItemIcons::Ui(const std::string& name, float x, float top, float size, const glm::vec4& tint)
{
    Queue(UiPath(name), x, top, size, tint);
}

void ItemIcons::Flush(const glm::mat4& projection, float screenHeight)
{
    if (s_Queue.empty())
        return;
    s_Shader.Bind();
    s_Shader.SetUniform("u_Projection", projection);
    s_Shader.SetUniform("tex", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(s_VertexArray);
    for (const Draw& d : s_Queue)
    {
        // Its proportions kept, in the middle of the square
        const float longest = static_cast<float>(d.texture->m_Width > d.texture->m_Height ? d.texture->m_Width : d.texture->m_Height);
        const float width = d.size * d.texture->m_Width / longest, height = d.size * d.texture->m_Height / longest;
        s_Shader.SetUniform("u_Rect", glm::vec4(d.x + (d.size - width) * 0.5f, screenHeight - d.top - (d.size + height) * 0.5f,
                                                width, height));
        s_Shader.SetUniform("u_Tint", d.tint);
        glBindTexture(GL_TEXTURE_2D, d.texture->m_Texture);
        glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    s_Shader.Unbind();
    s_Queue.clear();
}
