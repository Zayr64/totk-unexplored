#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include "Armor.h"
#include "Chests.h"
#include "Extras.h"
#include "ObjectState.h"
#include "Quests.h"
#include "Regions.h"
#include "TestFile.h"
#include "TextTable.h"

namespace
{
    // A file with its END line
    std::string File(const std::string& name, const std::string& lines, int version = 1)
    {
        int count = 1;
        for (const char c : lines)
            count += c == '\n';
        return "# " + name + " " + std::to_string(version) + "\n" + lines + "END " + std::to_string(count) + "\n";
    }

    void TestTable()
    {
        std::vector<TextTable::Row> rows;
        std::string note;
        assert(TextTable::Parse(File("KIND", "a\t1\t\nb\n"), "KIND", 1, rows, note));
        assert(rows.size() == 2 && rows[0].size() == 3 && rows[0][2].empty() && rows[1][0] == "b");
        assert(!TextTable::Parse(File("OTHER", "a\n"), "KIND", 1, rows, note) && rows.empty());
        assert(!TextTable::Parse("", "KIND", 1, rows, note));
        assert(!TextTable::Parse("# KIND 1\na\nEND 9\n", "KIND", 1, rows, note)); // cut in the middle
        assert(!TextTable::Parse("# KIND 1\na\nb\n", "KIND", 1, rows, note) && rows.empty()); // and before its last line
        assert(TextTable::Parse("# KIND 1\r\na\t2\r\nEND 2\r\n", "KIND", 1, rows, note) && rows[0][1] == "2");
        assert(!TextTable::Load("not there.txt", "KIND", 1, rows, note) && !note.empty());

        uint32_t hash = 0;
        uint64_t id = 0;
        float number = 0.0f;
        assert(TextTable::ReadHash("4294967295", hash) && hash == 0xFFFFFFFFu && !TextTable::ReadHash("4294967296", hash));
        assert(!TextTable::ReadHash("", hash) && !TextTable::ReadHash("-1", hash) && !TextTable::ReadHash("1x", hash));
        assert(TextTable::ReadId("18446744073709551615", id) && id == ~0ull && !TextTable::ReadId("18446744073709551616", id));
        assert(TextTable::ReadNumber("-12.50", number) && number == -12.5f && !TextTable::ReadNumber("nan", number));
        assert(TextTable::List("-").empty() && TextTable::List("a,b").size() == 2);
    }

    void TestChests()
    {
        std::string note;
        assert(Chests::Parse(File("TOTK_COMPANION_CHESTS",
                                  "chest\t10\t0\t1\t2\t3\t1\t1\tarmor\tice\t70,71\tA tunic\tA cave\t-\n"
                                  "chest\t11\t21\t1\t2\t3\t0\t1\tweapon\t-\t-\tA sword\t\tWeapon_1\n"
                                  "chest\t12\t0\t1\t2\t3\t1\t0\tarrows\t-\t-\tArrows\t\t-\n"
                                  "chest\t0\t0\t1\t2\t3\t1\t0\tarrows\t-\t-\tWithout an id\t\t-\n"
                                  "chest\t13\t0\t1\t2\t3\t5\t1\tweapon\t-\t-\tIn no layer\t\t-\n"
                                  "shrine\t30\t31\tArrows\nshrine\t30\t32\tA bow\n", 2), note));
        assert(note.find("2 lines not read") != std::string::npos);
        assert(Chests::Rare().size() == 2 && Chests::CommonCount() == 1);
        const Chests::Chest& tunic = Chests::Rare()[0];
        const Chests::Chest& sword = Chests::Rare()[1];
        assert(tunic.way == Chests::Way::Ice && tunic.cave == "A cave" && tunic.group == Chests::Group::Armor);
        assert(sword.way == Chests::Way::None && sword.group == Chests::Group::Weapon && sword.layer == Data::Layer::Depths && sword.weapon == "Weapon_1" && tunic.weapon.empty());

        SaveParser::Save save;
        assert(!Chests::IsOpened(tunic, save) && !Chests::IsHad(tunic, save) && !Chests::IsOpened(sword, save));
        save.flags[71] = 1;
        assert(Chests::IsHad(tunic, save) && !Chests::IsOpened(tunic, save));
        save.ids = {10, 11};
        assert(Chests::IsOpened(tunic, save) && !Chests::IsOpened(sword, save)); // the sword's has a flag of its own
        save.flags[21] = 1;
        assert(Chests::IsOpened(sword, save));

        int opened = 0, total = 0;
        save.flags[32] = 1;
        assert(Chests::OfShrine(30, save, opened, total) && opened == 1 && total == 2 && !Chests::OfShrine(29, save, opened, total));
        // Completed with a chest left: done, and still on the map
        Data::Object shrine;
        shrine.type = Data::ObjectType::Shrine;
        shrine.flag = 30;
        assert(!ObjectState::IsPending(shrine, save));
        save.flags[30] = SaveParser::ClearValue;
        assert(ObjectState::IsFound(shrine, save) && ObjectState::IsPending(shrine, save));
        save.flags[31] = 1;
        assert(!ObjectState::IsPending(shrine, save));
        assert(!Chests::Parse("something else", note) && Chests::Rare().empty());
    }

