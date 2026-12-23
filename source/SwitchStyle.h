#pragma once

#include <cstdint>
#include <string>

#include <glm/glm.hpp>

class Font;
class ShapeBatch;

// The look of BotW Companion, kept as the user chose it there: one palette, and the pieces of the game's and the
// Switch's own menus. Coordinates are those of the ShapeBatch and the Font (y up).
namespace SwitchStyle
{
    // That of the game's pause menu, cream over black
    const glm::vec3 TextColor(0.961f, 0.945f, 0.878f);
    const glm::vec3 TextDim(0.690f, 0.667f, 0.588f);
    const glm::vec3 Accent(0.525f, 0.910f, 1.0f);
    const glm::vec3 Gold(0.953f, 0.796f, 0.306f);
    const glm::vec3 Good(0.576f, 0.878f, 0.549f);
    const glm::vec3 Warn(0.957f, 0.651f, 0.325f);
    const glm::vec3 BarRgb(0.026f, 0.025f, 0.020f);
    const glm::vec4 RowOn(0.22f, 0.21f, 0.17f, 0.92f);
    const glm::vec4 Hairline(0.961f, 0.945f, 0.878f, 0.24f);
    const glm::vec3 Cyan(0.525f, 0.910f, 1.0f);
    const glm::vec4 TileOn(0.200f, 0.193f, 0.162f, 1.0f);
    const glm::vec4 TileOff(0.105f, 0.101f, 0.085f, 1.0f);
    const glm::vec4 TrackOff(0.32f, 0.31f, 0.27f, 1.0f);
    const glm::vec4 RowSelected(0.525f, 0.910f, 1.0f, 0.08f);
    // Around the map and behind the tabs, the tabs' lists, and the panels over the map
    const glm::vec4 Background(0.039f, 0.038f, 0.031f, 1.0f);
    const glm::vec4 Panel(0.071f, 0.067f, 0.055f, 1.0f);
    const glm::vec4 MapPanel(0.050f, 0.048f, 0.039f, 0.94f);
    const glm::vec3 LiftColor(0.961f, 0.945f, 0.878f);
    constexpr float LiftBoost = 1.2f;
    constexpr float CornerFactor = 0.35f;
    // A surface lighter than what is under it (a card, a track), and the radius of a corner of one.
    inline glm::vec4 Lift(float alpha) { return glm::vec4(LiftColor, alpha * LiftBoost); }
    constexpr float Corner(float radius) { return radius * CornerFactor; }

    // A thin line `inset` from the edges of a panel, with its corners marked; and one more line
    // under the bar on top (`y`: the bar's bottom).
    void PanelFrame(ShapeBatch& shapes, float left, float bottom, float right, float top, float inset);
    void BarLine(ShapeBatch& shapes, float left, float right, float y);
    // A section's name or a card's title: with the game's title font when it is on the SD (its
    // characters are those of the text after Font::TitleBase; the ones it does not have stay as they are).
    std::string Title(Font& font, const std::string& text);

    // The frame of the selected item, as on the HOME menu: cyan, pulsing, around the item and a gap away from it (four
    // lit corners, as the game's cursor).
    // Drawn before the item; `gap` is the colour behind it. The legend's cells stand apart (outset 6, thickness 3);
    // the rows of a table touch each other, so theirs is drawn inside the row (inset the row by `outset`).
    void SelectionFrame(ShapeBatch& shapes, float left, float bottom, float right, float top, float radius,
                        unsigned int frame, const glm::vec3& gap, float outset = 6.0f, float thickness = 3.0f);

    // A toggle as in System Settings (30 x 16), its top right corner given: cyan with the knob right when on, grey
    // with it left when off.
    constexpr float ToggleWidth = 30.0f;
    constexpr float ToggleHeight = 16.0f;
    void Toggle(ShapeBatch& shapes, float right, float top, bool on);

    // The mark of the tab in use under its content (icon and title: left to right, the title's baseline), and the
    // colour of a tab's title: gold, with a gold line under it.
    void TabMark(ShapeBatch& shapes, float left, float right, float baseline);
    glm::vec3 TabTitleColor(bool active);

    // The Switch's own symbol of a button ("A", "ZL", "+", "<", "Up/Down"...; filled, as the HOME menu's bar draws
    // them) from the console's Nintendo Extension font, as UTF-8; "" when there is none or the font is missing.
    std::string ButtonGlyphs(Font& font, const std::string& name);
    // The scale that draws those symbols `height` tall, and the baseline that centres them on `centerY`.
    float GlyphScale(Font& font, float height);
    float GlyphBaseline(Font& font, float scale, float centerY);
    // The height of a capital letter of the font at a scale.
    float CapHeight(Font& font, float scale);

    // A small label with a rounded background and, optionally, a coloured dot (where the data comes from). `top`:
    // its top edge; `anchorRight`: x is its right edge. Returns its width.
    constexpr float ChipHeight = 30.0f;
    float ChipWidth(Font& font, const std::string& text, bool dot);
    float Chip(ShapeBatch& shapes, Font& font, const std::string& text, float x, float top, bool anchorRight,
               const glm::vec4& background, const glm::vec3* dotColor = nullptr);

    // When a save was made, as the game keeps it (its local time written as if it were UTC): "24/11 16:11"; "" for 0.
    std::string SaveDate(uint32_t seconds);
    // Where the data comes from: "Live from the game" (green dot), "Save copy \xC2\xB7 24/11 16:11" (the game is open and a
    // copy is shown: orange dot), "Save \xC2\xB7 24/11 16:11". `brief`: the date alone, for little room.
    enum class Source { Save, Copy, Live };
    std::string SourceText(Source source, uint32_t saveTime, bool brief, glm::vec3& dotColor, bool& hasDot);
}
