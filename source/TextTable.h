#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The data files on the SD card, made on a PC from the user's own game (tools/data): a first line "# <name> <version>",
// then one entry per line, its fields separated by tabs, and "END <lines before it>" at the end (DataFileEnd.h).
namespace TextTable
{
    using Row = std::vector<std::string>;

    // The entries of a file of this name and version. False, with what is wrong in `note`, when there is none, it is of
    // another kind or version, or it is cut; with true the note says what was read. The note is for the log.
    bool Parse(const std::string& text, const std::string& name, int version, std::vector<Row>& rows, std::string& note);
    bool Load(const std::string& path, const std::string& name, int version, std::vector<Row>& rows, std::string& note);
    // The whole of a file; false, with why in `note`, when it is not there
    bool ReadFile(const std::string& path, std::string& text, std::string& note);

    bool ReadHash(const std::string& text, uint32_t& value); // 32 bits, decimal
    bool ReadId(const std::string& text, uint64_t& value);
    bool ReadNumber(const std::string& text, float& value);
    // "a,b,c" into its parts; none for "-" or an empty text
    std::vector<std::string> List(const std::string& text);
}
