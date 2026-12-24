#include "SavefileIO.h"

#include <cerrno>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <map>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

#include "Accounts.h"
#include "App.h"
#include "Data.h"
#include "GameMemory.h"
#include "LiveGameData.h"
#include "Log.h"
#include "ObjectState.h"

SavefileIO::SaveState SavefileIO::CurrentState;

namespace
{
    constexpr u64 TitleId = 0x0100F2C0115B6000ULL;
    constexpr int SlotCount = 6; // slot_00 to slot_05, by the game's own saves and by hand alike

    bool saveMounted = false;

    // When a file was last written (POSIX time), 0 when unknown.
    uint32_t FileTime(const std::string& path)
    {
        struct stat info;
        if (stat(path.c_str(), &info) != 0 || info.st_mtime <= 0)
            return 0;
        return static_cast<uint32_t>(info.st_mtime);
    }

    std::vector<uint8_t> ReadFile(const std::string& path)
    {
        std::vector<uint8_t> bytes;
        FILE* file = fopen(path.c_str(), "rb");
        if (file == nullptr)
            return bytes;
        if (fseek(file, 0, SEEK_END) == 0)
        {
            const long size = ftell(file);
            rewind(file);
            if (size > 0)
                bytes.resize(static_cast<size_t>(size));
        }
        const bool whole = !bytes.empty() && fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
        fclose(file);
        if (!whole)
            bytes.clear();
        return bytes;
    }

    // The slots of the console's save ("save:/") or of its copies on the SD card.
    class Slots
    {
    public:
        explicit Slots(const std::string& folder) : m_Folder(folder) {}

        std::string Folder(int slot) const { return m_Folder + "slot_0" + std::to_string(slot); }

        // The save of a slot, nullptr when it is not one. Read once.
        const SaveParser::Save* Read(int slot)
        {
            const auto read = m_Saves.find(slot);
            if (read != m_Saves.end())
                return read->second.playtime != 0 ? &read->second : nullptr;
            SaveParser::Save& save = m_Saves[slot];
            const std::string path = Folder(slot) + "/progress.sav";
            if (access(path.c_str(), R_OK) != 0)
                return nullptr;
            const std::vector<uint8_t> bytes = ReadFile(path);
            SaveParser::Save parsed;
            std::string error = "could not read it";
            int without = 0;
            bool valid = !bytes.empty() && SaveParser::Parse(bytes.data(), bytes.size(), parsed, error);
            if (valid && !ObjectState::IsWhole(Data::Objects(), parsed, without))
            {
                valid = false;
                error = "flags of shrines, lightroots or Koroks missing (" + std::to_string(parsed.flags.size()) + " flags)";
            }
            if (!valid)
            {
                m_Unreadable = true;
                Log("Slot " + std::to_string(slot) + ": progress.sav left out: " + error);
                return nullptr;
            }
            if (without > 0)
                Log("Slot " + std::to_string(slot) + ": objects this save says nothing of:", without);
            save = std::move(parsed);
            return &save;
        }

        // The slot saved last, -1 for none, and when.
        int MostRecent(uint32_t& saveTime)
        {
            std::vector<SaveLoadDecision::SlotCandidate> slots;
            for (int i = 0; i < SlotCount; i++)
            {
                SaveLoadDecision::SlotCandidate slot;
                slot.slot = i;
                const std::vector<uint8_t> caption = ReadFile(Folder(i) + "/caption.sav");
                slot.timestamp = SaveParser::CaptionTime(caption.data(), caption.size());
                if (slot.timestamp == 0 && !caption.empty())
                    Log("Slot " + std::to_string(i) + ": no date in its caption.sav, bytes:", static_cast<int>(caption.size()));
                slots.push_back(slot);
            }
            SaveLoadDecision::SlotRule rule = SaveLoadDecision::SlotRule::None;
            const int mostRecent = SaveLoadDecision::PickMostRecentSlot(slots, [this](int slot)
            {
                const SaveParser::Save* save = Read(slot);
                return save != nullptr ? save->playtime : 0u;
            }, &rule);
            // Each slot and the rule, so that a log tells why this one
            for (const SaveLoadDecision::SlotCandidate& slot : slots)
            {
                std::string line = "Slot " + std::to_string(slot.slot) + ": ";
                if (slot.timestamp != 0)
                {
                    char saved[32] = "?";
                    const time_t t = static_cast<time_t>(slot.timestamp);
                    struct tm parts;
                    if (gmtime_r(&t, &parts))
                        strftime(saved, sizeof(saved), "%Y-%m-%d %H:%M", &parts);
                    line += std::string("saved ") + saved;
                }
                else if (access((Folder(slot.slot) + "/progress.sav").c_str(), R_OK) == 0)
                    line += "no date";
                else
                    continue; // no save there
                if (slot.read)
                    line += slot.playtime == 0 ? ", not a save"
                          : ", playtime " + std::to_string(slot.playtime / 3600) + " h " +
                                std::to_string(slot.playtime / 60 % 60) + " min";
                Log(line);
                if (slot.slot == mostRecent)
                    saveTime = slot.timestamp;
            }
            for (const SaveLoadDecision::SlotCandidate& slot : slots)
                m_NewerUnread = m_NewerUnread || (slot.read && slot.playtime == 0 && slot.timestamp > saveTime &&
                                                  access((Folder(slot.slot) + "/progress.sav").c_str(), R_OK) == 0);
            if (mostRecent < 0)
                Log("No save in " + m_Folder);
            else
                Log(std::string("Most recent save slot, by ") +
                        (rule == SaveLoadDecision::SlotRule::ByDate ? "date:" : "playtime:"), mostRecent);
            return mostRecent;
        }

