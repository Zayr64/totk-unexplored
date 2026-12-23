#include "MapHd.h"

#include <algorithm>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

#include <glad/glad.h>

#include "App.h"
#include "Dds.h"
#include "FreeMemory.h"
#include "Graphics/BasicVertices.h"
#include "Graphics/CompressedTexture.h"
#include "Graphics/Mesh.hpp"
#include "Graphics/Quad.h"
#include "Graphics/Texture2D.h"
#include "Graphics/Vertex.h"
#include "Log.h"
#include "MapHdGrid.h"

namespace
{
    const std::string Folder = APP_FOLDER "/map-hd/";
    const char* const LayerFolders[Data::LayerCount] = {"depths/", "surface/", "sky/"};

    // A chunk is loaded only while this much memory stays free; short of it, how many frames until it is looked at again
    constexpr uint64_t ReserveBytes = 40ull * 1024 * 1024;
    constexpr unsigned int MemoryCheckInterval = 120;

    enum class ChunkState { Empty, Loading, Loaded, Failed };

    struct Chunk
    {
        ChunkState state = ChunkState::Empty;
        Texture2D* texture = nullptr;
        Mesh<TextureVertex>* mesh = nullptr;
        unsigned int lastUsed = 0;
    };

    // The chunks of the three layers in a row: a layer seen before comes back at once, while its chunks stay
    constexpr int Count = Data::LayerCount * MapHdGrid::ChunkCount;
    Chunk s_Chunks[Count];
    std::vector<int> s_Visible;
    bool s_Enabled = false;
    bool s_HasLayer[Data::LayerCount] = {};
    unsigned int s_Frame = 0;
    unsigned int s_NextMemoryCheck = 0;
    int s_Loaded = 0;
    int s_MaxLoaded = MapHdGrid::MaxLoaded; // lowered to what is loaded if a texture fails for lack of video memory
    int s_PeakLoaded = 0;
    uint64_t s_LeastFree = FreeMemory::Unknown;
    bool s_MemoryLogged = false;

    // Shared with the thread that reads the files
    std::thread s_Worker;
    std::mutex s_Mutex;
    std::condition_variable s_Wake;
    bool s_Stop = false;
    int s_Request = -1;
    int s_Read = -1;
    std::vector<uint8_t> s_File;

    std::string FileOf(int chunk)
    {
        return LayerFolders[chunk / MapHdGrid::ChunkCount] + MapHdGrid::ChunkFileName(chunk % MapHdGrid::ChunkCount);
    }

    void Worker()
    {
        std::unique_lock<std::mutex> lock(s_Mutex);
        while (true)
        {
            s_Wake.wait(lock, [] { return s_Stop || s_Request >= 0; });
            if (s_Stop)
                return;
            const int chunk = s_Request;
            lock.unlock();
            std::vector<uint8_t> file;
            if (!CompressedTexture::ReadFile(Folder + FileOf(chunk), file))
                file.clear();
            lock.lock();
            s_File = std::move(file);
            s_Read = chunk;
            s_Request = -1;
        }
    }

    void Upload(int index, const std::vector<uint8_t>& file)
    {
        Chunk& chunk = s_Chunks[index];
        const int inLayer = index % MapHdGrid::ChunkCount;
        Dds::Info dds;
        if (file.empty() || !Dds::Parse(file.data(), file.size(), dds) || dds.width != MapHdGrid::ChunkWidthPixels(inLayer) ||
            dds.height != MapHdGrid::ChunkHeightPixels(inLayer))
        {
            Log("MAP HD: could not load", FileOf(index));
            chunk.state = ChunkState::Failed;
            return;
        }

        Texture2D* texture = new Texture2D();
        texture->m_Width = dds.width;
        texture->m_Height = dds.height;
        texture->m_NrChannels = 3;
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &texture->m_Texture);
        glBindTexture(GL_TEXTURE_2D, texture->m_Texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        const GLenum error = CompressedTexture::Upload(file.data(), dds);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (error != GL_NO_ERROR)
        {
            // It would show black over the map: it goes, and from here on no more are kept than there are now
            delete texture;
            s_MaxLoaded = std::max(1, s_Loaded);
            Log("MAP HD: no video memory for " + FileOf(index) + ", GL error " + std::to_string(error) + "; chunks kept from now on: " +
                std::to_string(s_MaxLoaded));
            chunk.state = s_Loaded > 0 ? ChunkState::Empty : ChunkState::Failed;
            return;
        }

        // The corners in the order of the pictures of the app, which are loaded with the bottom row first too
        const MapHdGrid::Rect rect = MapHdGrid::ChunkRect(inLayer);
        const glm::vec2 corners[4] = {{rect.left, rect.bottom}, {rect.right, rect.bottom}, {rect.right, rect.top}, {rect.left, rect.top}};
        chunk.mesh = new Mesh<TextureVertex>();
        for (int i = 0; i < 4; ++i)
            chunk.mesh->AddVertex(TextureVertex(corners[i], BasicVertices::Quad::TextureCoordinates[i]));
        for (int i = 0; i < 6; ++i)
            chunk.mesh->AddIndex(BasicVertices::Quad::Indices[i]);
        chunk.mesh->m_Texture = texture;
        chunk.mesh->Update();
        chunk.texture = texture;
        chunk.state = ChunkState::Loaded;
        chunk.lastUsed = s_Frame;
        s_PeakLoaded = std::max(s_PeakLoaded, ++s_Loaded);
    }

