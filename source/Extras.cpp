#include "Extras.h"

#include "Armor.h"
#include "Chests.h"
#include "Cooking.h"
#include "Level.h"
#include "Materials.h"
#include "Places.h"
#include "Quests.h"
#include "Regions.h"

namespace
{
    Data::Object Make(Data::ObjectType type, int detail, Data::Layer layer, const Data::Point& position, const std::string& name)
    {
        Data::Object object;
        object.type = type;
        object.detail = detail;
        object.layer = layer;
        object.position = position;
        object.name = name;
        return object;
    }

    void AddChests(std::vector<Data::Object>& objects)
    {
        const std::vector<Chests::Chest>& chests = Chests::Rare();
        for (size_t i = 0; i < chests.size(); ++i)
        {
            Data::Object object = Make(Data::ObjectType::RareChest, static_cast<int>(i), chests[i].layer, chests[i].position,
                                       chests[i].item);
            object.flag = chests[i].flag;
            object.guid = chests[i].flag != 0 ? 0 : chests[i].id;
            objects.push_back(object);
        }
    }

    void AddQuests(std::vector<Data::Object>& objects)
    {
        const std::vector<Quests::Quest>& quests = Quests::All();
        for (size_t i = 0; i < quests.size(); ++i)
        {
            const Quests::Quest& quest = quests[i];
            // Where it is taken; the main quests only show while in progress
            Data::Object object = Make(Data::ObjectType::Quest, static_cast<int>(i), quest.layer, quest.position, quest.name);
            object.flag = quest.flag;
            if (quest.kind != Quests::Kind::Main)
                objects.push_back(object);
            // Where each step leads: each marker of the game, and where the quest was taken for when none shows
            object.type = Data::ObjectType::ActiveQuest;
            for (size_t s = 0; s < quest.steps.size(); ++s)
            {
                object.step = static_cast<int>(s);
                object.marker = -1;
                object.layer = quest.layer;
                object.position = quest.position;
                objects.push_back(object);
                for (size_t m = 0; m < quest.steps[s].markers.size(); ++m)
                {
                    object.marker = static_cast<int>(m);
                    object.layer = quest.steps[s].markers[m].layer;
                    object.position = quest.steps[s].markers[m].position;
                    objects.push_back(object);
                }
            }
        }
    }
}

void Extras::Load(const std::string& folder, std::vector<std::string>& notes)
{
    std::vector<Data::Object> objects;
    std::string note;
    if (Chests::Load(folder + "/chests.txt", note))
        AddChests(objects);
    notes.push_back("chests.txt: " + note);
    if (Quests::Load(folder + "/quests.txt", note))
        AddQuests(objects);
    notes.push_back("quests.txt: " + note);
    Armor::Load(folder + "/armor.txt", note);
    notes.push_back("armor.txt: " + note);
    Regions::Load(folder + "/regions.txt", note);
    notes.push_back("regions.txt: " + note);
    Level::Load(folder + "/level.txt", note);
    notes.push_back("level.txt: " + note);
    Places::Load(folder + "/places.txt", note);
    notes.push_back("places.txt: " + note);
    Materials::Load(folder + "/materials.txt", note);
    notes.push_back("materials.txt: " + note);
    Cooking::Load(folder + "/recipes.txt", note);
    notes.push_back("recipes.txt: " + note);
    Data::Add(std::move(objects));
}
