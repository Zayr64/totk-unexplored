#pragma once

#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

// The grid of the map in high resolution (MapHd): each layer at a pixel a metre, cut in square chunks that are loaded
// only while they are on screen. Map units are centered on (0, 0), with y up.
namespace MapHdGrid
{
    constexpr int MapWidth = 3000;
    constexpr int MapHeight = 2500;
    constexpr int Scale = 4; // pixels a map unit
    constexpr int ChunkPixels = 1024;
    constexpr int HdWidth = MapWidth * Scale;
    constexpr int HdHeight = MapHeight * Scale;
    constexpr int Columns = (HdWidth + ChunkPixels - 1) / ChunkPixels;
    constexpr int Rows = (HdHeight + ChunkPixels - 1) / ChunkPixels;
    constexpr int ChunkCount = Columns * Rows; // of a layer
    constexpr int InfoVersion = 1;

    // Below this zoom the picture of the layer in the app already has a pixel or more for each of the screen
    constexpr float MinZoom = 1.5f;

    // Chunks kept loaded, of the three layers together: a screen needs up to 15 at MinZoom. Each takes 683 KB of video
    // memory (BC1, 4 bits a pixel, and a third more for the mipmaps), 27 MB for them all; on the console, from the
    // Album, textures failed near 40 MB.
    constexpr int MaxLoaded = 40;

    struct Rect
    {
        float left, bottom, right, top;
    };

    // The chunks of the edges are smaller, so that they cover exactly HdWidth x HdHeight
    int ChunkWidthPixels(int index);
    int ChunkHeightPixels(int index);
    Rect ChunkRect(int index);
    std::string ChunkFileName(int index); // "<column>_<row>.dds", two digits each

    // Chunks overlapping the view, nearest to its center first
    std::vector<int> VisibleChunks(float centerX, float centerY, float halfWidth, float halfHeight);

    bool IsUsableZoom(float zoom);

    // map-hd.txt: the header, the version, then "<width> <height> <chunk size>" in pixels
    bool IsValidInfo(std::istream& input);

    // The loaded chunk used least recently, leaving out the ones used in this frame; -1 if none
    int PickEviction(const std::vector<std::pair<int, unsigned int>>& loadedLastUsed, unsigned int currentFrame);
}
