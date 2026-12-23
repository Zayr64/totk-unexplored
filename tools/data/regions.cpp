// The region of each Skyview Tower, from the masks the game uncovers its map with.
//
//   regions <folder with UI/Map/MainField/G_*_03_* decompressed> <folder with UI/Map/MainFieldOpenMask/G_*> <out.pgm>
//
// Writes a picture of the whole map, 135 pixels for 1000 m, where each pixel is the number of its mask (0: no tower's), for
// gen_regions.js to give the names and pack.
//
// A mask is a whole number of tiles wide and high, but does not say where it goes. The tiles do: each comes in a version
// for every set of the towers that uncover it, with a letter a tower (T uncovered, F not). A tower's part of a tile is where
// the version with only its letter T looks like the uncovered tile rather than the blueprint, and a mask goes where it
// matches a tower's part of each tile under it best. The method is of Hyrule Progress (coenraadhuman, MIT).
//
// Build: g++ -O2 -std=c++17 tools/data/regions.cpp -lEGL -lGL -o regions
#include "game_picture.h"

#include <array>
#include <climits>
#include <filesystem>
#include <map>
#include <regex>

namespace
{
    constexpr int Columns = 12, Rows = 10, TilePixels = 135;
    using GamePicture::Fail;
    using Shape = std::vector<uint8_t>; // 1 where the tower uncovers the map

    int Apart(const uint8_t* a, const uint8_t* b)
    {
        return std::abs(a[0] - b[0]) * 299 + std::abs(a[1] - b[1]) * 587 + std::abs(a[2] - b[2]) * 114;
    }
}

int main(int argc, char** argv)
{
    if (argc != 4)
        Fail("regions <folder of the tiles> <folder of the masks> <out.pgm>");
    GamePicture::OpenDriver();

    // Of the versions of a tile with the same letters: the one with the most parts, then state A
    struct Version { int score = -1; std::string path; };
    std::map<std::pair<int, int>, std::map<std::string, Version>> tiles;
    const std::regex tileName("G_(\\d\\d)-(\\d\\d)_03_([TF]+)((?:_[AB]+)*)\\.bntx(?:\\.zs)?");
    std::smatch m;
    for (const auto& entry : std::filesystem::directory_iterator(argv[1]))
    {
        const std::string file = entry.path().filename().string();
        if (!std::regex_match(file, m, tileName))
            continue;
        const std::string state = m[4];
        const int score = static_cast<int>(std::count(state.begin(), state.end(), '_') * 10 + std::count(state.begin(), state.end(), 'A'));
        Version& version = tiles[{std::stoi(m[1]), std::stoi(m[2])}][m[3]];
        if (score > version.score)
            version = {score, entry.path().string()};
    }

    // Each tower's part of each tile
    std::vector<Shape> parts[Columns][Rows];
    for (const auto& [spot, versions] : tiles)
    {
        // A tile near the edge of a region can have versions with fewer letters too: those with the most tell them all
        size_t letters = 0;
        for (const auto& [name, version] : versions)
            letters = std::max(letters, name.size());
        const auto load = [&](const std::string& name) {
            const auto found = versions.find(name);
            if (found == versions.end())
                Fail("tile " + std::to_string(spot.first) + "-" + std::to_string(spot.second) + " has no version " + name);
            return GamePicture::Decode(GamePicture::Read(found->second.path));
        };
        const std::vector<uint8_t> blueprint = load(std::string(letters, 'F')), uncovered = load(std::string(letters, 'T'));
        for (size_t k = 0; k < letters; ++k)
        {
            std::string name(letters, 'F');
            name[k] = 'T';
            const std::vector<uint8_t> own = load(name);
            Shape shape(TilePixels * TilePixels);
            for (size_t i = 0; i < shape.size(); ++i)
                shape[i] = Apart(&own[i * 4], &blueprint[i * 4]) > Apart(&own[i * 4], &uncovered[i * 4]) + 8000;
            parts[spot.first][spot.second].push_back(std::move(shape));
        }
    }

    std::vector<uint8_t> map(static_cast<size_t>(Columns) * TilePixels * Rows * TilePixels);
    int overlaps = 0;
    const std::regex maskName("G_OpenMask_(\\d\\d)\\.bntx(?:\\.zs)?");
    std::map<int, std::string> masks;
    for (const auto& entry : std::filesystem::directory_iterator(argv[2]))
    {
        const std::string file = entry.path().filename().string();
        if (std::regex_match(file, m, maskName))
            masks[std::stoi(m[1])] = entry.path().string();
    }
    for (const auto& [number, path] : masks)
    {
        const GamePicture::Blocks blocks = GamePicture::Read(path);
        const std::vector<uint8_t> rgba = GamePicture::Decode(blocks);
        const int wide = blocks.width / TilePixels, high = blocks.height / TilePixels;
        const auto on = [&](int x, int y) { return rgba[(static_cast<size_t>(y) * blocks.width + x) * 4 + 3] >= 128; };

        // How well the mask matches the tiles under it: the pixels that do, less those that do not
        const auto fit = [&](int i, int j, const std::vector<Shape>& under) {
            int count = 0;
            for (int y = 0; y < TilePixels; ++y)
                for (int x = 0; x < TilePixels; ++x)
                    count += on(i * TilePixels + x, j * TilePixels + y);
            if (count == 0)
                return 0;
            int best = under.empty() ? -count : INT_MIN;
            for (const Shape& shape : under)
            {
                int score = 0;
                for (int y = 0; y < TilePixels; ++y)
                    for (int x = 0; x < TilePixels; ++x)
                    {
                        const bool mine = on(i * TilePixels + x, j * TilePixels + y), its = shape[y * TilePixels + x] != 0;
                        score += mine && its ? 2 : mine != its ? -1 : 0;
                    }
                best = std::max(best, score);
            }
            return best;
        };
        int best = INT_MIN, second = INT_MIN, column = 0, row = 0, count = 0;
        for (int r = 0; r + high <= Rows; ++r)
            for (int c = 0; c + wide <= Columns; ++c)
            {
                int score = 0;
                for (int j = 0; j < high; ++j)
                    for (int i = 0; i < wide; ++i)
                        score += fit(i, j, parts[c + i][r + j]);
                if (score > best)
                {
                    second = best;
                    best = score;
                    column = c;
                    row = r;
                }
                else
                    second = std::max(second, score);
            }
        for (int y = 0; y < blocks.height; ++y)
            for (int x = 0; x < blocks.width; ++x)
                if (on(x, y))
                {
                    uint8_t& pixel = map[static_cast<size_t>(row * TilePixels + y) * Columns * TilePixels + column * TilePixels + x];
                    overlaps += pixel != 0;
                    pixel = static_cast<uint8_t>(number);
                    ++count;
                }
        // 2 for each pixel would be a match without a fault
        std::printf("mask %02d: %d x %d tiles at %d-%d, match %.1f%%, next best place %.1f%%\n", number, wide, high, column, row,
                    50.0 * best / count, 50.0 * second / count);
    }
    std::printf("pixels in two masks: %d, in none: %d of %d\n", overlaps, static_cast<int>(std::count(map.begin(), map.end(), 0)),
                static_cast<int>(map.size()));
    std::ofstream out(argv[3], std::ios::binary);
    out << "P5\n" << Columns * TilePixels << " " << Rows * TilePixels << "\n255\n";
    if (!out.write(reinterpret_cast<const char*>(map.data()), map.size()))
        Fail(std::string("cannot write ") + argv[3]);
}
