#pragma once

#include <string>
#include <vector>

#include <glm/vec2.hpp>

#include "Data.h"
#include "Places.h"

// The places of a material or of an enemy over the map, near ones as one mark with their number. While it shows, the
// map's own icons are out of the way.
namespace PlaceLayer
{
    // One of the things, or of the sources of one thing, that ZL and ZR go through
    struct Set
    {
        std::string name;
        std::string amount;  // "7/94"; may be empty
        std::string label;   // where it comes from; may be empty
        std::string picture; // the path of its icon
        std::vector<Places::Place> places; // not empty
        std::vector<std::string> notes;    // what to say of each place; may be empty
    };

    // `from`: where the nearest places are counted from, on the map; `layer`: the one to start in, if it has places.
    void Open(std::vector<Set> sets, int first, const glm::vec2& from, Data::Layer layer);
    void Close();
    bool IsOpen();
    void Destroy();

    int SetCount();
    void StepSet(int step);
    int StopCount(); // the marks there are in the layer
    void StepStop(int step); // the next nearest, around
    bool HasOtherLayers();
    void StepLayer(int step); // up or down, to the next with places

    // Where the map should look, once it has the zoom the places are seen at
    void Prepare();
    Data::Layer TargetLayer();
    const glm::vec2& Target();

    void Render(Data::Layer layer); // the marks, over the map
    void RenderPanel(Data::Layer layer);
}