    bool Holds(const std::string& text, const SaveParser::Save& save)
    {
        Quests::Condition condition;
        assert(Quests::ReadCondition(text, condition));
        return Quests::Holds(condition, save);
    }

    void TestQuests()
    {
        SaveParser::Save save;
        save.flags[1] = 1;
        save.flags[2] = 5;
        assert(Holds("b1", save) && !Holds("b3", save) && Holds("b3 !", save) && Holds("e2=4,5", save) && !Holds("e2=4", save));
        save.lists[7] = 5;
        assert(Holds("l7=0", save) && !Holds("l7=1", save) && Holds("l7=2 l8=0 ! &", save));
        assert(Holds("b1 b3 |", save) && !Holds("b1 b3 &", save) && Holds("b1 b3 ! & e2=5 &", save));
        Quests::Condition condition;
        for (const char* bad : {"", "&", "b1 &", "b1 b2", "!", "x1", "e1", "b1=2", "e1=x", "b"})
            assert(!Quests::ReadCondition(bad, condition));

        std::string note;
        assert(Quests::Parse(File("TOTK_COMPANION_QUESTS",
                                  "quest\tFirst\t100\tmain\t1\t1\t2\t3\t-\tThe first\t\t\n"
                                  "step\t7\tGo there\nmarker\t2\t5\t6\t7\t-\nmarker\t1\t8\t9\t9\tb50\n"
                                  "step\t8\tCome back\nmarker\t1\t8\t9\t9\tb50\n"
                                  "quest\tSecond\t200\tside\t1\t1\t2\t3\te100=1275749364\tThe second\tSomeone\tA village\n"
                                  "step\t9\tLook\n"
                                  "quest\tThird\t300\tside\t1\t1\t2\t3\te200=9,1275749364\tThe third\t\t\n"
                                  "step\t9\tLook\n"
                                  "quest\tBad\t400\tnothing\t1\t1\t2\t3\t-\tOf no kind\t\t\nstep\t9\tOf the bad one\n"), note));
        assert(note.find("2 lines not read") != std::string::npos && Quests::All().size() == 3);
        const Quests::Quest& first = Quests::All()[0];
        const Quests::Quest& second = Quests::All()[1];
        const Quests::Quest& third = Quests::All()[2];
        assert(first.steps.size() == 2 && first.steps[0].markers.size() == 2 && second.steps.size() == 1);

        assert(Quests::StepOf(first, save) == Quests::NotTaken && Quests::CanBeTaken(first, save) && !Quests::CanBeTaken(second, save));
        Quests::Until until;
        assert(Quests::WaitsFor(second, save, until) == 0 && until == Quests::Until::Done);
        assert(Quests::WaitsFor(third, save, until) == 1 && until == Quests::Until::Taken);
        save.flags[100] = 8;
        assert(Quests::StepOf(first, save) == 1 && Quests::HasMarker(first.steps[1], save));
        save.flags[50] = 1; // its only marker goes away
        assert(!Quests::HasMarker(first.steps[1], save) && Quests::HasMarker(first.steps[0], save));
        save.flags[100] = Quests::CompleteValue;
        assert(Quests::StepOf(first, save) == Quests::Done && Quests::CanBeTaken(second, save));
        assert(Quests::WaitsFor(second, save, until) == -1);
        save.flags[200] = Quests::NotReadyValue;
        assert(Quests::StepOf(second, save) == Quests::NotTaken);
    }