        // A slot has the file of a save, but not one that could be read.
        bool Unreadable() const { return m_Unreadable; }
        // ... and it is newer than the most recent one that could.
        bool NewerUnread() const { return m_NewerUnread; }

    private:
        std::string m_Folder;
        std::map<int, SaveParser::Save> m_Saves; // an empty one for a slot without a save
        bool m_Unreadable = false;
        bool m_NewerUnread = false;
    };

    // Shows this save: what it says of each object, and where Link is. `from` is for the log.
    void Show(const SaveParser::Save& save, SavefileIO::SaveState& candidate, const std::string& from)
    {
        const std::vector<Data::Object>& objects = Data::Objects();
        candidate.found.resize(objects.size());
        int found = 0, total = 0;
        for (size_t i = 0; i < objects.size(); ++i)
        {
            candidate.found[i] = ObjectState::IsFound(objects[i], save);
            if (objects[i].type == Data::ObjectType::ActiveQuest)
                continue; // nothing to find
            found += candidate.found[i];
            ++total;
        }
        candidate.save = std::make_shared<SaveParser::Save>(save);
        candidate.loadedSavefile = true;
        Data::Point link;
        candidate.hasPlayerPosition = ObjectState::LinkPlace(objects, save, link, candidate.playerLayer);
        candidate.playerX = link.x;
        candidate.playerZ = link.z;
        Log("Found in the " + from + ": " + std::to_string(found) + " of " + std::to_string(total));
        char position[96] = "none";
        if (save.hasPosition)
            snprintf(position, sizeof(position), "%.0f, %.0f, height %.0f, map \"%s\"", save.position[0], save.position[2], save.position[1], save.map.c_str());
        Log("Link in the " + from + ":", position);
    }

    // Reads the most recent of these saves into `candidate`.
    bool LoadMostRecent(Slots& slots, SavefileIO::SaveState& candidate)
    {
        uint32_t saveTime = 0;
        const int slot = slots.MostRecent(saveTime);
        const SaveParser::Save* save = slot >= 0 ? slots.Read(slot) : nullptr;
        if (save == nullptr)
            return false;
        auto path = std::make_shared<HeroPath::Path>();
        const std::vector<uint8_t> footprint = ReadFile(slots.Folder(slot) + "/footprint.sav");
        std::string error = "not there";
        if (!footprint.empty() && HeroPath::Read(footprint.data(), footprint.size(), *path, error))
            Log("Hero's Path: " + std::to_string(path->points) + " points in " + std::to_string(path->segments.size()) + " stretches");
        else
            Log("Hero's Path: footprint.sav: " + error);
        candidate.path = path;
        candidate.loadedSlot = slot;
        candidate.saveTime = saveTime;
        candidate.newerUnread = slots.NewerUnread();
        Show(*save, candidate, "save");
        return true;
    }

