#include "ObjectInfo.h"

#include "Data.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Localization.h"
#include "Map.h"
#include "TypeInfo.h"
#include "Ui.h"

namespace
{
    // Every Korok friend is the same puzzle: its kind says nothing its title does not
    std::string OwnName(const Data::Object& object)
    {
        return object.type == Data::ObjectType::CarryKorok ? std::string() : object.name;
    }
}

ObjectInfo::~ObjectInfo()
{
    Close();
}

void ObjectInfo::Open(int object)
{
    Close();
    m_Object = object;
    m_Icon = new TexturedQuad();
    m_Icon->Create(Data::InfoOf(Data::Objects()[object].type).icon);
}

void ObjectInfo::Close()
{
    m_Object = -1;
    delete m_Icon;
    m_Icon = nullptr;
}

void ObjectInfo::Render()
{
    if (!IsOpen())
        return;
    const Data::Object& object = Data::Objects()[m_Object];
    const Data::TypeInfo& type = Data::InfoOf(object.type);

    const size_t mark = Ui::CardBegin();
    const std::string name = OwnName(object);
    float top = Ui::CardHeaderNamed(m_Icon, 40.0f, type.singular, name, Map::StackRankText());
    // The map only shows what is missing, so a card does not say that it is; only that it was done meanwhile.
    if (Map::IsManuallyMarked(m_Object))
        top = Ui::StatusRow(top, Localization::Get(Localization::Text::MarkedByYou), Ui::Colors::Good);
    else if (Map::m_Found[m_Object])
        top = Ui::StatusRow(top, type.done, Ui::Colors::Good);
    m_LastBottom = Ui::CardEnd(mark, top);

    Ui::FlushShapes();
    if (m_Icon->m_Texture)
        m_Icon->Render();
}

bool ObjectInfo::IsPositionOn(const glm::vec2& position) const
{
    return position.x >= Ui::Left() && position.x <= Ui::Left() + Ui::PanelWidth &&
           position.y >= Ui::CardBottom(m_LastBottom) && position.y <= Ui::Top();
}

std::string ObjectInfo::NameOf(int object)
{
    const Data::Object& data = Data::Objects()[object];
    const std::string name = OwnName(data);
    return name.empty() ? Data::InfoOf(data.type).singular : name;
}
