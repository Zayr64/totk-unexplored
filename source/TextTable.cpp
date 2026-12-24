#include "TextTable.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "DataFileEnd.h"

namespace
{
    std::vector<std::string> Split(const std::string& text, char separator)
    {
        std::vector<std::string> parts;
        size_t start = 0;
        for (;;)
        {
            const size_t end = text.find(separator, start);
            parts.push_back(text.substr(start, end == std::string::npos ? end : end - start));
            if (end == std::string::npos)
                return parts;
            start = end + 1;
        }
    }
}

bool TextTable::Parse(const std::string& text, const std::string& name, int version, std::vector<Row>& rows, std::string& note)
{
    rows.clear();
    std::istringstream input(text);
    std::string line;
    const auto next = [&]()
    {
        if (!std::getline(input, line))
            return false;
        if (!line.empty() && line.back() == '\r') // an editor of Windows
            line.pop_back();
        return true;
    };
    if (!next() || line != "# " + name + " " + std::to_string(version))
    {
        note = "not a " + name + " " + std::to_string(version) + " file";
        return false;
    }
    const DataFileEnd::Result end = DataFileEnd::Check(text.data(), text.size());
    char described[96];
    DataFileEnd::Describe(end, described, sizeof(described));
    note = described;
    if (end.status != DataFileEnd::Status::Complete)
        return false;
    while (next())
        if (!line.empty() && line.compare(0, 4, "END ") != 0)
            rows.push_back(Split(line, '\t'));
    return true;
}

bool TextTable::Load(const std::string& path, const std::string& name, int version, std::vector<Row>& rows, std::string& note)
{
    rows.clear();
    std::string text;
    return ReadFile(path, text, note) && Parse(text, name, version, rows, note);
}

bool TextTable::ReadFile(const std::string& path, std::string& text, std::string& note)
{
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
    {
        note = "not on the SD card";
        return false;
    }
    std::ostringstream all;
    all << file.rdbuf();
    text = all.str();
    return true;
}

bool TextTable::ReadId(const std::string& text, uint64_t& value)
{
    if (text.empty() || text[0] < '0' || text[0] > '9')
        return false;
    char* end = nullptr;
    errno = 0;
    value = std::strtoull(text.c_str(), &end, 10);
    return errno == 0 && *end == '\0';
}

bool TextTable::ReadHash(const std::string& text, uint32_t& value)
{
    uint64_t wide = 0;
    if (!ReadId(text, wide) || wide > 0xFFFFFFFFull)
        return false;
    value = static_cast<uint32_t>(wide);
    return true;
}

bool TextTable::ReadNumber(const std::string& text, float& value)
{
    char* end = nullptr;
    value = std::strtof(text.c_str(), &end);
    return !text.empty() && *end == '\0' && std::isfinite(value);
}

std::vector<std::string> TextTable::List(const std::string& text)
{
    return text.empty() || text == "-" ? std::vector<std::string>() : Split(text, ',');
}
