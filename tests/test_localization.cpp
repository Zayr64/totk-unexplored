#include <cassert>

#include "Localization.h"

int main()
{
    for (unsigned int i = 0; i < static_cast<unsigned int>(Localization::Text::Count); ++i)
    {
        const std::string& text = Localization::Get(static_cast<Localization::Text>(i));
        assert(!text.empty() && text.front() != ' ' && text.back() != ' ' && text.back() != '\n');
    }
    // One of the first, the middle and the last: the table follows the order of the enum
    assert(Localization::Get(Localization::Text::TryAgain) == "Try again");
    assert(Localization::Get(Localization::Text::HintLayer) == "Layer");
    assert(Localization::Get(Localization::Text::RegionMissing) == "missing");
    assert(Localization::Get(Localization::Text::HintExit) == "Exit");
}
