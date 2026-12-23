#include "Settings.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <ostream>
#include <string>

namespace
{
    const char* Header = "TOTK_COMPANION_SETTINGS";

    bool ReadLine(std::istream& input, std::string& value)
    {
        if (!std::getline(input, value))
            return false;
        if (!value.empty() && value.back() == '\r') // saved by an editor of Windows
            value.pop_back();
        return true;
    }

    bool ParseInt(const std::string& value, int& result)
    {
        if (value.empty())
            return false;
        char* end = nullptr;
        errno = 0;
        const long parsed = std::strtol(value.c_str(), &end, 10);
        if (errno != 0 || end == value.c_str() || *end != '\0' || parsed < -2147483647L - 1L || parsed > 2147483647L)
            return false;
        result = static_cast<int>(parsed);
        return true;
    }

    bool ParseFloat(const std::string& value, float& result)
    {
        if (value.empty())
            return false;
        char* end = nullptr;
        errno = 0;
        const float parsed = std::strtof(value.c_str(), &end);
        if (errno != 0 || end == value.c_str() || *end != '\0' || !std::isfinite(parsed))
            return false;
        result = parsed;
        return true;
    }

    bool ParseBool(const std::string& value, bool& result)
    {
        int parsed = 0;
        if (!ParseInt(value, parsed) || (parsed != 0 && parsed != 1))
            return false;
        result = parsed != 0;
        return true;
    }

    bool ReadCurrent(std::istream& input, SettingsIO::Settings& settings)
    {
        std::string value;
        if (!ReadLine(input, value) || !ParseFloat(value, settings.cameraX)) return false;
        if (!ReadLine(input, value) || !ParseFloat(value, settings.cameraY)) return false;
        if (!ReadLine(input, value) || !ParseFloat(value, settings.zoom)) return false;
        if (!ReadLine(input, value) || !ParseBool(value, settings.legendOpen)) return false;
        if (!ReadLine(input, value) || !ParseInt(value, settings.layer) || settings.layer < 0 ||
            settings.layer >= Data::LayerCount) return false;
        // A type added later: the file of a release without it has no line for it, and it stays as it is. After the types,
        // what came after 0.1.0, by name.
        size_t type = 0;
        while (ReadLine(input, value))
        {
            if (value.compare(0, 5, "PATH ") == 0)
            {
                if (!ParseBool(value.substr(5), settings.heroPath)) return false;
            }
            else if (type < settings.visible.size() && !ParseBool(value, settings.visible[type++]))
                return false;
        }
        return true;
    }
}

SettingsIO::LoadResult SettingsIO::Load(std::istream& input, Settings& settings)
{
    std::string firstLine;
    if (!ReadLine(input, firstLine))
        return LoadResult::Missing;

    if (firstLine != Header)
        return LoadResult::Invalid;

    std::string versionLine;
    int version = 0;
    if (!ReadLine(input, versionLine) || !ParseInt(versionLine, version))
        return LoadResult::Invalid;
    if (version > CurrentVersion)
        return LoadResult::FutureVersion;
    if (version != CurrentVersion || !ReadCurrent(input, settings))
        return LoadResult::Invalid;
    return LoadResult::Current;
}

bool SettingsIO::Save(std::ostream& output, const Settings& settings)
{
    output << Header << '\n' << CurrentVersion << '\n'
           << settings.cameraX << '\n' << settings.cameraY << '\n' << settings.zoom << '\n'
           << static_cast<int>(settings.legendOpen) << '\n' << settings.layer << '\n';
    for (const bool visible : settings.visible)
        output << static_cast<int>(visible) << '\n';
    output << "PATH " << static_cast<int>(settings.heroPath) << '\n';
    return static_cast<bool>(output);
}
