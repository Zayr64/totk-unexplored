#pragma once

#include <string>

#include <glm/vec2.hpp>

class TexturedQuad;

// The card of an object: what it is, its name, and that it is done when the save or the user says so.
class ObjectInfo
{
public:
    ~ObjectInfo();

    void Open(int object); // an index into Data::Objects()
    void Close();
    void Render();
    bool IsPositionOn(const glm::vec2& position) const;

    bool IsOpen() const { return m_Object >= 0; }
    int Object() const { return m_Object; }

    // Its name, or its type when it has none of its own.
    static std::string NameOf(int object);

    float m_LastBottom = 0.0f; // where the content ended when last drawn: the block's bottom for touches

private:
    int m_Object = -1;
    // What each kind of card has under its header: takes the top of the next line and returns that of the one after.
    float ChestLines(float top) const;
    float QuestLines(float top) const;
    float ShrineLines(float top) const;

    TexturedQuad* m_Icon = nullptr;
};
