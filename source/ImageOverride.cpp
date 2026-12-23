#include "ImageOverride.h"

#include "App.h"

std::string ImageOverride::Candidate(const std::string& path)
{
    const std::string prefix = "romfs:/icons/";
    const std::string suffix = ".png";
    if (path.size() <= prefix.size() + suffix.size() || path.compare(0, prefix.size(), prefix) != 0 ||
        path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0)
        return "";
    const std::string name = path.substr(prefix.size());
    if (name.find('/') != std::string::npos || name.find("..") != std::string::npos)
        return ""; // only the icons of the map and the interface
    return APP_FOLDER "/icons/" + name;
}
