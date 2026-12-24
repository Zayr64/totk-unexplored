// Host fake of source/CheatService.c: a "running game" whose memory is made from a save file.
//
//   HOSTVIEW_LIVE_SAVE     progress.sav with the state the running game should have (unset: no game)
//   HOSTVIEW_LIVE_THEN     another progress.sav: what the game has from the second time it is read on
//   HOSTVIEW_LIVE_LINK     "x,height,z" of Link (unset: he does not exist yet)
//   HOSTVIEW_LIVE_MAP      the name of the map he is on (MainField without it; Dungeon000 to Dungeon151: a shrine)
//   HOSTVIEW_LIVE_TITLE    1: at the title screen, no save open yet
//   HOSTVIEW_LIVE_BREAK    1: the memory is not laid out as expected; 2: from the second time it is read on
//   HOSTVIEW_LIVE_VERSION  1: another version of the game
//   HOSTVIEW_LIVE_OTHER    1: another game
#include "CheatService.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "FakeTotk.h"
#include "LiveGameData.h"

namespace
{
    bool EnvOn(const char* name)
    {
        const char* value = getenv(name);
        return value && value[0] == '1';
    }

    int s_Opened = 0;

    FakeTotk* Game()
    {
        static FakeTotk* s_Games[2] = {nullptr, nullptr};
        const int time = s_Opened > 1 ? 1 : 0;
        FakeTotk*& s_Game = s_Games[time];
        const char* path = getenv("HOSTVIEW_LIVE_SAVE");
        const char* const then = getenv("HOSTVIEW_LIVE_THEN");
        if (time == 1 && then)
            path = then;
        if (s_Game || !path)
            return s_Game;
        std::ifstream file(path, std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        s_Game = new FakeTotk();
        if (!s_Game->Build(bytes, 129000)) // the game has 130,375 ids
        {
            fprintf(stderr, "hostview: cannot read %s\n", path);
            exit(2);
        }
        float x = 0, height = 0, z = 0;
        const char* link = getenv("HOSTVIEW_LIVE_LINK");
        const char* map = getenv("HOSTVIEW_LIVE_MAP");
        if (link && sscanf(link, "%f,%f,%f", &x, &height, &z) == 3)
            s_Game->SetLink(x, height, z, map ? map : "MainField");
        if (EnvOn("HOSTVIEW_LIVE_TITLE"))
            s_Game->Put<uint32_t>(s_Game->Record(LiveGameData::UInt, SaveParser::PlaytimeHash) + 0x1C, 0);
        const char* const broken = getenv("HOSTVIEW_LIVE_BREAK");
        if (broken && (broken[0] == '1' || (broken[0] == '2' && time == 1)))
            s_Game->Put<uint64_t>(FakeTotk::Main + 0x4721B98, s_Game->manager + 0x60);
        return s_Game;
    }
}

extern "C" bool cheatServiceExists(void) { return true; }
extern "C" bool cheatServiceApplicationRunning(void) { return Game() != nullptr; }
extern "C" uint64_t cheatServiceRunningTitle(void) { return EnvOn("HOSTVIEW_LIVE_OTHER") ? 0x01007EF00011E000ULL : 0x0100F2C0115B6000ULL; }
extern "C" uint32_t cheatServiceOpen(void)
{
    ++s_Opened;
    return 0;
}
extern "C" void cheatServiceClose(void) {}
extern "C" uint32_t cheatServiceAttach(void) { return 0; }

extern "C" uint32_t cheatServiceGetMetadata(CheatServiceMetadata* out)
{
    if (!Game())
        return 1;
    std::memset(out, 0, sizeof(*out));
    out->title_id = cheatServiceRunningTitle();
    out->main_nso.base = FakeTotk::Main;
    std::memcpy(out->main_nso_build_id, LiveGameData::Layout::BuildId, 8);
    if (EnvOn("HOSTVIEW_LIVE_VERSION"))
        out->main_nso_build_id[0] ^= 0xFF;
    return 0;
}

extern "C" uint32_t cheatServiceRead(uint64_t address, void* buffer, size_t size)
{
    return Game() && Game()->Read(address, buffer, size) ? 0 : 1;
}
