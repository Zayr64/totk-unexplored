#include <cassert>
#include <cstdio>
#include <string>

#include "Cooking.h"
#include "Dishes.h"
#include "TestFile.h"

namespace
{
    std::string File(const std::string& lines)
    {
        int count = 1;
        for (const char c : lines)
            count += c == '\n';
        return "# TOTK_COMPANION_RECIPES 1\n" + lines + "END " + std::to_string(count) + "\n";
    }

    const char* const Lines = "system\t2\t160\t12\t300\tFail\t5\t10\t15\t20\t25\n"
                              "effect\tFast\tQuick\t30\t1\t3\t0.5\t1\n"
                              "effect\tLifeMaxUp\tHearty\t0\t4\t108\t1\t4\n"
                              "item\tBerry\tBerry\t2\tFast\t1\t0\t0\t0\t3\tCookFruit\n"
                              "item\tRoot\tRoot\t8\tLifeMaxUp\t12\t0\t0\t0\t10\tCookPlant\n"
                              "item\tApple\tApple\t2\t-\t0\t0\t0\t0\t2\tCookFruit\n"
                              "item\tSalt\tSalt\t0\t-\t0\t60\t4\t10\t4\tCookSpice\n"
                              "item\tTooth\tTooth\t0\t-\t0\t40\t0\t0\t5\tCookEnemy\n"
                              "item\tBug\tBug\t0\tFast\t2\t0\t0\t0\t3\tCookInsect\n"
                              "item\tRelic\tRelic\t0\t-\t0\t900\t0\t0\t1\tCookFruit\n"
                              "recipe\t0\tCake\t4\t0\tApple,Berry\tSalt\n"
                              "recipe\t0\tMix\t0\t0\t#CookFruit\t#CookFruit\n"
                              "recipe\t0\tItem_Cook_C_17\t0\t0\t#CookEnemy\t#CookInsect\n"
                              "recipe\t0\tFail\t0\t0\t#CookEnemy,#CookInsect\n"
                              "recipe\t0\tSalad\t0\t0\t#CookPlant\t#CookFruit\n"
                              "recipe\t1\tJam\t0\t0\t#CookFruit\n"
                              "dish\tCake\tCake\t1\tpot\t-\n"
                              "dish\tMix\tMix\t2\tpot\t-\n"
                              "dish\tSalad\tSalad\t3\tpot\t-\n"
                              "dish\tItem_Cook_C_17_Fast\tQuick Elixir\t4\telixir\tFast\n"
                              "dish\tBaked\tBaked Apple\t5\tfire\tApple\n";

    int I(const char* actor)
    {
        const int item = Cooking::FindItem(actor);
        assert(item >= 0);
        return item;
    }

    void TestRules()
    {
        std::string note;
        assert(Cooking::Parse(File(Lines), note) && note.find("not read") == std::string::npos);
        assert(Cooking::Effects().size() == 2 && Cooking::Items().size() == 7 && Cooking::Rules().size() == 6 && Cooking::Dishes().size() == 5);
        Cooking::Result r = Cooking::Cook({I("Berry"), I("Berry"), I("Berry"), I("Berry")});
        assert(r.actor == "Jam" && r.level == 2 && r.time == 4 * 30 + 4 * 30 && r.hearts == 16 && r.critical == 5);
        // A rule before another takes the pot, with its hearts; the spice counts once, however many there are
        r = Cooking::Cook({I("Berry"), I("Salt"), I("Salt")});
        assert(r.actor == "Cake" && r.hearts == 4 + 4 + 4 && r.time == 90 + 30 + 60 && r.level == 1 && r.critical == 20 && Cooking::NameOf(r) == "Quick Cake");
        // A monster part each time, and the elixir of an effect with a name of its own
        r = Cooking::Cook({I("Bug"), I("Tooth"), I("Tooth")});
        assert(r.actor == "Item_Cook_C_17" && r.time == 90 + 30 + 80 && Cooking::NameOf(r) == "Quick Elixir" && Cooking::PictureOf(r) == "Item_Cook_C_17_Fast");
        // Two effects cancel each other
        r = Cooking::Cook({I("Berry"), I("Root")});
        assert(r.actor == "Salad" && r.effect == -1 && r.time == 0 && r.hearts == 20 && Cooking::NameOf(r) == "Salad");
        // An effect without time
        r = Cooking::Cook({I("Root"), I("Root")});
        assert(r.failure); // no rule for a single plant
        r = Cooking::Cook({I("Root"), I("Root"), I("Apple")});
        assert(r.level == 24 && r.time == 0 && !Cooking::IsTimed(r.effect));
        // Each place of a rule needs an ingredient of its own
        assert(Cooking::Cook({I("Apple"), I("Tooth")}).failure && Cooking::Cook({I("Salt")}).failure && Cooking::Cook({}).failure);

        assert(!Cooking::Parse(File("dish\tCake\tCake\t1\tpot\t-\n"), note));
        assert(Cooking::Parse(File(std::string(Lines) + "recipe\t0\tCake\t0\t0\tNobody\nitem\tApple\tApple\t2\t-\t0\t0\t0\t0\t2\tCookFruit\ndish\tX\tX\t9\tfire\tNobody\nother\t1\n"), note));
        assert(note.find("4 lines not read") != std::string::npos && Cooking::Rules().size() == 6);
    }

