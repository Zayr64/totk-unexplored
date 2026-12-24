#include "GameMemory.h"

#include <cstdio>
#include <cstring>

#include <switch.h>

#include "CheatService.h"
#include "Log.h"

namespace
{
    constexpr uint64_t TotkTitleId = 0x0100F2C0115B6000ULL;

    uint64_t s_MainBase = 0;

    class CheatServiceReader : public LiveGameData::Memory
    {
    public:
        bool Read(uint64_t address, void* out, size_t size) override
        {
            return cheatServiceRead(address, out, size) == 0;
        }
    };

    CheatServiceReader s_Reader;
}

GameMemory::Status GameMemory::Open(std::string& message)
{
    s_MainBase = 0;

    // Started from a game's title or a forwarder, this app is the application itself: no game can be running.
    const AppletType appletType = appletGetAppletType();
    if (appletType == AppletType_Application || appletType == AppletType_SystemApplication)
    {
        message = "no game is running";
        return Status::NotAvailable;
    }
    if (!cheatServiceExists())
    {
        message = "Atmosphere's cheat service (dmnt) is not running";
        return Status::NotAvailable;
    }
    if (!cheatServiceApplicationRunning())
    {
        message = "no game is running";
        return Status::NoGame;
    }
    // Any other game is left alone. 0: the console did not say; what the cheat service tells of the game decides then.
    const uint64_t title = cheatServiceRunningTitle();
    if (title != 0 && title != TotkTitleId)
    {
        message = "the running game is not Tears of the Kingdom";
        return Status::OtherGame;
    }
    if (cheatServiceOpen() != 0)
    {
        message = "could not open Atmosphere's cheat service";
        return Status::Failed;
    }

    cheatServiceAttach(); // fails when already attached; the metadata tells whether it worked
    CheatServiceMetadata metadata;
    std::memset(&metadata, 0, sizeof(metadata));
    if (cheatServiceGetMetadata(&metadata) != 0)
    {
        cheatServiceClose();
        message = "could not attach to the game";
        return Status::Failed;
    }
    if (metadata.title_id != TotkTitleId)
    {
        cheatServiceClose();
        message = "the running game is not Tears of the Kingdom";
        return Status::OtherGame;
    }
    if (std::memcmp(metadata.main_nso_build_id, LiveGameData::Layout::BuildId, sizeof(LiveGameData::Layout::BuildId)) != 0)
    {
        char build[17];
        std::snprintf(build, sizeof(build), "%02X%02X%02X%02X%02X%02X%02X%02X",
                      metadata.main_nso_build_id[0], metadata.main_nso_build_id[1], metadata.main_nso_build_id[2],
                      metadata.main_nso_build_id[3], metadata.main_nso_build_id[4], metadata.main_nso_build_id[5],
                      metadata.main_nso_build_id[6], metadata.main_nso_build_id[7]);
        cheatServiceClose();
        Log("LIVE: the game is build " + std::string(build));
        message = "only version 1.2.1 can be read";
        return Status::OtherVersion;
    }

    s_MainBase = metadata.main_nso.base;
    message.clear();
    return Status::Ready;
}

void GameMemory::Close()
{
    cheatServiceClose();
    s_MainBase = 0;
}

uint64_t GameMemory::MainBase()
{
    return s_MainBase;
}

LiveGameData::Memory& GameMemory::Reader()
{
    return s_Reader;
}
