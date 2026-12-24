// The game's icons, 128 pixels wide, for icons.js to write as PNGs.
//
//   icons <list> <out>: each line of the list is "<a .bntx of the game, decompressed><tab><name>", and after another tab
//   which of its textures when it has many; <out>/<name>.rgba
//
// With Mesa and without a GPU: LIBGL_ALWAYS_SOFTWARE=1. g++ -O2 -std=c++17 icons.cpp -lEGL -lGL
#include "game_picture.h"

#include <cmath>
#include <sstream>

namespace
{
    constexpr int Side = 128;

    // Each pixel is the mean of what it covers, the transparent ones without a say in the colour. Pictures are as wide as high.
    std::vector<uint8_t> Reduce(const std::vector<uint8_t>& from, int width, int height)
    {
        std::vector<uint8_t> to(Side * Side * 4);
        const double stepX = static_cast<double>(width) / Side, stepY = static_cast<double>(height) / Side;
        for (int y = 0; y < Side; ++y)
            for (int x = 0; x < Side; ++x)
            {
                double sum[4] = {}, all = 0.0;
                for (int sy = static_cast<int>(y * stepY); sy < height && sy < (y + 1) * stepY; ++sy)
                    for (int sx = static_cast<int>(x * stepX); sx < width && sx < (x + 1) * stepX; ++sx)
                    {
                        const double part = (std::min(sx + 1.0, (x + 1) * stepX) - std::max<double>(sx, x * stepX)) *
                                            (std::min(sy + 1.0, (y + 1) * stepY) - std::max<double>(sy, y * stepY));
                        const uint8_t* pixel = &from[(static_cast<size_t>(sy) * width + sx) * 4];
                        for (int c = 0; c < 3; ++c)
                            sum[c] += part * pixel[c] * pixel[3];
                        sum[3] += part * pixel[3];
                        all += part;
                    }
                uint8_t* pixel = &to[(static_cast<size_t>(y) * Side + x) * 4];
                for (int c = 0; c < 3; ++c)
                    pixel[c] = sum[3] > 0.0 ? static_cast<uint8_t>(std::lround(sum[c] / sum[3])) : 0;
                pixel[3] = static_cast<uint8_t>(std::lround(sum[3] / all));
            }
        return to;
    }
}

int main(int argc, char** argv)
{
    if (argc != 3)
        GamePicture::Fail("icons <list> <out>");
    GamePicture::OpenDriver();
    std::ifstream list(argv[1]);
    std::string line;
    int count = 0;
    while (std::getline(list, line))
    {
        const size_t tab = line.find('\t');
        if (tab == std::string::npos)
            continue;
        const size_t second = line.find('\t', tab + 1);
        const std::string texture = second == std::string::npos ? std::string() : line.substr(second + 1);
        const GamePicture::Blocks blocks = GamePicture::Read(line.substr(0, tab), texture);
        const std::vector<uint8_t> small = Reduce(GamePicture::Decode(blocks), blocks.width, blocks.height);
        std::ofstream(std::string(argv[2]) + "/" + line.substr(tab + 1, second == std::string::npos ? second : second - tab - 1) + ".rgba", std::ios::binary)
            .write(reinterpret_cast<const char*>(small.data()), static_cast<std::streamsize>(small.size()));
        ++count;
    }
    std::printf("%d icons\n", count);
}