    void Unload(int index)
    {
        Chunk& chunk = s_Chunks[index];
        if (chunk.state == ChunkState::Loaded)
            --s_Loaded;
        delete chunk.mesh;
        delete chunk.texture;
        chunk = Chunk();
    }

    // The chunk used the longest ago goes, if there is one off screen
    bool LetOneGo()
    {
        std::vector<std::pair<int, unsigned int>> loaded;
        for (int i = 0; i < Count; ++i)
            if (s_Chunks[i].state == ChunkState::Loaded)
                loaded.push_back({i, s_Chunks[i].lastUsed});
        const int victim = MapHdGrid::PickEviction(loaded, s_Frame);
        if (victim >= 0)
            Unload(victim);
        return victim >= 0;
    }

    bool HasRoomForChunk()
    {
        while (s_Loaded >= s_MaxLoaded)
            if (!LetOneGo())
                return false;
        if (s_Frame < s_NextMemoryCheck)
            return false;
        const uint64_t free = FreeMemory::Bytes();
        s_LeastFree = std::min(s_LeastFree, free);
        if (free >= ReserveBytes)
            return true;
        if (LetOneGo())
            return false; // looked at again in the next frame, with that memory back
        if (!s_MemoryLogged)
            Log("MAP HD: no memory for more chunks, MB free: " + std::to_string(free >> 20) + ", loaded: " + std::to_string(s_Loaded));
        s_MemoryLogged = true;
        s_NextMemoryCheck = s_Frame + MemoryCheckInterval;
        return false;
    }
}

void MapHd::Init()
{
    std::ifstream info(Folder + "map-hd.txt");
    if (!info.is_open() || !MapHdGrid::IsValidInfo(info))
    {
        Log("MAP HD: off, no valid map-hd/map-hd.txt");
        return;
    }
    if (!CompressedTexture::Bc1Supported())
    {
        Log("MAP HD: off, the GL driver does not take BC1");
        return;
    }
    std::string layers;
    for (int layer = 0; layer < Data::LayerCount; ++layer)
    {
        s_HasLayer[layer] = access((Folder + FileOf(layer * MapHdGrid::ChunkCount)).c_str(), R_OK) == 0;
        if (s_HasLayer[layer])
            layers += std::string(" ") + LayerFolders[layer];
    }
    Log("MAP HD: on, layers:" + (layers.empty() ? " none" : layers));
    if (layers.empty())
        return;
    s_Stop = false;
    s_Worker = std::thread(Worker);
    s_Enabled = true;
}

void MapHd::Update(Data::Layer layer, const glm::vec2& center, float zoom, float halfWidth, float halfHeight)
{
    if (!s_Enabled)
        return;
    ++s_Frame;

    // One texture a frame at most
    int read = -1;
    bool idle = false;
    std::vector<uint8_t> file;
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        std::swap(read, s_Read);
        file.swap(s_File);
        idle = s_Request < 0;
    }
    if (read >= 0)
        Upload(read, file);

    s_Visible.clear();
    if (!MapHdGrid::IsUsableZoom(zoom) || !s_HasLayer[static_cast<int>(layer)])
        return; // the chunks loaded stay for when they are needed again
    for (int index : MapHdGrid::VisibleChunks(center.x, center.y, halfWidth, halfHeight))
        s_Visible.push_back(static_cast<int>(layer) * MapHdGrid::ChunkCount + index);
    for (int index : s_Visible)
        s_Chunks[index].lastUsed = s_Frame;

    // The nearest to the center of those missing
    const auto wanted = std::find_if(s_Visible.begin(), s_Visible.end(), [](int i) { return s_Chunks[i].state == ChunkState::Empty; });
    if (!idle || wanted == s_Visible.end() || !HasRoomForChunk())
        return;
    s_Chunks[*wanted].state = ChunkState::Loading;
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Request = *wanted;
    s_Wake.notify_one();
}

void MapHd::Render(glm::mat4* projection, glm::mat4* view)
{
    if (s_Visible.empty() || TexturedQuad::m_Shader.m_id == 0)
        return;
    Shader& shader = TexturedQuad::m_Shader;
    shader.Bind();
    shader.SetUniform("tex", 0);
    shader.SetUniform("u_ProjectionMatrix", *projection);
    shader.SetUniform("u_ViewMatrix", *view);
    shader.SetUniform("u_ModelMatrix", glm::mat4(1.0f));
    shader.SetUniform("u_Scale", 1.0f);
    for (int index : s_Visible)
        if (s_Chunks[index].state == ChunkState::Loaded)
            s_Chunks[index].mesh->Render();
    shader.Unbind();
}

void MapHd::Destroy()
{
    if (!s_Enabled)
        return;
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        s_Stop = true;
    }
    s_Wake.notify_one();
    s_Worker.join();
    Log("MAP HD: at most " + std::to_string(s_PeakLoaded) + " chunks loaded at once; least memory free when one was asked for, MB: " +
        (s_LeastFree == FreeMemory::Unknown ? std::string("unknown") : std::to_string(s_LeastFree >> 20)));
    for (int i = 0; i < Count; ++i)
        Unload(i);
    s_Visible.clear();
    s_Enabled = false;
}
