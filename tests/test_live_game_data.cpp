// The reader of the running game against a fake one made from a save: what it reads is what the file has.
//   test_live_game_data [save] [only]   with "only": any save, also one with nothing yet; just that comparison
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>

#include "FakeTotk.h"
#include "SaveParser.h"

namespace
{
    // What a broken game must do: say why, and leave the save as it was
    void Fails(FakeTotk game, const std::function<void(FakeTotk&)>& breakIt, const std::string& why)
    {
        breakIt(game);
        SaveParser::Save save;
        save.rupees = 77;
        LiveGameData::Report report;
        const bool read = LiveGameData::Read(game, FakeTotk::Main, save, report);
        if (read || report.error.find(why) == std::string::npos)
            std::printf("expected \"%s\", got \"%s\"\n", why.c_str(), read ? "a save" : report.error.c_str());
        assert(!read && !report.ok && report.error.find(why) != std::string::npos);
        assert(save.rupees == 77 && save.flags.empty());
        assert(report.details.find("FAILED: ") != std::string::npos);
    }
}

int main(int argumentCount, char** arguments)
{
    const char* const path = argumentCount > 1 ? arguments[1] : "tests/100.sav";
    const bool only = argumentCount > 2;
    std::ifstream input(path, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    SaveParser::Save file;
    std::string error;
    assert(SaveParser::Parse(bytes.data(), bytes.size(), file, error));

    FakeTotk game;
    assert(game.Build(bytes, 5000));
    game.SetLink(1200.0f, 250.0f, -900.0f, "MainField");

    SaveParser::Save live;
    LiveGameData::Report report;
    const bool read = LiveGameData::Read(game, FakeTotk::Main, live, report);
    if (!read)
        std::printf("%s", report.details.c_str());
    assert(read && report.ok && report.error.empty());

    // Every flag with a value of its own, as the file has it; the only one more is the one the game never saves
    size_t shared = 0;
    for (const auto& flag : live.flags)
    {
        const auto saved = file.flags.find(flag.first);
        if (flag.first == 0x12345678)
            assert(saved == file.flags.end() && flag.second == 1);
        else
        {
            assert(saved != file.flags.end());
            assert(flag.second == saved->second);
            ++shared;
        }
    }
    assert(shared + 1 == live.flags.size());
    assert(static_cast<size_t>(report.records[LiveGameData::Bool] + report.records[LiveGameData::Int] + report.records[LiveGameData::Float] +
                               report.records[LiveGameData::Enum] + report.records[LiveGameData::UInt]) == live.flags.size());
    assert(live.ids == file.ids && (only || !live.ids.empty()));
    assert(live.materials == file.materials && (only || !live.materials.empty()));
    assert(live.armor == file.armor && (only || !live.armor.empty()));
    assert(live.lists == file.lists && live.lists.size() == 2);
    assert(live.rupees == file.rupees && live.playtime == file.playtime);
    assert(live.hasPosition && live.position[0] == 1200.0f && live.position[1] == 250.0f && live.position[2] == -900.0f);
    assert(live.map == "MainField" && report.ids == static_cast<int>(live.ids.size()) + 5000);
    std::printf("%zu flags, %zu ids, %zu materials, %zu pieces of armor\n", live.flags.size(), live.ids.size(), live.materials.size(), live.armor.size());
    if (only)
        return 0;

    // What changed since the save is read as it is now
    {
        FakeTotk later = game;
        later.Put<int32_t>(later.Record(LiveGameData::Int, SaveParser::RupeesHash) + 0x1C, 4321);
        later.Put<uint8_t>(later.firstId + 12, 1);
        const uint64_t counts = later.Record(LiveGameData::IntArray, SaveParser::MaterialCountsHash);
        const uint64_t list = later.Peek<uint64_t>(counts + 0x28);
        later.Put<int32_t>(list, later.Peek<int32_t>(list) + 5);
        SaveParser::Save now;
        assert(LiveGameData::Read(later, FakeTotk::Main, now, report));
        assert(now.rupees == 4321 && now.Value(SaveParser::RupeesHash) == 4321 && now.armor == file.armor && now.lists == file.lists);
        int other = 0;
        for (const auto& material : now.materials)
            other += material.second - file.materials.at(material.first);
        assert(other == 5);
    }
    // In a shrine: the name two of the three copies have
    {
        FakeTotk shrine = game;
        shrine.SetLink(32.0f, 10.0f, 7.0f, "Dungeon001");
        SaveParser::Save now;
        assert(LiveGameData::Read(shrine, FakeTotk::Main, now, report) && now.hasPosition && now.map == "Dungeon001" && now.position[0] == 32.0f);
        for (int copy = 0; copy < 3; ++copy)
        {
            FakeTotk one = shrine;
            one.SetShrineName(copy, "Dungeon099");
            assert(LiveGameData::Read(one, FakeTotk::Main, now, report) && now.map == "Dungeon001");
        }
        shrine.SetShrineName(0, "Dungeon099");
        shrine.SetShrineName(1, "");
        assert(LiveGameData::Read(shrine, FakeTotk::Main, now, report) && now.map.empty() && !now.hasPosition);
        shrine.SetShrineName(0, "");
        assert(LiveGameData::Read(shrine, FakeTotk::Main, now, report) && now.map.empty() && !now.hasPosition);
        shrine.SetShrineName(0, "x");
        shrine.SetShrineName(1, "x"); // not a shrine's
        assert(LiveGameData::Read(shrine, FakeTotk::Main, now, report) && now.map.empty() && !now.hasPosition);
    }
    // A new game that has not saved yet: Link is somewhere
    {
        FakeTotk fresh = game;
        fresh.SetTitle();
        fresh.SetLink(400.0f, 1500.0f, 1300.0f, "MainField");
        SaveParser::Save now;
        assert(LiveGameData::Read(fresh, FakeTotk::Main, now, report) && now.hasPosition && now.playtime == 2);
        assert(report.place == "map \"MainField\", Link there, saved at 0.21, 0.13, height -0.04, " + std::to_string(file.ids.size()) + " ids done");
    }
    // Without Link (the game loading): the rest is read all the same
    {
        FakeTotk loading;
        assert(loading.Build(bytes, 0));
        SaveParser::Save now;
        assert(LiveGameData::Read(loading, FakeTotk::Main, now, report));
        assert(now.map.empty() && !now.hasPosition && now.ids == file.ids);
        // Out of the world: not a place
        loading.SetLink(9000.0f, 0.0f, 0.0f, "MainField");
        assert(LiveGameData::Read(loading, FakeTotk::Main, now, report) && now.map == "MainField" && !now.hasPosition);
    }

    using LiveGameData::Bool;
    using LiveGameData::Int;
    Fails(game, [](FakeTotk& g) { g.Unmap(FakeTotk::Main + 0x4721B98); }, "could not be read");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(FakeTotk::Main + 0x4721B98, 0); }, "still starting");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(FakeTotk::Main + 0x4721B98, 0x1234); }, "not where it should be");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(FakeTotk::Main + 0x4721B98, g.manager + 0x60); }, "Bool"); // another version's
    Fails(game, [](FakeTotk& g) { g.Put<uint32_t>(g.Block(Bool) + 8, 0); }, "type Bool are not where");
    Fails(game, [](FakeTotk& g) { g.Put<uint32_t>(g.Block(Bool) + 8, 0xFFFFFFFF); }, "type Bool are not where");
    Fails(game, [](FakeTotk& g) { g.Put<uint32_t>(g.Block(Int) + 0x24, 3); }, "type Int are not where");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(g.Block(Int) + 0x18, g.Block(Bool)); }, "names of the flags of type Int");
    Fails(game, [](FakeTotk& g) { g.Put<uint32_t>(g.Block(Int) + 8, g.Peek<uint32_t>(g.Block(Int) + 8) - 1); }, "names of the flags of type Int");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(g.Record(Int, SaveParser::RupeesHash), 5); }, "a record of Int is not one");
    Fails(game, [](FakeTotk& g) { g.Unmap(g.Record(Int, SaveParser::RupeesHash)); }, "could not be read");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(g.firstId + 16, 0); }, "not in order");
    Fails(game, [](FakeTotk& g) { g.Put<uint32_t>(g.manager + 0xC58, 0); }, "list of ids is not one");
    Fails(game, [](FakeTotk& g) { g.Unmap(g.firstId + 0x3000); }, "list of ids could not be read");
    const uint64_t names = game.Record(LiveGameData::String64Array, SaveParser::MaterialNamesHash);
    Fails(game, [names](FakeTotk& g) { g.Put<uint32_t>(names + 0x70, 0x7FFFFFFF); }, "a list of texts has");
    Fails(game, [names](FakeTotk& g) { g.Put<uint64_t>(names + 0x78, g.Peek<uint64_t>(names + 0x78) + 8); }, "a text of a list is not one");
    const uint64_t counts = game.Record(LiveGameData::IntArray, SaveParser::MaterialCountsHash);
    Fails(game, [counts](FakeTotk& g) { g.Put<uint64_t>(counts + 0x28, 0x10); }, "a list of numbers could not be read");
    const uint64_t bits = game.Record(LiveGameData::BoolArray, SaveParser::Lists[0]);
    Fails(game, [bits](FakeTotk& g) { g.Put<uint32_t>(bits + 0x20, 33); }, "a list of flags could not be read");
    Fails(game, [](FakeTotk& g) { g.SetTitle(); }, "no save open");
    Fails(game, [](FakeTotk& g) { g.SetTitle(); g.SetSaved(0.0f, 0.0f, 0.0f); }, "no save open");
    Fails(game, [](FakeTotk& g) { g.SetTitle(); g.SetSaved(-9.9f, 9.9f, -9.9f); }, "no save open");
    // Nothing done and no map: no save either, wherever that Link is
    FakeTotk nothing = game;
    for (int i = 0; i < nothing.Peek<int32_t>(nothing.manager + 0xC58); ++i)
        nothing.Put<uint8_t>(nothing.firstId + i * 16 + 12, 0);
    Fails(nothing, [](FakeTotk& g) { g.SetTitle(); g.SetSaved(500.0f, 0.0f, 0.0f); }, "no save open");
    Fails(game, [](FakeTotk& g) { g.Put<uint64_t>(g.Record(LiveGameData::Vector3, SaveParser::SavePositionHash), 5); }, "type Vector3 was not found");

    std::printf("Live game data tests passed.\n");
    return 0;
}
