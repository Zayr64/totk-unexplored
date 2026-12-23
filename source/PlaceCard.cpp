#include "PlaceCard.h"

#include <memory>

#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Graphics/Texture2D.h"
#include "Localization.h"
#include "SwitchStyle.h"
#include "Ui.h"

namespace
{
    std::string s_Name;
    std::vector<PlaceCard::Place> s_Places;
    int s_Current = 0;
    std::unique_ptr<TexturedQuad> s_Picture;
    float s_Bottom = 0.0f;
}

void PlaceCard::Open(const std::string& name, const std::string& picturePath, std::vector<Place> places)
{
    s_Name = name;
    s_Places = std::move(places);
    s_Current = 0;
    s_Picture.reset(new TexturedQuad());
    s_Picture->Create(picturePath);
}

void PlaceCard::Close()
{
    s_Places.clear();
    s_Picture.reset();
}

bool PlaceCard::IsOpen()
{
    return !s_Places.empty();
}

int PlaceCard::Count()
{
    return static_cast<int>(s_Places.size());
}

const PlaceCard::Place& PlaceCard::Current()
{
    return s_Places[s_Current];
}

void PlaceCard::Step(int step)
{
    s_Current = (s_Current + step + Count()) % Count();
}

void PlaceCard::Render()
{
    if (!IsOpen())
        return;
    const Place& place = Current();
    const std::string rank = Count() > 1 ? std::to_string(s_Current + 1) + " " + Localization::Get(Localization::Text::Of) + " " +
                                               std::to_string(Count())
                                         : std::string();
    const size_t mark = Ui::CardBegin();
    s_Picture->m_Tint = glm::vec4(1.0f);
    float top = Ui::CardHeaderNamed(s_Picture.get(), 44.0f, place.title, s_Name, rank);
    for (const std::string& line : place.lines)
        top = Ui::Paragraph(top, line, Ui::CardText, Ui::Colors::Text);
    if (!place.note.empty())
        top = Ui::Note(top, place.note);
    s_Bottom = Ui::CardEnd(mark, top);
    Ui::FlushShapes();
    if (s_Picture->m_Texture != nullptr)
        s_Picture->Render();
}

void PlaceCard::RenderPin(glm::mat4* projection, const glm::vec2& screenPosition)
{
    constexpr float Radius = 25.0f, Picture = 38.0f;
    Ui::Shapes().AddCircle(screenPosition, Radius, glm::vec4(SwitchStyle::BarRgb, 0.88f));
    Ui::Shapes().AddRing(screenPosition, Radius, Radius + 3.0f, glm::vec4(Ui::Colors::Accent, 1.0f));
    Ui::FlushShapes(*projection);
    if (s_Picture == nullptr || s_Picture->m_Texture == nullptr || s_Picture->m_Texture->m_Height <= 0)
        return;
    TexturedQuad& quad = *s_Picture;
    glm::mat4* const oldProjection = quad.m_ProjectionMatrix;
    glm::mat4* const oldView = quad.m_ViewMatrix;
    const float oldScale = quad.m_Scale;
    quad.m_ProjectionMatrix = projection;
    quad.m_ViewMatrix = nullptr;
    quad.m_Scale = Picture / static_cast<float>(quad.m_Texture->m_Height);
    quad.m_Position = screenPosition;
    quad.Render();
    quad.m_ProjectionMatrix = oldProjection;
    quad.m_ViewMatrix = oldView;
    quad.m_Scale = oldScale;
}

bool PlaceCard::IsPositionOn(const glm::vec2& position)
{
    return IsOpen() && position.x >= Ui::Left() && position.x <= Ui::Left() + Ui::PanelWidth &&
           position.y >= Ui::CardBottom(s_Bottom) && position.y <= Ui::Top();
}
