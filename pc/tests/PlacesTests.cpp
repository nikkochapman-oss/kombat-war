#include <algorithm>
#include <set>

#include "Kombat/District/Places.h"
#include "Testing.h"

using namespace kombat::district;
using enum PlaceId;

TEST("every place can be reached in more than one way, and each side begins with ground of its own and no pockets") {
    Holders open;
    for (const PlaceId id : allPlaces()) open[id] = Holder::Us;
    std::set<std::string_view> names;
    for (const PlaceId id : allPlaces()) {
        CHECK(neighboursOf(id).size() >= 2 && names.insert(placeOf(id).name).second);
        for (const PlaceId blocked : allPlaces()) {
            if (blocked == id || blocked == HoncharnaSloboda) continue;
            Holders holders = open;
            holders[blocked] = Holder::Them;
            CHECK(routeBetween(holders, HoncharnaSloboda, id));
        }
        CHECK(isSupplied(startHolders(), id));
    }
    CHECK(std::ranges::count(startHolders(), Holder::Us) == 9);
}

TEST("a route leads over one side's own ground by the shortest way") {
    Holders holders = startHolders();
    CHECK(routeBetween(holders, HoncharnaSloboda, RachyiBrid) == (std::vector{TryDorohy, RachyiBrid}));
    CHECK(routeBetween(holders, HoncharnaSloboda, HoncharnaSloboda)->empty());
    CHECK(!routeBetween(holders, HoncharnaSloboda, HirkaKrynytsia));
    holders[TryDorohy] = Holder::Them;
    CHECK(routeBetween(holders, HoncharnaSloboda, RachyiBrid)->size() == 4);
}

TEST("a place without a way back is a pocket, for either side, and its use is lost") {
    Holders holders = startHolders();
    CHECK(hasUseOf(holders, Holder::Us, PlaceUse::DroneWorkshop) && !hasUseOf(holders, Holder::Us, PlaceUse::HighGround));
    holders[LypovaHreblia] = holders[SovynyiHai] = Holder::Them;
    CHECK(!isSupplied(holders, MedovaBalka) && isSupplied(holders, RachyiBrid) && !hasUseOf(holders, Holder::Us, PlaceUse::DroneWorkshop));
    holders[KozachyiZymnyk] = holders[HirkaKrynytsia] = Holder::Us;
    CHECK(!isSupplied(holders, ChornyiTerykon) && isSupplied(holders, SokolynaMohyla));
}

TEST("only places next to the other side's ground are at the front") {
    CHECK(isAtFront(startHolders(), RachyiBrid) && isAtFront(startHolders(), HirkaKrynytsia) && !isAtFront(startHolders(), HoncharnaSloboda) && !isAtFront(startHolders(), KozachyiZymnyk));
}
