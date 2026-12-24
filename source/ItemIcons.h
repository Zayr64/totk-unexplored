#pragma once

#include <string>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

// The game's own pictures, as PNGs on the SD card (sdmc:/switch/totk-companion/icons/): items/<code>.png, enemies/<code>.png
// and ui/<name>.png. They are never in the app or its repository. One that is missing is not drawn.
namespace ItemIcons
{
    void Init();
    void Destroy();

    std::string ItemPath(const std::string& code);
    std::string EnemyPath(const std::string& code);
    bool HasItem(const std::string& code);
    bool HasUi(const std::string& name);

    // Queue a picture `size` wide, its top left corner given from the top left of the screen, multiplied by `tint`.
    void Item(const std::string& code, float x, float top, float size, const glm::vec4& tint = glm::vec4(1.0f));
    void Enemy(const std::string& code, float x, float top, float size, const glm::vec4& tint = glm::vec4(1.0f));
    void Ui(const std::string& name, float x, float top, float size, const glm::vec4& tint = glm::vec4(1.0f));
    // Draws what was queued: after the shapes, before the text.
    void Flush(const glm::mat4& projection, float screenHeight);
}
