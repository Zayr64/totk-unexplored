#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

#include "Armor.h"
#include "Level.h"
#include "Materials.h"
#include "Places.h"
#include "TestFile.h"

namespace
{
    std::string File(const std::string& name, const std::string& lines)
    {
        int count = 1;
        for (const char c : lines)
            count += c == '\n';
        return "# " + name + " 1\n" + lines + "END " + std::to_string(count) + "\n";
    }

    bool Near(float a, float b) { return std::fabs(a - b) < 0.01f; }

    const char* const LevelLines = "rate\t0.01\t0.0075\t0.5\t0.5\t1\t0.1\n"
                                   "enemy\tEnemy_A\tRed\t10\t10\t0\t1\t2\t3\t4\t5\n"
                                   "enemy\tEnemy_B\tBlue\t100\t2\t1\t11\t12\t13\t14\t15\n"
                                   "family\tEnemy_A:8:Enemy_A:Red\tEnemy_B:17:Enemy_B:Blue\tEnemy_C:34:Enemy_C:Black: one\n"
                                   "series\tSword_1:11:0\tSword_1:15:1\tSword_2:19:0\tSword_3:27:2\n"
                                   "series\tSword_2:30:0\tSword_3:40:0\n"
                                   "weapon\tSword_1\tOld sword\nweapon\tSword_2\tSword\nweapon\tSword_3\tGood sword\n";

    void TestLevel()
    {
        std::string note;
        assert(Level::Parse(File("TOTK_COMPANION_LEVEL", LevelLines), note) && note.find("not read") == std::string::npos);
        assert(Level::Enemies().size() == 2 && Level::Families()[0][2].name == "Black: one");
        SaveParser::Save save;
        Level::Now now = Level::Compute(save);
        assert(now.points == 0.0f && now.kinds == 0 && Near(now.mostPoints, 10 * 10 * 2 + 100 * 2 * 2) && !now.enemies[0].Complete());
        save.flags = {{1, 3}, {2, 1}, {3, 2}}; // three defeats, one without damage, two headshots: 30 + 5 + 10
        now = Level::Compute(save);
        assert(Near(now.points, 45.0f) && now.kinds == 1 && Near(now.enemyLevel, 0.45f) && Near(now.weaponLevel, 0.3375f));
        save.flags = {{1, 25}, {4, 40}, {11, 1}, {14, 5}}; // more defeats than count, the bonus as much as them; a boss's, a tenth
        now = Level::Compute(save);
        assert(now.enemies[0].defeats == 10 && Near(now.enemies[0].base, 100.0f) && Near(now.enemies[0].bonus, 100.0f) &&
               now.enemies[0].Complete() && now.enemies[0].AllDefeats(Level::Enemies()[0]));
        assert(Near(now.enemies[1].bonus, 50.0f) && !now.enemies[1].AllDefeats(Level::Enemies()[1]) && Near(now.points, 350.0f));

        const std::vector<Level::Rank>& family = Level::Families()[0];
        assert(Level::RankAt(family, "Enemy_A", 8.0f).name == "Red" && Level::RankAt(family, "Enemy_A", 8.5f).name == "Blue");
        assert(Level::RankAt(family, "Enemy_A", 99.0f).name == "Black: one" && Level::RankAt(family, "Enemy_B", 5.0f).name == "Blue");
        assert(Level::FirstRankAt(family, 0.0f) == 0 && Level::FirstRankAt(family, 17.5f) == 2);
        Level::Weapon weapon;
        assert(!Level::WeaponAt("Sword_9", 50.0f, weapon));
        assert(Level::WeaponAt("Sword_1", 11.0f, weapon) && weapon.name == "Old sword" && !weapon.bonus);
        assert(Level::WeaponAt("Sword_1", 12.0f, weapon) && weapon.name == "Old sword" && weapon.bonus);
        assert(Level::WeaponAt("Sword_1", 50.0f, weapon) && weapon.name == "Good sword" && weapon.bonus);
        // A chest with the second sword: from its own step on, and the last step of a series starts nothing
        assert(Level::WeaponAt("Sword_2", 20.0f, weapon) && weapon.name == "Good sword");
        assert(Level::WeaponAt("Sword_3", 50.0f, weapon) && weapon.name == "Good sword" && !weapon.bonus);
    }

