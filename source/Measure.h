#pragma once

#include <string>

// How long each step of opening takes and how much memory is left after it, in log.txt. One line per step:
//   MEASURE <step>: <ms since Start> ms (+<ms since the last step>), heap free <MB>, images <MB>
// "images" is the video memory of the Texture2D images alive at that moment (the map, the icons);
// the glyphs of the font are not in it.
namespace Measure
{
    void Start();
    void Step(const std::string& step);
}
