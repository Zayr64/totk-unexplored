#include "Log.h"

#include <cstdio>
#include <iostream>
#include <fstream>
#include <dirent.h>

#include "App.h"
#include "SavefileIO.h"
#include <switch.h> // the clock

#define LOG_FOLDER APP_FOLDER

void LogInit()
{
    // Create main dir
    if (!SavefileIO::DirectoryExists(LOG_FOLDER))
        mkdir(LOG_FOLDER, 0777);

    // The last opening's log stays as log-1.txt: after a crash the app is often opened again
    remove(LOG_FOLDER "/log-1.txt");
    rename(LOG_FOLDER "/log.txt", LOG_FOLDER "/log-1.txt");
    // Clear the log
    std::ofstream file(LOG_FOLDER "/log.txt", std::ofstream::out | std::ofstream::trunc);
    // First, which version wrote it and when, by the console's clock
    char when[32] = "unknown date";
    u64 now = 0;
    TimeCalendarTime calendar;
    TimeCalendarAdditionalInfo info;
    if (R_SUCCEEDED(timeGetCurrentTime(TimeType_LocalSystemClock, &now)) &&
        R_SUCCEEDED(timeToCalendarTimeWithMyRule(now, &calendar, &info)))
        snprintf(when, sizeof(when), "%04d-%02d-%02d %02d:%02d:%02d", calendar.year, calendar.month, calendar.day,
                 calendar.hour, calendar.minute, calendar.second);
    file << APP_NAME " " APP_VERSION_TEXT ", opened " << when << "\n";
    file.close();
}

void Log(std::string thing)
{
    LogSave(thing);
}

void Log(std::string thing, std::string arg)
{
    std::string joined = thing + " " + arg;
    LogSave(joined);
}

void Log(std::string thing, int arg)
{
    std::string joined = thing + " " + std::to_string(arg);
    LogSave(joined);
}

void Log(std::string thing, float arg)
{
    std::string joined = thing + " " + std::to_string(arg);
    LogSave(joined);
}

void Log(int thing)
{
    LogSave(std::to_string(thing));
}

void Log(float thing)
{
    LogSave(std::to_string(thing));
}

void LogSave(std::string thing)
{
    // Print to nxlink console
    std::cout << thing << "\n";

    std::ofstream file(LOG_FOLDER "/log.txt", std::ios::app); // Open file at end
    if (file.is_open())
        file << thing << "\n";

    file.close();
}