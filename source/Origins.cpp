#include "Origins.h"

#include <algorithm>

#include "Canvas.h"
#include "ItemIcons.h"
#include "Level.h"
#include "Localization.h"
#include "Materials.h"

using Label = Localization::Text;

namespace
{
    const std::string Dot = "  \xC2\xB7  ";

    std::string Say(Label label)
    {
        return Localization::Get(label);
    }
}

std::vector<Origins::Origin> Origins::Of(int material, const std::shared_ptr<const SaveParser::Save>& save)
{
    std::vector<Origin> origins;
    const Materials::Material& of = Materials::All()[material];
    const std::map<std::string, Level::Whereabouts>& enemies = Level::WhereNow(save);
    for (const Materials::Source& source : of.sources)
    {
        Origin origin;
        origin.label = source.name.empty() ? Say(Label::ReserveWild) : source.name;
        if (source.chance < 100)
            origin.label += " " + std::to_string(source.chance) + "%";
        const auto enemy = enemies.find(source.key);
        origin.places = enemy != enemies.end() ? enemy->second.there : Places::Of(source.key, *save);
        origins.push_back(std::move(origin));
    }
    // The shops as one, from the cheapest: those in rupees before those in poes, which are another money
    Origin shops;
    int price = 0;
    bool poes = false;
    for (const Materials::Shop& shop : of.shops)
    {
        if (shop.later)
            continue;
        if (shops.places.empty() || (poes && !shop.poes))
        {
            price = shop.price;
            poes = shop.poes;
        }
        Places::Place place;
        place.layer = shop.layer;
        place.x = shop.x;
        place.z = shop.z;
        shops.places.push_back(place);
        shops.notes.push_back(shop.place + (shop.place.empty() ? "" : Dot) + Canvas::Number(shop.price) + " " +
                              Say(shop.poes ? Label::Poes : Label::PriceRupees));
    }
    if (!shops.places.empty())
    {
        shops.label = Say(Label::ReserveShops) + " " + Canvas::Number(price) + " " + Say(poes ? Label::Poes : Label::PriceRupees);
        origins.push_back(std::move(shops));
    }
    // Those with places now before the others
    std::stable_partition(origins.begin(), origins.end(), [](const Origin& o) { return !o.places.empty(); });
    return origins;
}

void Origins::AddTo(std::vector<PlaceLayer::Set>& sets, int material, const std::string& amount, const std::vector<Origin>& origins)
{
    const Materials::Material& of = Materials::All()[material];
    for (const Origin& origin : origins)
    {
        if (origin.places.empty())
            continue;
        PlaceLayer::Set set;
        set.name = of.name;
        set.amount = amount;
        set.label = origin.label;
        set.picture = ItemIcons::ItemPath(of.actor);
        set.places = origin.places;
        set.notes = origin.notes;
        sets.push_back(std::move(set));
    }
}