    void TestSearch()
    {
        std::string note;
        assert(Cooking::Parse(File(Lines), note));
        Dishes::Stock stock(Cooking::Items().size(), 0);
        const int fast = Cooking::FindEffect("Fast");
        assert(!Dishes::ForEffect(stock, fast).best && !Dishes::Reaching(stock, -1, 4).dish && Dishes::NeverMade(stock, SaveParser::Save()).size() == 5);
        stock[I("Bug")] = 3;
        stock[I("Tooth")] = 1;
        stock[I("Relic")] = 9;
        Dishes::Best best = Dishes::ForEffect(stock, fast);
        assert(best.best && best.best.items.size() == 4 && best.best.result.level == 3 && best.best.result.time == 120 + 90 + 40);
        assert(best.cheapest.cost == best.best.cost);
        stock[I("Berry")] = 5;
        best = Dishes::ForEffect(stock, fast);
        assert(best.best.result.level == 3 && best.best.items.size() == 5 && best.cheapest.cost <= best.best.cost);
        for (const int item : best.best.items)
            assert(item != I("Relic"));
        stock[I("Apple")] = 5;
        Dishes::Target target = Dishes::Reaching(stock, -1, 8);
        assert(target.reached && target.dish.items.size() == 2 && target.dish.cost == 4 && target.dish.result.hearts == 8);
        target = Dishes::Reaching(stock, -1, 400);
        assert(!target.reached && target.dish.result.hearts == 20);

        // The cake needs salt; the elixir, the mix and the baked apple can be made; the salad needs a root
        SaveParser::Save save;
        std::vector<Dishes::ToMake> left = Dishes::NeverMade(stock, save);
        assert(left.size() == 5 && left[2].missing == 0 && left[3].missing == 1 && left[4].missing == 1);
        assert(Cooking::Dishes()[left[0].dish].actor == "Baked" && left[0].parts.size() == 1 && left[0].cost == 2);
        const Dishes::ToMake& cake = left[3];
        assert(Cooking::Dishes()[cake.dish].actor == "Cake" && cake.parts[0].have && cake.parts[0].item == I("Apple") && !cake.parts[1].have &&
               cake.parts[1].item == I("Salt") && cake.parts[1].tags == 0);
        assert(left[4].parts[0].tags == Cooking::Plant && left[4].parts[0].item == I("Root"));
        save.flags = {{1, 1}, {5, 1}};
        assert(Dishes::NeverMade(stock, save).size() == 3);
    }

