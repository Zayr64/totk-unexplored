#pragma once

#include <string>

#include "SaveParser.h"

// How the save read from the running game differs from the one of a file: several lines for the log.
namespace LiveCompare
{
    std::string Describe(const SaveParser::Save& file, const SaveParser::Save& live);
}