    void TestArmor()
    {
        std::string note;
        assert(Armor::Parse(File("TOTK_COMPANION_ARMOR",
                                 "material\tOre\tAmber\nfairy\t900\nfairy\t901\nset\tA set\n"
                                 "piece\tHat\t0\tA hat\tWarm\n"
                                 "level\t1\t3\t0\t-\nlevel\t2\t5\t10\tOre:5\nlevel\t3\t8\t50\tOre:9\n"
                                 "chest\t77\t1\t1\t2\t3\nshop\tStatue\t\t100\tpoes\tagain\t0\t1\t2\t3\n"
                                 "piece\tShoes\t2\tShoes\t\nlevel\t4\t3\t0\t-\nlevel\t5\t5\t10\tOre:5\n"
                                 "shop\tTailor\tA village\t70\trupees\tnow\t1\t1\t2\t3\nshop\tLater\t\t70\trupees\tf55\t1\t1\t2\t3\n"
                                 "piece\tRing\t0\tA ring\t\nlevel\t6\t3\t0\t-\n"
                                 "piece\tNothing\t0\tWithout levels\t\n"), note));
        assert(note.find("1 lines not read") != std::string::npos && Armor::Pieces().size() == 3);
        assert(Armor::MaterialName("Ore") == "Amber" && Armor::MaterialName("Other") == "Other");
        const Armor::Piece& hat = Armor::Pieces()[0];
        const Armor::Piece& shoes = Armor::Pieces()[1];
        assert(hat.MaxStars() == 2 && hat.set == "A set" && hat.sources.size() == 2 && shoes.sources[0].price == 70);

        SaveParser::Save save;
        Armor::Plan plan = Armor::MakePlan(save);
        assert(plan.had == 0 && plan.maxStars == 3 && plan.maxFairies == 2 && plan.pieces[0].state == Armor::State::Missing);
        assert(Armor::IsOpen(hat.sources[0], plan.pieces[0], save) && !Armor::IsOpen(hat.sources[1], plan.pieces[0], save));
        assert(Armor::IsOpen(shoes.sources[0], plan.pieces[1], save) && !Armor::IsOpen(shoes.sources[1], plan.pieces[1], save));
        save.flags[55] = 1;
        assert(Armor::IsOpen(shoes.sources[1], plan.pieces[1], save));

        for (const uint32_t flag : {1u, 4u, 6u})
        {
            save.flags[flag] = 1;
            save.armor.insert(flag);
        }
        plan = Armor::MakePlan(save);
        assert(plan.had == 3 && plan.pieces[0].state == Armor::State::NeedsFairy && plan.pieces[2].state == Armor::State::Complete);
        assert(!Armor::IsOpen(hat.sources[0], plan.pieces[0], save)); // the chest gave it
        save.flags[901] = Quests::CompleteValue;
        save.materials["Ore"] = 6;
        plan = Armor::MakePlan(save);
        assert(plan.fairies == 1 && plan.pieces[0].state == Armor::State::Short && plan.ready == 0); // no rupees
        save.rupees = 500;
        plan = Armor::MakePlan(save);
        assert(plan.ready == 2 && plan.readyAtOnce == 1 && plan.pieces[0].shares && plan.pieces[1].shares);
        save.materials["Ore"] = 10;
        plan = Armor::MakePlan(save);
        assert(plan.readyAtOnce == 2 && !plan.pieces[0].shares);
        // Up one star, and then sold
        save.flags[2] = 1;
        save.armor = {2, 4};
        plan = Armor::MakePlan(save);
        assert(plan.pieces[0].now == 1 && plan.pieces[0].state == Armor::State::NeedsFairy && plan.stars == 1);
        save.armor.clear();
        plan = Armor::MakePlan(save);
        assert(plan.pieces[0].state == Armor::State::NotCarried && plan.stars == 1 && Armor::IsOpen(hat.sources[1], plan.pieces[0], save));
    }