    // The game's own: dishes seen in saves, and every one of the book with a way to be made
    void TestReal(const std::string& folder, const std::string& saveFile)
    {
        std::string note;
        assert(Cooking::Load(folder + "/recipes.txt", note) && note.find("not read") == std::string::npos);
        assert(Cooking::Effects().size() == 19 && Cooking::Rules().size() == 173 && Cooking::Dishes().size() == 228);
        struct Seen
        {
            std::vector<const char*> items;
            const char* dish;
            const char* effect;
            int hearts, level, time; // -1 hearts: all of them, whatever it adds up to
        };
        const std::vector<Seen> seen = {
            {{"Animal_Insect_M", "Item_Enemy_77"}, "Item_Cook_C_17", "LifeMaxUp", -1, 16, 0},
            {{"Item_PlantGet_Q", "Item_PlantGet_Q", "Item_Material_07", "Item_Material_01", "Item_Material_06"}, "Item_Cook_I_05", "ExStaminaMaxUp", 40, 4, 0},
            {{"Item_Material_03", "Item_FishGet_J", "Item_FishGet_J"}, "Item_Cook_G_02", "ResistCold", 24, 2, 360},
            {{"IceFruit", "IceFruit", "IceFruit", "IceFruit", "IceFruit"}, "Item_Cook_B_02", "AttackUpCold", 10, 1, 300},
            {{"Item_Fruit_J", "Item_Material_07", "Item_Material_05", "Item_Material_06"}, "Item_Cook_K_03", "DefenseUp", 16, 1, 270},
            {{"Item_Material_07", "Item_Material_01", "Item_Fruit_E", "Item_Material_06", "Item_Fruit_A"}, "Item_Cook_I_02", "AllSpeed", 16, 1, 310},
            {{"Animal_Insect_E", "Item_PlantGet_J", "Item_PlantGet_J", "Item_PlantGet_J", "Item_Enemy_40"}, "Item_Cook_C_17", "QuietnessUp", 24, 3, 550},
            {{"Animal_Insect_F"}, "Item_Cook_C_16", "-", 28, 0, 0},
            {{"Item_Material_10", "Item_Meat_01", "Item_Material_03", "Item_Ore_H"}, "Item_Cook_S_02", "-", 24, 0, 0},
            {{"Item_Material_10", "Item_Material_07"}, "Item_Cook_R_09", "-", 16, 0, 0},
            {{"Item_Material_10", "Item_Material_05"}, "Item_Cook_K_09", "-", 12, 0, 0},
            {{"Item_Material_11", "Item_Material_07", "Item_Material_05", "Item_Material_06"}, "Item_Cook_S_07", "MiasmaGuard", 12, 1, 370},
            {{"Item_PlantGet_S", "BeeHome"}, "Item_Cook_A_14", "StaminaRecover", 20, 4, 0},
            {{"Item_Material_03", "Item_Material_03", "Item_Mushroom_A"}, "Item_Cook_G_04", "StaminaRecover", 20, 1, 0},
            {{"Item_Ore_H", "Item_Material_05", "Item_PlantGet_Q"}, "Item_Cook_F_03", "ExStaminaMaxUp", 20, 2, 0},
            {{"Item_Meat_07", "Item_FishGet_J"}, "Item_Cook_B_18", "ResistCold", 20, 1, 180},
            {{"Item_Meat_11", "Item_FishGet_F"}, "Item_Cook_B_19", "AttackUp", 32, 1, 80},
            {{"Animal_Insect_G", "Item_Enemy_07", "Item_Enemy_77", "Item_Enemy_77"}, "Item_Cook_C_17", "AttackUp", 0, 1, 300},
            {{"Item_Meat_02", "Item_FishGet_X"}, "Item_Cook_B_18", "QuietnessUp", 20, 1, 150},
            {{"Item_Meat_12", "Item_Material_03", "Item_Material_02"}, "Item_Cook_J_08", "-", 32, 0, 0},
            {{"Item_Ore_H", "Item_Material_04", "Item_Material_06", "Item_PlantGet_A"}, "Item_Cook_N_03", "-", 16, 0, 0},
            {{"Item_MushroomGet_K", "Item_Material_10", "Item_Material_04", "Item_Ore_H"}, "Item_Cook_R_01", "LightEmission", 20, 1, 350},
            {{"Item_Fruit_A", "BeeHome"}, "Item_Cook_I_08", "StaminaRecover", 20, 2, 0},
            {{"Item_Material_03", "Item_FishGet_A", "Item_FishGet_A"}, "Item_Cook_G_02", "-", 24, 0, 0},
            {{"Item_Material_03", "Item_Meat_01", "ElectricalFruit", "ElectricalFruit"}, "Item_Cook_G_15", "AttackUpThunderstorm", 20, 1, 210},
            {{"Animal_Insect_T", "Animal_Insect_T", "Animal_Insect_T", "Item_Enemy_40"}, "Item_Cook_C_17", "ResistCold", 0, 2, 520},
            {{"Item_Ore_H", "Item_Mushroom_E", "Item_Fruit_I", "Item_Mushroom_A", "Item_Mushroom_P"}, "Item_Cook_D_01", "-", 14, 0, 0},
            {{"Item_Mushroom_P", "Item_Fruit_A", "Item_Fruit_G", "ElectricalFruit", "Item_Fruit_B"}, "Item_Cook_B_12", "AttackUpThunderstorm", 20, 1, 180},
            {{"Item_Ore_H", "Item_Meat_01", "Item_Fruit_I", "Item_PlantGet_Q", "Item_Fruit_M"}, "Item_Cook_Q_03", "-", 36, 0, 0},
            {{"Item_PlantGet_A", "Item_Mushroom_E", "Item_Mushroom_E", "Item_Mushroom_E"}, "Item_Cook_A_02", "-", 20, 0, 0},
            {{"Item_Material_03", "Item_Material_03", "Item_Mushroom_C"}, "Item_Cook_G_04", "ResistCold", 20, 1, 240},
            {{"Item_FishGet_I"}, "Item_Cook_B_05", "LifeMaxUp", -1, 16, 0},
            {{"Item_Mushroom_F"}, "Item_Cook_A_01", "LifeMaxUp", -1, 4, 0},
            {{"Item_Material_03", "Item_FishGet_C", "Item_FishGet_C"}, "Item_Cook_G_02", "ResistHot", 24, 2, 360},
            {{"Item_Material_03", "Item_Meat_01", "FireFruit", "FireFruit"}, "Item_Cook_G_15", "AttackUpHot", 20, 1, 210},
            {{"Item_Material_03", "Item_Material_06", "Item_Ore_H", "Item_FishGet_I"}, "Item_Cook_G_14", "LifeMaxUp", -1, 16, 0},
            {{"BeeHome", "Item_Meat_01"}, "Item_Cook_A_12", "StaminaRecover", 24, 2, 0},
            {{"Item_PlantGet_S", "Item_PlantGet_S", "Item_PlantGet_S"}, "Item_Cook_Q_06", "StaminaRecover", 12, 4, 0},
        };
        for (const Seen& of : seen)
        {
            std::vector<int> items;
            for (const char* actor : of.items)
                items.push_back(I(actor));
            const Cooking::Result r = Cooking::Cook(items);
            assert(r.actor == of.dish && r.effect == Cooking::FindEffect(of.effect) && (of.hearts < 0 || r.hearts == of.hearts) && r.level == of.level && r.time == of.time);
        }
        const Dishes::Stock plenty(Cooking::Items().size(), 5);
        SaveParser::Save save;
        const std::vector<Dishes::ToMake> all = Dishes::NeverMade(plenty, save);
        assert(all.size() == 228 && all.back().missing == 0);
        const std::vector<Dishes::ToMake> none = Dishes::NeverMade(Dishes::Stock(plenty.size(), 0), save);
        assert(none.size() == 228 && none.front().missing > 0);
        for (size_t e = 0; e < Cooking::Effects().size(); ++e)
        {
            const Dishes::Best best = Dishes::ForEffect(plenty, static_cast<int>(e));
            assert(best.best && best.cheapest && best.cheapest.cost <= best.best.cost && best.best.result.level == best.cheapest.result.level);
            assert(best.best.result.effect == static_cast<int>(e));
        }
        const std::vector<uint8_t> data = ReadAll(saveFile);
        std::string error;
        assert(SaveParser::Parse(data.data(), data.size(), save, error));
        assert(Dishes::NeverMade(plenty, save).empty()); // a finished save
        std::printf("%d dishes seen in saves\n", static_cast<int>(seen.size()));
    }
}

int main(int argc, char** argv)
{
    TestRules();
    TestSearch();
    if (argc > 2)
        TestReal(argv[1], argv[2]);
    std::puts("cooking ok");
}