    // Reads the running game into `candidate`, over what its copy says. False, and why in candidate.liveMessage, when it
    // cannot be read.
    bool LoadLive(SavefileIO::SaveState& candidate)
    {
        std::string& why = candidate.liveMessage;
        if (GameMemory::Open(why) != GameMemory::Status::Ready)
        {
            Log("LIVE: " + why);
            return false;
        }
        SaveParser::Save save;
        LiveGameData::Report report;
        const bool read = LiveGameData::Read(GameMemory::Reader(), GameMemory::MainBase(), save, report);
        GameMemory::Close();
        int without = 0;
        if (!read)
        {
            why = report.error;
            std::istringstream details(report.details);
            for (std::string line; std::getline(details, line);)
                Log("LIVE: " + line);
        }
        else if (!ObjectState::IsWhole(Data::Objects(), save, without))
            why = "flags of shrines, lightroots or Koroks are missing";
        else
            why.clear();
        if (!why.empty())
        {
            Log("LIVE: not used: " + why);
            return false;
        }
        Log("LIVE: read " + std::to_string(save.flags.size()) + " flags and " + std::to_string(report.ids) + " ids, seconds played " +
            std::to_string(save.playtime));
        Log("LIVE: " + report.place);
        if (without > 0)
            Log("LIVE: objects the game says nothing of:", without);
        if (!save.hasPosition && candidate.loadedSlot >= 0)
        {
            // The game does not tell where Link is: where he was when it saved
            Log("LIVE: no place of Link: that of the copy");
            save.hasPosition = candidate.save->hasPosition;
            std::copy(std::begin(candidate.save->position), std::end(candidate.save->position), save.position);
            save.map = candidate.save->map;
        }
        Show(save, candidate, "game");
        candidate.newerUnread = false;
        candidate.saveTime = 0;
        return true;
    }

    // Where the copies of a profile are, with a slash at the end.
    std::string CopiesFolder(const SavefileIO::SaveState& state)
    {
        return APP_FOLDER "/saves/" + std::to_string(state.accountUid1) + " - " + std::to_string(state.accountUid2) + "/";
    }

    // A folder of the copies, made when missing: false (and the log says it) when it could not be.
    bool MakeFolder(const std::string& path)
    {
        if (SavefileIO::DirectoryExists(path) || mkdir(path.c_str(), 0777) == 0)
            return true;
        Log("Copy failed: could not make the folder " + path);
        return false;
    }

    // False, and `why`, when the copy could not be made whole; the last one then stays.
    bool CopyFile(const std::string& srcPath, const std::string& dstPath, std::string& why)
    {
        // Written to "<name>.tmp" and given the name only once whole: a copy that stops halfway (the card full, the console
        // turned off) never takes the place of the last one. Horizon's file system does not rename over a file, so the old
        // copy is removed just before.
        const std::string tmpPath = dstPath + ".tmp";
        FILE* src = fopen(srcPath.c_str(), "rb");
        if (src == nullptr)
        {
            why = "could not open " + srcPath;
            return false;
        }
        FILE* dst = fopen(tmpPath.c_str(), "wb");
        if (dst == nullptr)
        {
            fclose(src);
            why = "could not write " + tmpPath;
            return false;
        }
        long expected = -1;
        if (fseek(src, 0, SEEK_END) == 0)
            expected = ftell(src);
        rewind(src);
        std::vector<char> buffer(0x50000);
        long copied = 0;
        bool written = true;
        size_t size;
        while (written && (size = fread(buffer.data(), 1, buffer.size(), src)) > 0)
        {
            written = fwrite(buffer.data(), 1, size, dst) == size;
            copied += static_cast<long>(size);
        }
        const bool readFailed = ferror(src) != 0;
        fclose(src);
        written = fflush(dst) == 0 && written;
        written = fclose(dst) == 0 && written;
        struct stat info;
        const long onCard = stat(tmpPath.c_str(), &info) == 0 ? static_cast<long>(info.st_size) : -1;
        if (readFailed)
            why = "could not read " + srcPath;
        else if (!written)
            why = "could not write " + tmpPath + " (card full?)";
        else if (copied != expected || onCard != expected)
            why = tmpPath + " has " + std::to_string(onCard) + " bytes of " + std::to_string(expected);
        else if (remove(dstPath.c_str()) != 0 && errno != ENOENT)
            why = "could not replace " + dstPath;
        if (!why.empty())
        {
            remove(tmpPath.c_str());
            return false;
        }
        if (rename(tmpPath.c_str(), dstPath.c_str()) != 0)
        {
            why = "could not rename " + tmpPath + " (the whole copy stays there)";
            return false;
        }
        return true;
    }

