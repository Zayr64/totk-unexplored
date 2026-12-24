#include "LiveCheck.h"

#include <chrono>
#include <sstream>
#include <string>

#include "GameMemory.h"
#include "LiveCompare.h"
#include "LiveGameData.h"
#include "Log.h"

namespace
{
    using Clock = std::chrono::steady_clock;

    long long Since(Clock::time_point start)
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    }

    void LogLines(const std::string& text)
    {
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line))
            Log("LIVE: " + line);
    }
}

void LiveCheck::Run(const SaveParser::Save* copy)
{
    const Clock::time_point start = Clock::now();
    std::string message;
    if (GameMemory::Open(message) != GameMemory::Status::Ready)
    {
        Log("LIVE: " + message);
        return;
    }
    const long long opened = Since(start);
    SaveParser::Save live;
    LiveGameData::Report report;
    const bool read = LiveGameData::Read(GameMemory::Reader(), GameMemory::MainBase(), live, report);
    const long long done = Since(start);
    GameMemory::Close();
    LogLines(report.details);
    Log("LIVE: map \"" + report.mapName + "\", Link " + (report.hasLink ? "found" : "not found"));
    Log("LIVE: " + std::string(read ? "read" : "NOT read: " + report.error) + "; opening " + std::to_string(opened) + " ms, reading " +
        std::to_string(done - opened) + " ms");
    if (read && copy != nullptr)
        LogLines(LiveCompare::Describe(*copy, live));
    else if (read)
        Log("LIVE: no copy to compare with");
}
