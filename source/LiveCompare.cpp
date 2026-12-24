#include "LiveCompare.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace
{
    constexpr size_t MostListed = 24;

    template <typename Set>
    size_t Shared(const Set& a, const Set& b)
    {
        size_t shared = 0;
        for (const auto& value : a)
            shared += b.count(value);
        return shared;
    }

    std::string Of(const char* what, size_t shared, size_t file, size_t live)
    {
        return std::string(what) + ": " + std::to_string(shared) + " in both, " + std::to_string(file - shared) + " only in the file, " +
               std::to_string(live - shared) + " only in the game\n";
    }

    int Total(const std::map<std::string, int>& materials)
    {
        int total = 0;
        for (const auto& material : materials)
            total += material.second;
        return total;
    }

    std::string Position(const SaveParser::Save& save)
    {
        if (!save.hasPosition)
            return "none";
        char text[64];
        std::snprintf(text, sizeof(text), "%.0f, %.0f, height %.0f", save.position[0], save.position[2], save.position[1]);
        return text;
    }
}

std::string LiveCompare::Describe(const SaveParser::Save& file, const SaveParser::Save& live)
{
    size_t equal = 0, onlyFile = 0;
    std::vector<uint32_t> different;
    for (const auto& flag : file.flags)
    {
        const auto now = live.flags.find(flag.first);
        if (now == live.flags.end())
            ++onlyFile;
        else if (now->second == flag.second)
            ++equal;
        else
            different.push_back(flag.first);
    }
    std::sort(different.begin(), different.end());
    // Those only in the file: the lists, texts and positions (for them a file has where the data is), and its marks of a type
    std::string text = "flags: " + std::to_string(equal) + " equal, " + std::to_string(different.size()) + " different, " +
                       std::to_string(onlyFile) + " only in the file, " +
                       std::to_string(live.flags.size() - equal - different.size()) + " only in the game\n";
    for (size_t i = 0; i < different.size() && i < MostListed; ++i)
    {
        char line[64];
        std::snprintf(line, sizeof(line), "  %08x: %u in the file, %u now\n", different[i], file.Value(different[i]), live.Value(different[i]));
        text += line;
    }
    text += Of("ids", Shared(file.ids, live.ids), file.ids.size(), live.ids.size());
    text += Of("armor", Shared(file.armor, live.armor), file.armor.size(), live.armor.size());
    size_t materials = 0, sameCount = 0;
    for (const auto& material : file.materials)
    {
        const auto now = live.materials.find(material.first);
        materials += now != live.materials.end();
        sameCount += now != live.materials.end() && now->second == material.second;
    }
    text += Of("materials", materials, file.materials.size(), live.materials.size());
    text += "of those in both, " + std::to_string(sameCount) + " with the same number; in all " + std::to_string(Total(file.materials)) +
            " in the file, " + std::to_string(Total(live.materials)) + " now\n";
    text += "lists of flags: " + std::string(file.lists == live.lists ? "equal\n" : "different\n");
    text += "rupees: " + std::to_string(file.rupees) + " in the file, " + std::to_string(live.rupees) + " now\n";
    text += "seconds played: " + std::to_string(file.playtime) + " in the file, " + std::to_string(live.playtime) + " now\n";
    text += "position: " + Position(file) + " in the file, " + Position(live) + " now\n";
    return text;
}
