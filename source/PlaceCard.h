#pragma once

#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include "Data.h"

// The places where something asked for in another section is got, one at a time: a picture on the map, ringed, and a card
// on the left as those of the objects.
namespace PlaceCard
{
    struct Place
    {
        Data::Layer layer = Data::Layer::Surface;
        glm::vec2 position; // on the map
        std::string title;  // who, or what it is in
        std::vector<std::string> lines;
        std::string note; // what to do there; may be empty
    };

    void Open(const std::string& name, const std::string& picturePath, std::vector<Place> places);
    void Close();
    bool IsOpen();
    int Count();
    const Place& Current();
    void Step(int step); // around
    void Render();       // the card
    void RenderPin(glm::mat4* projection, const glm::vec2& screenPosition);
    bool IsPositionOn(const glm::vec2& position);
}