    void TestPlaces()
    {
        std::string note;
        assert(!Places::Parse("", note) && !Places::Parse(File("TOTK_COMPANION_OTHER", "x\n"), note));
        assert(Places::Parse(File("TOTK_COMPANION_PLACES", "cave\t1\tA cave\nwhen\t1\tb70\n"
                                                          "at\tEnemy_A\t1\t0\t1\t0\t0\t10,-20,100 30,40,101\n"
                                                          "at\tEnemy_A\t0\t1\t0\t1\t0\t5,6,102\n"
                                                          "at\tEnemy_B\t1\t0\t0\t0\t1\t7,8,103\n"
                                                          "at\tItem\t2\t0\t0\t0\t0\t1,2 3,4 500,600\n"
                                                          "at\tItem\t7\t0\t0\t0\t0\t1,2\n"
                                                          "at\tItem\t1\t0\t0\t0\t0\t1,2 3\n"
                                                          "at\tItem\t1\t0\t0\t0\t0\t\n"), note));
        assert(note.find("3 lines not read") != std::string::npos && note.find("7 places of 3 kinds") != std::string::npos);
        SaveParser::Save save;
        assert(Places::Of("Item", save).size() == 3 && Places::Of("Nothing", save).empty() && Places::Of("Enemy_B", save).empty());
        const std::vector<Places::Cluster> together = Places::Together(Places::Of("Item", save), 50.0f);
        assert(together.size() == 2 && together[0].count == 2 && together[1].count == 1 && together[1].at.x == 500.0f);
        assert(Places::Together({}, 10.0f).empty());

        // Those of the ranks of the first test: one becomes the next rank, one keeps its own
        save.ids = {101};
        std::map<std::string, Level::Whereabouts> found = Level::Find(save, 0.0f);
        assert(found["Enemy_A"].there.size() == 2 && found["Enemy_A"].defeated == 1 && found["Enemy_A"].there[1].cave == 1);
        assert(Places::CaveName(1) == "A cave" && Places::CaveName(9).empty());
        assert(found["Enemy_B"].there.empty() && found["Enemy_B"].absent == 1 && found["Enemy_C"].from == 17.0f);
        save.ids = {102};
        save.flags[70] = 1;
        found = Level::Find(save, 9.0f);
        assert(found["Enemy_A"].there.empty() && found["Enemy_A"].gone == 1 && found["Enemy_B"].there.size() == 3 && found["Enemy_B"].from == 0.0f);
    }

    void TestMaterials()
    {
        std::string note;
        assert(Materials::Parse(File("TOTK_COMPANION_MATERIALS", "material\tItem\tStone\t5\nwild\tItem\t100\t\nenemy\tEnemy_A\t30\tRed\n"
                                                                "shop\t1\t10\t20\t8\t0\t1\tA town\nshop\t9\t10\t20\t8\t0\t1\tNowhere\n"
                                                                "material\tItem\tTwice\t5\n"), note));
        assert(note.find("2 lines not read") != std::string::npos && Materials::Find("Item") == 0 && Materials::Find("Other") == -1);
        const Materials::Material& stone = Materials::All()[0];
        assert(stone.sources.size() == 2 && stone.sources[1].chance == 30 && stone.shops.size() == 1 && stone.shops[0].later);
        Materials::Need need;
        need.own = 5;
        need.rest = 10;
        need.have = 3;
        assert(need.Goal() == 5 && need.Free() == 0);
        need.have = 20;
        assert(need.Goal() == 15 && need.Free() == 5);
    }

    // The files made from the game, with a finished save
    void TestReal(const std::string& folder, const std::string& path)
    {
        std::string note, error;
        SaveParser::Save save;
        const std::vector<uint8_t> data = ReadAll(path);
        assert(SaveParser::Parse(data.data(), data.size(), save, error));
        const bool places = Places::Load(folder + "/places.txt", note);
        std::printf("places.txt: %s\n", note.c_str());
        assert(places && note.find("not read") == std::string::npos);
        assert(Level::Load(folder + "/level.txt", note) && note.find("not read") == std::string::npos);
        assert(Materials::Load(folder + "/materials.txt", note) && note.find("not read") == std::string::npos);
        std::printf("materials.txt: %s\n", note.c_str());
        assert(Armor::Load(folder + "/armor.txt", note));
        const Level::Now now = Level::Compute(save);
        const std::map<std::string, Level::Whereabouts> found = Level::Find(save, now.enemyLevel);
        std::printf("points %.0f of %.0f, %d kinds, enemy level %.2f, weapon level %.2f\n", now.points, now.mostPoints, now.kinds,
                    now.enemyLevel, now.weaponLevel);
        for (const std::vector<Level::Rank>& family : Level::Families())
            for (const Level::Rank& rank : family)
                assert(!rank.name.empty() && !rank.counts.empty());
        int nowhere = 0;
        for (const Level::Enemy& enemy : Level::Enemies())
            nowhere += found.count(enemy.actor) == 0;
        assert(nowhere == 0);
        // Every source has its places, or an enemy of a rank to come; and all the armor asks for is a material
        for (const Materials::Material& material : Materials::All())
            for (const Materials::Source& source : material.sources)
                assert(Places::FindKey(source.key) >= 0 || found.count(source.key) != 0);
        for (const Armor::Piece& piece : Armor::Pieces())
            for (const Armor::Level& level : piece.levels)
                for (const Armor::Need& need : level.needs)
                    if (Materials::Find(need.item) < 0)
                        std::printf("not a material: %s\n", need.item.c_str());
        const Materials::Plan plan = Materials::MakePlan(Armor::MakePlan(save), save);
        int own = 0, rest = 0;
        for (const Materials::Need& need : plan.needs)
        {
            own += need.have < need.own;
            rest += need.have < need.own + need.rest;
        }
        std::printf("materials short: %d for the armor carried, %d for all; %d upgrades left and %d later, %d and %d rupees\n", own, rest,
                    plan.upgrades, plan.upgradesLater, plan.ownRupees, plan.restRupees);
    }
}

int main(int argc, char** argv)
{
    TestLevel();
    TestPlaces();
    TestMaterials();
    for (int i = 2; i < argc; ++i)
        TestReal(argv[1], argv[i]);
    std::printf("Level tests passed.\n");
}