    // The save shown, kept on the SD card for when the game is open: its save cannot be read then.
    void KeepCopy(const Slots& slots, const SavefileIO::SaveState& state)
    {
        const std::string copies = CopiesFolder(state);
        const std::string from = slots.Folder(state.loadedSlot), to = Slots(copies).Folder(state.loadedSlot);
        if (!MakeFolder(APP_FOLDER) || !MakeFolder(APP_FOLDER "/saves") || !MakeFolder(copies.substr(0, copies.size() - 1)) ||
            !MakeFolder(to))
            return;
        // progress.sav first, its date (caption.sav) only once it is copied: a copy that did not finish never looks
        // newer than it is.
        std::string why;
        if (state.saveTime == 0)
            remove((to + "/caption.sav").c_str()); // that of an older save
        if (CopyFile(from + "/progress.sav", to + "/progress.sav", why) &&
            (state.saveTime == 0 || CopyFile(from + "/caption.sav", to + "/caption.sav", why)))
            Log("Copied the save to " + to);
        else
            Log("Copy failed: " + why);
        why.clear();
        if (access((from + "/footprint.sav").c_str(), R_OK) == 0 && !CopyFile(from + "/footprint.sav", to + "/footprint.sav", why))
            Log("Copy of the Hero's Path failed: " + why);
    }
}

SavefileIO::LoadResult SavefileIO::LoadGamesave(bool chooseProfile)
{
    Log(chooseProfile ? "Reading the save of a profile to choose" : "Reading the save");
    using SaveLoadDecision::MountStatus;
    SaveState candidate = CurrentState;
    const MountStatus status = MountSavefile(chooseProfile, candidate);

    if (status == MountStatus::Success)
    {
        Slots slots("save:/");
        const bool loaded = LoadMostRecent(slots, candidate);
        if (loaded)
        {
            candidate.gameIsRunning = candidate.live = false;
            candidate.liveMessage.clear();
            CurrentState = candidate;
            KeepCopy(slots, candidate);
        }
        UnmountSavefile();
        return loaded ? LoadResult::Loaded : slots.Unreadable() ? LoadResult::Damaged : LoadResult::NoSave;
    }
    if (status == MountStatus::SaveInaccessible)
    {
        // The copy first: also with the game's memory, the Hero's Path is that of the last save the app saw
        const std::string copies = CopiesFolder(candidate);
        Slots slots(copies);
        const bool hasCopy = DirectoryExists(copies) && LoadMostRecent(slots, candidate);
        if (!hasCopy)
        {
            candidate.loadedSlot = -1;
            candidate.path = std::make_shared<HeroPath::Path>();
        }
        else if (candidate.saveTime == 0) // a copy without its date: when it was made
            candidate.saveTime = FileTime(slots.Folder(candidate.loadedSlot) + "/progress.sav");
        candidate.gameIsRunning = true;
        candidate.live = LoadLive(candidate);
        if (!candidate.live && !hasCopy)
        {
            Log("There is no copy of the save to show");
            // Trying again looks for the save of this profile
            CurrentState.accountUid1 = candidate.accountUid1;
            CurrentState.accountUid2 = candidate.accountUid2;
            CurrentState.liveMessage = candidate.liveMessage;
            return LoadResult::GameRunning;
        }
        CurrentState = candidate;
        Log(candidate.live ? "Showing the running game" : "Showing the copy of the save");
        return LoadResult::Loaded;
    }
    if (status == MountStatus::NoSave)
        return LoadResult::NoSave;
    if (status == MountStatus::NotSelected)
    {
        Log("Profile picker closed without a selection");
        return LoadResult::NoProfile;
    }
    Log("Unable to access account or profile picker");
    return LoadResult::ProfileError;
}

