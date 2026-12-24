#include "ObjectInfo.h"

#include "Chests.h"
#include "Data.h"
#include "Graphics/Quad.h"
#include "Graphics/ShapeBatch.h"
#include "Level.h"
#include "Localization.h"
#include "Map.h"
#include "ObjectState.h"
#include "Quests.h"
#include "SavefileIO.h"
#include "TypeInfo.h"
#include "Ui.h"

using Label = Localization::Text;

namespace
{
    // One of the texts of a list that goes in the order of an enum
    template <typename T>
    const std::string& TextOf(Label first, T which)
    {
        return Localization::Get(static_cast<Label>(static_cast<int>(first) + static_cast<int>(which)));
    }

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
    m_Icon->Create(Data::IconOf(Data::Objects()[object].type, Map::LookOf(object)));
}

void ObjectInfo::Close()
{
    m_Object = -1;
    delete m_Icon;
    m_Icon = nullptr;
}

float ObjectInfo::ChestLines(float top) const
{
    const Chests::Chest& chest = Chests::Rare()[Data::Objects()[m_Object].detail];
    if (!chest.cave.empty() && chest.cave != chest.item)
        top = Ui::Paragraph(top, chest.cave, Ui::CardText, Ui::Colors::Text);
    if (Map::IsManuallyMarked(m_Object))
        return Ui::StatusRow(top, Localization::Get(Label::MarkedByYou), Ui::Colors::Good);
    if (Map::m_Found[m_Object])
        return Ui::StatusRow(top, Localization::Get(Chests::IsOpened(chest, *SavefileIO::CurrentState.save) ? Label::Opened
                                                                                                             : Label::ChestItemHad),
                             Ui::Colors::Good);
    // What the hidden level makes of the weapon in it, when it is opened
    Level::Weapon now;
    if (Level::WeaponAt(chest.weapon, Level::Current(SavefileIO::CurrentState.save).weaponLevel, now))
    {
        const bool same = chest.item.compare(0, now.name.size(), now.name) == 0;
        if (same && now.bonus)
            top = Ui::Paragraph(top, Localization::Get(Label::ChestBonusNow), Ui::CardText, Ui::Colors::Gold);
        else if (!same)
            top = Ui::Paragraph(top, Localization::Get(Label::ChestGives) + " " + now.name + (now.bonus ? Localization::Get(Label::ChestBonus) : std::string()),
                                Ui::CardText, Ui::Colors::Gold);
    }
    return chest.way == Chests::Way::None ? top : Ui::Note(top, TextOf(Label::ChestIce, chest.way));
}

float ObjectInfo::QuestLines(float top) const
{
    const Data::Object& object = Data::Objects()[m_Object];
    const Quests::Quest& quest = Quests::All()[object.detail];
    const SaveParser::Save& save = *SavefileIO::CurrentState.save;
    if (object.type == Data::ObjectType::ActiveQuest)
    {
        top = Ui::StatusRow(top, Localization::Get(Label::QuestInProgress), Ui::Colors::Warn, false);
        const std::string& said = quest.steps[object.step].text;
        if (!said.empty())
            top = Ui::Paragraph(top - 2.0f, said, Ui::CardText, Ui::Colors::Text);
        if (object.marker >= 0)
            return top;
        top = Ui::Paragraph(top - 2.0f, Localization::Get(Label::QuestNoMarker), Ui::CardSmall, Ui::Colors::TextDim);
    }
    else if (Map::m_Found[m_Object])
        top = Ui::StatusRow(top, Data::InfoOf(object.type).done, Ui::Colors::Good);
    else if (Quests::CanBeTaken(quest, save))
        top = Ui::StatusRow(top, Localization::Get(Label::QuestNotTaken), Ui::Colors::Warn, false);
    else
    {
        Quests::Until until;
        const int other = Quests::WaitsFor(quest, save, until);
        top = Ui::StatusRow(top, other < 0 ? Localization::Get(Label::QuestNotYet)
                                           : TextOf(Label::QuestAfterTaking, until) + " " + Quests::All()[other].name,
                            Ui::Colors::TextDim, false);
    }
    if (!quest.place.empty())
        top = Ui::Paragraph(top - 2.0f, quest.place, Ui::CardText, Ui::Colors::Text);
    if (!quest.giver.empty())
        top = Ui::Paragraph(top - 2.0f, Localization::Get(Label::QuestGivenBy) + " " + quest.giver, Ui::CardText, Ui::Colors::Text);
    return top;
}

// The chests of a shrine, once it is completed: its icon stays on the map while one is left
float ObjectInfo::ShrineLines(float top) const
{
    int opened = 0, total = 0;
    if (!Map::m_Found[m_Object] || Map::IsManuallyMarked(m_Object) ||
        !Chests::OfShrine(Data::Objects()[m_Object].flag, *SavefileIO::CurrentState.save, opened, total))
        return top;
    return Ui::StatusRow(top, Localization::Get(Label::ChestsInShrine) + " " + std::to_string(opened) + "/" + std::to_string(total),
                         opened == total ? Ui::Colors::Good : Ui::Colors::Warn, opened == total);
}

void ObjectInfo::Render()
{
    if (!IsOpen())
        return;
    const Data::Object& object = Data::Objects()[m_Object];
    const Data::TypeInfo& type = Data::InfoOf(object.type);

    const bool chest = object.type == Data::ObjectType::RareChest;
    const bool quest = object.type == Data::ObjectType::Quest || object.type == Data::ObjectType::ActiveQuest;
    // A chest's title is its group and that of a quest its kind: the legend has one category for all
    const std::string title = chest   ? TextOf(Label::ArmorChests, Chests::Rare()[object.detail].group)
                              : quest ? TextOf(Label::MainQuest, Quests::All()[object.detail].kind)
                                      : std::string(type.singular);

    const size_t mark = Ui::CardBegin();
    const std::string name = OwnName(object);
    float top = Ui::CardHeaderNamed(m_Icon, 40.0f, title, name, Map::StackRankText());
    // The map only shows what is missing, so a card does not say that it is; only that it was done meanwhile.
    if (chest)
        top = ChestLines(top);
    else if (quest)
        top = QuestLines(top);
    else if (Map::IsManuallyMarked(m_Object))
        top = Ui::StatusRow(top, Localization::Get(Label::MarkedByYou), Ui::Colors::Good);
    else if (Map::m_Found[m_Object])
        top = Ui::StatusRow(top, type.done, Ui::Colors::Good);
    if (object.type == Data::ObjectType::Shrine)
        top = ShrineLines(top);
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
