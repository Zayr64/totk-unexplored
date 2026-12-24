#pragma once

#include <memory>
#include <string>
#include <vector>

#include "PlaceLayer.h"
#include "Places.h"
#include "SaveParser.h"

// Where a material comes from at this point of the game, as the sections write it and the map shows it.
namespace Origins
{
    struct Origin
    {
        std::string label; // "Apple tree 40%", "Shops 12 rupees"
        std::vector<Places::Place> places; // may be empty: none now
        std::vector<std::string> notes;    // of each place; may be empty
    };

    // Of one of Materials::All(): those with places before the others, each kind together, the shops last
    std::vector<Origin> Of(int material, const std::shared_ptr<const SaveParser::Save>& save);
    // Those with places, for the map; `amount` goes with the material's name
    void AddTo(std::vector<PlaceLayer::Set>& sets, int material, const std::string& amount, const std::vector<Origin>& origins);
}
