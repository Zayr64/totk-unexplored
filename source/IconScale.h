#pragma once

// The size of the map's icons at each zoom: the scale the map applies to an icon, in map units per
// texture pixel (the screen size is that times the zoom).
//
// On the overview, where hundreds of icons pile up, they shrink to a bit more than half. Up to zoom 1.7 they keep one
// size on the screen; from there they grow with the map, and from GrowthZoom on they keep one size again.
// Growing without end they would hide the place they mark.
namespace IconScale
{
    constexpr float GrowthZoom = 3.0f;

    float ForZoom(float zoom);
}