    // A grid of 4 x 2: the west to one, the east to another, that takes one more in the south
    void TestRegions()
    {
        const std::string name = "TOTK_COMPANION_REGIONS";
        const std::string regions = "grid\t4\t2\nregion\tWest\nregion\tEast\n";
        std::string note;
        assert(Regions::At(0.0f, 0.0f) == -1);
        assert(Regions::Parse(File(name, regions + "row\t1,2,2,2\nrow\t1,1,2,3\n"), note));
        assert(Regions::All().size() == 2 && Regions::All()[1].name == "East");
        assert(Regions::At(-1.0f, -1.0f) == 0 && Regions::At(1.0f, -1.0f) == 1 && Regions::At(-1.0f, 1.0f) == 1);
        assert(Regions::At(-5999.0f, 4999.0f) == 0 && Regions::At(5999.0f, -4999.0f) == 1);
        assert(Regions::At(6000.0f, 0.0f) == -1 && Regions::At(0.0f, -5001.0f) == -1 && Regions::At(NAN, 0.0f) == -1);
        assert(Regions::Parse(File(name, regions + "row\t1,4\nrow\t=\n"), note) && Regions::At(5999.0f, 4999.0f) == 0);
        // All or nothing: a row missing, one too short, a region that is not there, "=" with nothing before it
        for (const char* rows : {"row\t1,4\n", "row\t1,4\nrow\t1,3\n", "row\t1,4\nrow\t3,4\n", "row\t=\nrow\t1,4\n", "row\t1,4\nrow\t1,4,2\n"})
            assert(!Regions::Parse(File(name, regions + rows), note) && Regions::All().empty() && Regions::At(0.0f, 0.0f) == -1);
    }

    // The files of the card, when there are some: every line read, and what a finished save says of them
    void TestReal(const std::string& folder, const std::string& finished)
    {
        std::vector<std::string> notes;
        const size_t before = Data::Objects().size();
        Extras::Load(folder, notes);
        assert(notes.size() == 8 && Regions::All().size() == 15);
        for (const std::string& note : notes)
        {
            std::printf("%s\n", note.c_str());
            assert(note.find("END checked") != std::string::npos && (note.find("not read") == std::string::npos || note.find(" 0 lines not read") != std::string::npos));
        }
        const std::vector<uint8_t> bytes = ReadAll(finished.c_str());
        SaveParser::Save save;
        std::string error;
        assert(SaveParser::Parse(bytes.data(), bytes.size(), save, error));
        int left[Data::TypeCount] = {}, total[Data::TypeCount] = {};
        for (size_t i = before; i < Data::Objects().size(); ++i)
        {
            const Data::Object& object = Data::Objects()[i];
            ++total[static_cast<int>(object.type)];
            left[static_cast<int>(object.type)] += !ObjectState::IsFound(object, save);
            assert(object.position.x >= -6000.0f && object.position.x <= 6000.0f && object.position.z >= -5000.0f && object.position.z <= 5000.0f);
        }
        for (int type = Data::FileTypeCount; type < Data::TypeCount; ++type)
            std::printf("type %d: %d, not done in the finished save %d\n", type, total[type], left[type]);
        assert(left[static_cast<int>(Data::ObjectType::Quest)] == 0);
        const Armor::Plan plan = Armor::MakePlan(save);
        std::printf("finished save: %d pieces of %d, %d stars of %d, %d fairies of %d, %d rupees, %d materials\n", plan.had,
                    static_cast<int>(plan.pieces.size()), plan.stars, plan.maxStars, plan.fairies, plan.maxFairies, save.rupees,
                    static_cast<int>(save.materials.size()));
        assert(plan.fairies == 4 && plan.maxFairies == 4);
    }
}

int main(int argc, char** argv)
{
    TestTable();
    TestChests();
    TestQuests();
    TestArmor();
    TestRegions();
    if (argc == 3)
        TestReal(argv[1], argv[2]);
}
