// The map of the three layers at one pixel a metre, from the tiles of the game's own map, in the chunks the app loads.
//
//   map_hd <folder with the *.bntx, decompressed (the name may still end in .zs)> <out folder> [--tile <pixels>]
//          [--state B] [--layer sky|surface|depths]
//
// Writes <out>/<layer>/<column>_<row>.bmp for each layer (sky, surface, depths), 1024 pixels a chunk, to be turned into
// BC1 by tools/map_dds.cpp; and <out>/<layer>.bmp, the layer whole at a tenth of the size, to look at.
//
// The tiles are UI/Map/MainField/<G|S|U>_<column>-<row>_00*.bntx, 3000 x 3000 pixels for 1000 x 1000 m, 12 x 10 of them:
// G the surface, S the sky, U the Depths. After the level (00) there is a letter for each tower that uncovers the tile (T
// uncovered, F not) and A or B for the state of the world; the versions with fewer parts are only what lies over others.
// How the tiles are named: Hyrule Progress (coenraadhuman, MIT). See game_picture.h too.
//
// Build: g++ -O2 -std=c++17 tools/data/map_hd.cpp -lEGL -lGL -o map_hd
#include "game_picture.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace
{
    constexpr int Columns = 12, Rows = 10, TilePixels = 3000, ChunkPixels = 1024;
    using GamePicture::Fail;

    struct Image
    {
        int width = 0, height = 0;
        std::vector<uint8_t> rgb; // top row first
        Image(int w, int h) : width(w), height(h), rgb(static_cast<size_t>(w) * h * 3) {}
    };

    void WriteBmp(const std::string& path, const Image& image, int left, int top, int width, int height)
    {
        const int row = (width * 3 + 3) / 4 * 4;
        std::vector<uint8_t> out(54 + static_cast<size_t>(row) * height);
        const auto put = [&](int at, uint32_t value, int bytes) {
            for (int i = 0; i < bytes; ++i)
                out[at + i] = static_cast<uint8_t>(value >> (8 * i));
        };
        out[0] = 'B';
        out[1] = 'M';
        put(2, static_cast<uint32_t>(out.size()), 4);
        put(10, 54, 4);
        put(14, 40, 4);
        put(18, width, 4);
        put(22, height, 4);
        put(26, 1, 2);
        put(28, 24, 2);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                for (int c = 0; c < 3; ++c) // bottom row first, blue first
                    out[54 + static_cast<size_t>(row) * (height - 1 - y) + x * 3 + c] =
                        image.rgb[(static_cast<size_t>(top + y) * image.width + left + x) * 3 + 2 - c];
        std::ofstream file(path, std::ios::binary);
        if (!file.write(reinterpret_cast<const char*>(out.data()), out.size()))
            Fail("cannot write " + path);
    }

    // The mean of each square of pixels, over black where the tile lets it through
    void Place(const std::vector<uint8_t>& rgba, Image& layer, int column, int row, int pixels)
    {
        const int step = TilePixels / pixels;
        for (int y = 0; y < pixels; ++y)
            for (int x = 0; x < pixels; ++x)
            {
                uint32_t sum[3] = {};
                for (int j = 0; j < step; ++j)
                    for (int i = 0; i < step; ++i)
                    {
                        const uint8_t* p = &rgba[(static_cast<size_t>(y * step + j) * TilePixels + x * step + i) * 4];
                        for (int c = 0; c < 3; ++c)
                            sum[c] += p[c] * p[3];
                    }
                uint8_t* out = &layer.rgb[(static_cast<size_t>(row * pixels + y) * layer.width + column * pixels + x) * 3];
                for (int c = 0; c < 3; ++c)
                    out[c] = static_cast<uint8_t>((sum[c] + step * step * 255 / 2) / (step * step * 255));
            }
    }
}

