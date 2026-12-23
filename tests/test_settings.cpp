#include <cassert>
#include <sstream>
#include <string>

#include "Settings.h"

int main()
{
    using namespace SettingsIO;
    Settings written;
    written.cameraX = 12.5f;
    written.cameraY = -8.0f;
    written.zoom = 1.5f;
    written.legendOpen = false;
    written.layer = static_cast<int>(Data::Layer::Sky);
    written.visible[0] = false;
    written.visible[Data::TypeCount - 1] = false;
    written.heroPath = true;

    std::stringstream file;
    assert(Save(file, written));
    const std::string text = file.str();
    Settings read;
    assert(Load(file, read) == LoadResult::Current);
    assert(read.cameraX == written.cameraX && read.cameraY == written.cameraY && read.zoom == written.zoom);
    assert(!read.legendOpen && read.layer == written.layer && read.visible == written.visible && read.heroPath);

    // What shows the first time: Koroks, shrines, lightroots, locations and quests in progress
    int shown = 0;
    for (const bool visible : Settings().visible)
        shown += visible;
    assert(shown == 6 && !Settings().heroPath && Settings().visible[static_cast<int>(Data::ObjectType::ActiveQuest)] && Settings().visible[static_cast<int>(Data::ObjectType::Lightroot)] &&
           Settings().visible[static_cast<int>(Data::ObjectType::Location)]);

    const auto load = [](const std::string& content)
    {
        std::stringstream stream(content);
        Settings settings;
        return Load(stream, settings);
    };
    assert(load("") == LoadResult::Missing);
    assert(load("something else\n1\n") == LoadResult::Invalid);
    assert(load("TOTK_COMPANION_SETTINGS\n2\n") == LoadResult::FutureVersion);
    assert(load("TOTK_COMPANION_SETTINGS\n1\n0\n0\n") == LoadResult::Invalid);
    assert(load("TOTK_COMPANION_SETTINGS\n1\n0\n0\n1\n1\n3\n") == LoadResult::Invalid);  // there are three layers
    assert(load("TOTK_COMPANION_SETTINGS\n1\n0\n0\n1\n1\n-1\n") == LoadResult::Invalid);
    assert(load("TOTK_COMPANION_SETTINGS\n1\n0\n0\nnan\n1\n1\n") == LoadResult::Invalid);
    assert(load("TOTK_COMPANION_SETTINGS\n1\n0\n0\n1\n1\n1\n1\n2\n") == LoadResult::Invalid);

    // The file of 0.1.0, from before the last three types and the Hero's Path: those stay as they start, the rest are read
    const std::string tail = "\nPATH 1\n";
    assert(text.size() > 20 && text.compare(text.size() - tail.size(), tail.size(), tail) == 0);
    std::stringstream older(text.substr(0, text.size() - tail.size() + 1 - 6));
    Settings fewer;
    assert(Load(older, fewer) == LoadResult::Current);
    assert(!fewer.visible[0] && fewer.visible[Data::TypeCount - 1] && !fewer.heroPath);
    assert(load(text.substr(0, text.size() - 2) + "2\n") == LoadResult::Invalid);

    // Line endings of Windows
    std::string dos;
    for (const char c : text)
        dos += c == '\n' ? std::string("\r\n") : std::string(1, c);
    assert(load(dos) == LoadResult::Current);
}
