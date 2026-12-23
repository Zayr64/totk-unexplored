#include "MapIcons.h"

#include "Graphics/BasicVertices.h"

Shader MapIcons::s_Shader;

void MapIcons::Init(const std::string& path, int count)
{
    if (s_Shader.m_id == 0)
        s_Shader = ShaderLoader::CreateShaderFromSource(R"text(
            #version 330 core

            layout (location = 0) in vec3 position;
            layout (location = 1) in vec4 color;
            layout (location = 2) in vec2 texCoord;

            out vec2 passTextureCoord;

            uniform mat4 u_ProjectionMatrix = mat4(1.0);
            uniform mat4 u_ViewMatrix = mat4(1.0);

            void main()
            {
                gl_Position = u_ProjectionMatrix * u_ViewMatrix * vec4(position, 1.0);

                passTextureCoord = texCoord;
            }
        )text", R"text(
            #version 330 core

            layout (location = 0) out vec4 color;
            in vec2 passTextureCoord;

            uniform sampler2D tex;

            void main()
            {
                color = texture(tex, passTextureCoord);

                if (color.a == 0.0)
                    discard;
            }
        )text");

    m_Texture = new Texture2D(path);
    m_Mesh.m_Texture = m_Texture;
    m_Mesh.m_UseDynamicBuffer = true;
    m_Mesh.m_DynamicBufferSize = sizeof(TextureVertex) * 4 * count;
    m_Mesh.CreateEmptyBuffer();
}

void MapIcons::Destroy()
{
    if (m_Texture == nullptr)
        return;
    m_Mesh.Destroy();
    delete m_Texture;
    m_Texture = nullptr;
}

void MapIcons::DestroyShader()
{
    if (s_Shader.m_id != 0)
        s_Shader.Delete();
}

void MapIcons::Clear()
{
    m_Mesh.Clear();
}

void MapIcons::Add(const glm::vec2& position, float height)
{
    if (m_Texture->m_Height <= 0)
        return;
    const float width = height * m_Texture->m_Width / m_Texture->m_Height;
    glm::vec3 corners[4];
    BasicVertices::Quad::Construct(corners, position, width, height);
    for (int i = 0; i < 4; i++)
    {
        TextureVertex vertex;
        vertex.position = corners[i];
        vertex.textureCoord = BasicVertices::Quad::TextureCoordinates[i];
        m_Mesh.AddVertex(vertex);
    }
    for (int i = 0; i < 6; i++)
        m_Mesh.AddIndex(BasicVertices::Quad::Indices[i] + m_Mesh.GetVertices().size() - 4);
}

void MapIcons::Render(const glm::mat4& projection, const glm::mat4& view)
{
    if (m_Mesh.GetVertices().empty())
        return;
    m_Mesh.Update();
    s_Shader.Bind();
    s_Shader.SetUniform("u_ProjectionMatrix", projection);
    s_Shader.SetUniform("u_ViewMatrix", view);
    m_Mesh.Render();
    s_Shader.Unbind();
}