int main(int argc, char** argv)
{
    int pixels = 1000;
    char state = 'A';
    std::string only;
    for (int i = 3; i + 1 < argc; i += 2)
        if (std::string(argv[i]) == "--tile")
            pixels = std::atoi(argv[i + 1]);
        else if (std::string(argv[i]) == "--state")
            state = argv[i + 1][0];
        else if (std::string(argv[i]) == "--layer")
            only = argv[i + 1];
    if (argc < 3 || pixels < 1 || TilePixels % pixels != 0)
        Fail("map_hd <folder with the *.bntx, decompressed> <out folder> [--tile <pixels>] [--state B] [--layer <layer>]");
    const std::string out = argv[2];

    // Of each tile the version with the most parts, uncovered by the most towers, in the state asked for
    const std::regex name("([GSU])_(\\d\\d)-(\\d\\d)_00((?:_[TFAB]+)*)\\.bntx(?:\\.zs)?");
    std::map<std::tuple<char, int, int>, std::pair<std::array<int, 3>, std::string>> tiles;
    for (const auto& entry : std::filesystem::directory_iterator(argv[1]))
    {
        std::smatch m;
        const std::string file = entry.path().filename().string();
        if (!std::regex_match(file, m, name))
            continue;
        const std::string parts = m[4];
        const auto count = [&](char c) { return static_cast<int>(std::count(parts.begin(), parts.end(), c)); };
        const std::array<int, 3> score = {count('_'), count('T') - count('F'), count(state)};
        auto& best = tiles[{m[1].str()[0], std::stoi(m[2]), std::stoi(m[3])}];
        if (best.second.empty() || score > best.first)
            best = {score, entry.path().string()};
    }

    GamePicture::OpenDriver();
    for (const auto& [code, folder] : {std::pair<char, std::string>{'S', "sky"}, {'G', "surface"}, {'U', "depths"}})
    {
        if (!only.empty() && only != folder)
            continue;
        Image layer(Columns * pixels, Rows * pixels);
        std::vector<std::thread> threads;
        for (int row = 0; row < Rows; ++row)
            for (int column = 0; column < Columns; ++column)
            {
                const auto tile = tiles.find({code, column, row});
                if (tile == tiles.end())
                    Fail(folder + ": no tile " + std::to_string(column) + "-" + std::to_string(row));
                const GamePicture::Blocks blocks = GamePicture::Read(tile->second.second);
                if (blocks.width != TilePixels || blocks.height != TilePixels)
                    Fail("not a tile of 3000 pixels: " + tile->second.second);
                // The driver decodes one at a time; what is left of the work is shared
                threads.emplace_back([&layer, column, row, pixels, rgba = GamePicture::Decode(blocks)] {
                    Place(rgba, layer, column, row, pixels);
                });
                if (threads.size() == 8)
                {
                    for (std::thread& t : threads)
                        t.join();
                    threads.clear();
                }
            }
        for (std::thread& t : threads)
            t.join();

        std::filesystem::create_directories(out + "/" + folder);
        int chunks = 0;
        for (int top = 0; top < layer.height; top += ChunkPixels)
            for (int left = 0; left < layer.width; left += ChunkPixels, ++chunks)
            {
                char file[32];
                std::snprintf(file, sizeof(file), "/%02d_%02d.bmp", left / ChunkPixels, top / ChunkPixels);
                WriteBmp(out + "/" + folder + file, layer, left, top, std::min(ChunkPixels, layer.width - left),
                         std::min(ChunkPixels, layer.height - top));
            }
        Image small(layer.width / 10, layer.height / 10);
        for (int y = 0; y < small.height; ++y)
            for (int x = 0; x < small.width; ++x)
                for (int c = 0; c < 3; ++c)
                {
                    int sum = 0;
                    for (int j = 0; j < 10; ++j)
                        for (int i = 0; i < 10; ++i)
                            sum += layer.rgb[(static_cast<size_t>(y * 10 + j) * layer.width + x * 10 + i) * 3 + c];
                    small.rgb[(static_cast<size_t>(y) * small.width + x) * 3 + c] = static_cast<uint8_t>((sum + 50) / 100);
                }
        WriteBmp(out + "/" + folder + ".bmp", small, 0, 0, small.width, small.height);
        std::printf("%s: %d x %d, %d chunks\n", folder.c_str(), layer.width, layer.height, chunks);
    }
}