SaveLoadDecision::MountStatus SavefileIO::MountSavefile(bool openProfilePicker, SaveState& candidate)
{
    if (saveMounted)
    {
        Log("Refusing to mount an already mounted save");
        return SaveLoadDecision::MountStatus::AccountError;
    }

    Result rc = 0;
    AccountUid uid = {candidate.accountUid1, candidate.accountUid2};

    if (!openProfilePicker)
    {
        if (accountUidIsValid(&uid))
        {
            Result rc = fsdevMountSaveDataReadOnly("save", TitleId, uid);
            if (R_FAILED(rc))
            {
                Log("The save could not be mounted (cached user): the game is open");
                return SaveLoadDecision::MountStatus::SaveInaccessible;
            }
            saveMounted = true;

            Log("Using cached account");
            return SaveLoadDecision::MountStatus::Success;
        } else {
            Log("No cached profile available");
        }
    }
    
    // Required for getting users
    rc = accountInitialize(AccountServiceType_Administrator);
    if (R_FAILED(rc)) {
        Log("accountInitialize() failed");
        return SaveLoadDecision::MountStatus::AccountError;
    }

    if (openProfilePicker)
    {
        const Accounts::ProfileSelection selection = Accounts::RequestProfileSelection();
        if (selection.status == Accounts::ProfileSelectionStatus::NotSelected)
        {
            accountExit();
            return SaveLoadDecision::MountStatus::NotSelected;
        }
        if (selection.status != Accounts::ProfileSelectionStatus::Selected)
        {
            accountExit();
            return SaveLoadDecision::MountStatus::AccountError;
        }
        uid = selection.uid;
    }
    else if (!accountUidIsValid(&uid))
    {
        rc = accountGetLastOpenedUser(&uid);
        bool couldGetUserAutomatically = false;

        if (R_SUCCEEDED(rc)) {
            // Check if there is a user that last opened an app (ex. if you have restarted the console)
            couldGetUserAutomatically = accountUidIsValid(&uid);
            if (!couldGetUserAutomatically) 
            {
                Log("No last user available.");
                
                // Try to get the user that was used to launch the app when holding down R
                rc = accountGetPreselectedUser(&uid);
                if (R_FAILED(rc))
                {
                    couldGetUserAutomatically = false;
                    Log("No user used to launch the app");
                } else if (accountUidIsValid(&uid))
                {
                    couldGetUserAutomatically = true;
                    Log("Got user used to launch the app");
                }
            } else {
                Log("Using last user used to launch app");
            }
        }

        if (!couldGetUserAutomatically) 
        {
            Log("Opening profile picker");
            const Accounts::ProfileSelection selection = Accounts::RequestProfileSelection();
            if (selection.status == Accounts::ProfileSelectionStatus::NotSelected)
            {
                accountExit();
                return SaveLoadDecision::MountStatus::NotSelected;
            }
            if (selection.status != Accounts::ProfileSelectionStatus::Selected)
            {
                accountExit();
                return SaveLoadDecision::MountStatus::AccountError;
            }
            uid = selection.uid;
        }
    }

    accountExit();

    if (!accountUidIsValid(&uid))
    {
        Log("No valid account uid was selected");
        return SaveLoadDecision::MountStatus::AccountError;
    } else {
        Log("Valid account uid from whatever profile selection method");
    }

    candidate.accountUid1 = uid.uid[0];
    candidate.accountUid2 = uid.uid[1];

    FsSaveDataInfoReader reader;
    FsSaveDataInfo info;
    s64 total_entries = 0;

    bool hasSavedata = false;
    bool readerFailed = false;

    Result res = fsOpenSaveDataInfoReader(&reader, FsSaveDataSpaceId_User);
    if (R_FAILED(res)) {
        Log("fsOpenSaveDataInfoReader() failed");
        return SaveLoadDecision::MountStatus::AccountError;
    }

    while (true) {
        res = fsSaveDataInfoReaderRead(&reader, &info, 1, &total_entries);
        if (R_FAILED(res)) {
            readerFailed = true;
            break;
        }
        if (total_entries == 0) {
            break;
        }

        if (info.save_data_type == FsSaveDataType_Account) {
            // Check if the save is of the game and belongs to the selected user
            if (info.application_id == TitleId && info.uid.uid[0] == uid.uid[0] && info.uid.uid[1] == uid.uid[1])
            {
                hasSavedata = true;
                Log("User has a save of the game");
                break;
            }
        }
    }

    fsSaveDataInfoReaderClose(&reader);

    if (readerFailed)
    {
        Log("fsSaveDataInfoReaderRead() failed");
        return SaveLoadDecision::MountStatus::AccountError;
    }

    if (!hasSavedata)
    {
        Log("User has no save of the game");
        return SaveLoadDecision::MountStatus::NoSave;
    }

    rc = fsdevMountSaveDataReadOnly("save", TitleId, uid);
    if (R_FAILED(rc))
    {
        Log("The save could not be mounted: the game is open");
        return SaveLoadDecision::MountStatus::SaveInaccessible;
    }
    saveMounted = true;
    return SaveLoadDecision::MountStatus::Success;
}

bool SavefileIO::UnmountSavefile()
{
    if (!saveMounted)
        return true;

    if (R_FAILED(fsdevUnmountDevice("save")))
    {
        Log("Failed to unmount save");
        return false;
    }

    saveMounted = false;
    return true;
}

bool SavefileIO::DirectoryExists(const std::string& filepath)
{
    DIR *dir = opendir(filepath.c_str());
    if (dir)
    {
        closedir(dir);

        return true;
    }
    else if (ENOENT == errno)
        return false;
    else
    {
        Log("DirectoryExists() error ", filepath);
        return false;
    }
}
