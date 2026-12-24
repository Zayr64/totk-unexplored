#pragma once

#include <functional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "SwitchStyle.h"
#include "Ui.h"

// What the header and the sections other than the map are drawn with, as in the BotW Companion: a screen of its own,
// Zoom times smaller than the real one and stretched to it, with its origin at the top left.
namespace Canvas
{
    constexpr float Zoom = 1.25f;
    constexpr float Width = 1280.0f / Zoom;
    constexpr float Height = 720.0f / Zoom;
    constexpr float HeaderHeight = 56.0f;
    constexpr float FooterHeight = 46.0f;
    // Fractions of the font's 44 px
    constexpr float SmallText = 0.36f;
    constexpr float RowText = 0.38f;

    const glm::vec4 CardColor(SwitchStyle::Lift(0.045f));

    // Between them, shapes go under the pictures and those under the text, whatever the order they come in.
    void Begin();
    void End();

    void Rect(float x, float top, float width, float height, const glm::vec4& color);
    void RoundRect(float x, float top, float width, float height, float radius, const glm::vec4& color);
    // `baseline`: from the top of the screen. The x after the text.
    float Text(const std::string& text, float x, float baseline, float scale, const glm::vec3& color);
    void TextRight(const std::string& text, float right, float baseline, float scale, const glm::vec3& color);
    float TextWidth(const std::string& text, float scale);
    std::string Fit(const std::string& text, float scale, float width); // cut to a width, with "..."
    constexpr float LeastShrink = 0.87f;
    // A text in a room: a little smaller when it does not fit, and only then cut. What is in `tail` ("40%") always
    // shows whole after it. Returns where it ends.
    float TextIn(const std::string& text, float x, float baseline, float scale, float width, const glm::vec3& color, const std::string& tail = "");
    std::vector<std::string> Wrap(const std::string& text, float scale, float width);
    std::string Number(int number); // "12,345"

    // A card with a number, one of a row across the screen
    struct Stat
    {
        std::string label;
        std::string value;
        glm::vec3 color;
        std::string extra;  // after the value, dim
        float bar = -1.0f;  // 0 to 1: a bar after them; negative: none
        float weight = 1.0f; // its share of the width
    };
    float StatCards(const std::vector<Stat>& stats, float top); // the y under them

    // A list on the left of the screen, in groups with a title each (none for an empty text)
    struct List
    {
        int cursor = 0;
        int scroll = 0;
        int visible = 1; // lines on the screen
        int lines = 0;   // items and titles
    };
    constexpr float ListWidth = 430.0f;
    constexpr float ListLine = 34.0f;
    // `groupOf`: of each item, in the order of the list. `drawItem(i, top)` draws the line of one.
    void GroupedList(List& list, const std::vector<int>& groupOf, const std::vector<std::string>& titles, float top, float bottom,
                     const std::function<void(int, float)>& drawItem);
    // Up and Down move the cursor, Left and Right by pages; all repeat while held.
    void MoveInList(List& list, int items, unsigned long long pressed, unsigned long long held);

    // A grid of cells: the four directions move the cursor by one, and repeat while held.
    void MoveInGrid(int& cursor, int items, int columns, unsigned long long pressed, unsigned long long held);
    void KeepInView(int line, int& scroll, int lines, int visible);
    void ScrollBar(float top, float height, int lines, int visible, int scroll); // on the right edge; none when all fit
    void Selected(float x, float top, float width, float height, float radius); // the cell with the cursor

    void Footer(const std::vector<Ui::Hint>& hints);
    void Toast(); // the current one, over all that was drawn: after End
    // One line in the middle of the screen
    void Message(const std::string& text);
}
