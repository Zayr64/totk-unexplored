#include <cassert>

#include "ImageOverride.h"

int main()
{
    assert(ImageOverride::Candidate("romfs:/icons/shrine.png") == "sdmc:/switch/totk-companion/icons/shrine.png");
    assert(ImageOverride::Candidate("romfs:/map/surface.png").empty());
    assert(ImageOverride::Candidate("romfs:/shrine.png").empty());
    assert(ImageOverride::Candidate("romfs:/icons/more/x.png").empty());
    assert(ImageOverride::Candidate("romfs:/icons/x.jpg").empty());
    assert(ImageOverride::Candidate("sdmc:/switch/x.png").empty());
    assert(ImageOverride::Candidate("romfs:/icons/.png").empty());
    assert(ImageOverride::Candidate("romfs:/icons/..png").empty());
    assert(ImageOverride::Candidate("").empty());
}
