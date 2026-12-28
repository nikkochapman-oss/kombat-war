#include "Rules.h"

namespace kombat {
namespace {

// ── Shelter on the map, listed once ──

/** Points every `step` metres along a line. */
std::vector<Point> pointsAlong(const std::vector<Point>& line, double step) {
    std::vector<Point> points;
    double carry = 0;
    for (std::size_t i = 1; i < line.size(); i++) {
        const Point a = line[i - 1], b = line[i];
        const double length = math::hypot(b.x - a.x, b.z - a.z);
        double at = carry;
        for (; at < length; at += step) points.push_back({a.x + (b.x - a.x) * at / length, a.z + (b.z - a.z) * at / length});
        carry = at - length;
    }
    return points;
}

/** Places to stand against the walls of a building, or behind something smaller. */
std::vector<WallPost> wallPostsOf(const Map& map, const Box& box) {
    const double cosine = math::cos(box.turn), sine = math::sin(box.turn);
    std::vector<WallPost> posts;
    const auto add = [&](double u, double v, double outU, double outV) {
        const double outX = outU * cosine - outV * sine, outZ = outU * sine + outV * cosine;
        // The lookup table is coarser than the wall, so step out until the ground counts as free.
        for (double off = 1.2; off < 6; off += .4) {
            const Point at = {box.x + (u + outU * off) * cosine - (v + outV * off) * sine, box.z + (u + outU * off) * sine + (v + outV * off) * cosine};
            if (!canWalkOn(map, at)) continue;
            posts.push_back({at, outX, outZ});
            return;
        }
    };
    for (double u = -box.halfWidth + .8; u <= box.halfWidth - .8; u += 1.9) {
        add(u, box.halfLength, 0, 1);
        add(u, -box.halfLength, 0, -1);
    }
    for (double v = -box.halfLength + .8; v <= box.halfLength - .8; v += 1.9) {
        add(box.halfWidth, v, 1, 0);
        add(-box.halfWidth, v, -1, 0);
    }
    return posts;
}

Box boxOf(const Prop& prop) {
    const PropKind& kind = propKindOf(prop.kind);
    return {prop, kind.halfWidth * PROP_SCALE, kind.halfLength * PROP_SCALE, prop.turn};
}

Box widened(Box box, double by) {
    box.halfWidth += by;
    box.halfLength += by;
    return box;
}

// Everything that gives cover is sorted into squares of the map, so that only what is close has to be tested.
constexpr int SQUARE = 50, SQUARES_ACROSS = static_cast<int>(MW) / SQUARE + 1, SQUARES_DOWN = static_cast<int>(MH) / SQUARE + 1;

void addCover(Shelter& shelter, const Box& box) {
    const double radius = math::hypot(box.halfWidth, box.halfLength);
    const auto square = [](double metres, int last) { return std::clamp(static_cast<int>(std::floor(metres / SQUARE)), 0, last); };
    const int left = square(box.x - radius, SQUARES_ACROSS - 1), right = square(box.x + radius, SQUARES_ACROSS - 1);
    const int top = square(box.z - radius, SQUARES_DOWN - 1), bottom = square(box.z + radius, SQUARES_DOWN - 1);
    for (int j = top; j <= bottom; j++) {
        for (int i = left; i <= right; i++) shelter.coverSquares[static_cast<std::size_t>(j * SQUARES_ACROSS + i)].push_back(box);
    }
}

bool isNearWall(const Map& map, Point at) {
    if (!isPoint(at)) return false;
    const int across = static_cast<int>(at.x) / SQUARE, down = static_cast<int>(at.z) / SQUARE;
    return std::ranges::any_of(map.shelter.coverSquares[static_cast<std::size_t>(down * SQUARES_ACROSS + across)], [&](const Box& box) { return insideBox(at, box); });
}

// ── Arranging the men ──

/** A sheltered place that a man could take. */
struct Post : Point {
    double worth = 0;
    double room = 0; // metres that the next man stays away
};

/** Best posts first, each at least its own `room` away from those already taken. */
std::vector<Point> takePosts(std::vector<Post> posts, std::size_t count) {
    std::ranges::stable_sort(posts, std::ranges::greater{}, &Post::worth);
    std::vector<Post> taken;
    for (const Post& post : posts) {
        if (taken.size() == count) break;
        if (std::ranges::all_of(taken, [&](const Post& other) { return gap(other, post) >= std::min(post.room, other.room); })) taken.push_back(post);
    }
    return {taken.begin(), taken.end()};
}

/** Posts near a place that shelter a man from fire coming from direction `face`. */
std::vector<Post> sheltersNear(const Map& map, Point at, double face, bool wallsOnly) {
    const double threatX = math::sin(face), threatZ = -math::cos(face);
    std::vector<Post> posts;
    const auto add = [&](Point post, double worth, double room) {
        const double distance = gap(post, at);
        if (distance <= SHELTER_REACH) posts.push_back({post, worth - distance * .06, room});
    };
    for (const std::vector<WallPost>& wall : map.shelter.wallPosts) {
        if (gap(wall[0], at) > 60) continue;
        for (const WallPost& post : wall) {
            // The wall must stand between the man and the threat.
            if (post.outX * threatX + post.outZ * threatZ < -.35) add(post, 2.6, 1.8);
        }
    }
    if (wallsOnly) return posts;
    for (const Point post : map.shelter.trenchPosts) add(post, 3, 3);
    for (const Point crater : map.shelter.craters) {
        for (const double aside : {-1.6, 1.6}) add({crater.x + aside, crater.z}, 2.3, 3);
    }
    for (int dz = -12; dz <= 12; dz += 4) {
        for (int dx = -12; dx <= 12; dx += 4) {
            const Point tree = {at.x + dx, at.z + dz};
            if (map.kindAt(tree) == Ground::Woods) add(tree, 2, 3.5);
        }
    }
    return posts;
}

bool usesShelter(Shape shape) { return shape == Shape::Cover || shape == Shape::Stack; }

/** The spot nearest to the centre of them all. */
Point middleOf(const std::vector<Point>& spots) {
    Point centre;
    for (const Point spot : spots) {
        centre.x += spot.x;
        centre.z += spot.z;
    }
    const auto count = static_cast<double>(spots.size());
    centre = {centre.x / count, centre.z / count};
    return *std::ranges::min_element(spots, {}, [&](Point spot) { return gap(spot, centre); });
}

// ── Each man's own view ──

/** Numbers of the standing men for whom something holds. */
template <class Condition> std::vector<std::size_t> menWho(const Unit& unit, Condition condition) {
    std::vector<std::size_t> numbers;
    for (std::size_t man = 0; man < unit.men.size(); man++) {
        if (unit.men[man].hp > 0 && condition(spotOf(unit, unit.men[man]))) numbers.push_back(man);
    }
    return numbers;
}

double heightOf(const Target& target) { return !target.unit ? 1 : isSoldier(*target.unit) ? bodyOf(*target.unit) : bodyHeight(kindOf(*target.unit)); }

} // namespace

bool canWalkOn(const Map& map, Point at) { return at.x > 1 && at.z > 1 && at.x < MW - 1 && at.z < MH - 1 && TOLL[Drive::Foot][map.kindAt(at)] > 0; }

void findShelter(Map& map) {
    Shelter& shelter = map.shelter;
    for (const std::vector<Point>& line : map.trenches) {
        const std::vector<Point> posts = pointsAlong(line, 3.2);
        shelter.trenchPosts.insert(shelter.trenchPosts.end(), posts.begin(), posts.end());
    }
    shelter.coverSquares.resize(static_cast<std::size_t>(SQUARES_ACROSS * SQUARES_DOWN));
    const auto addWalls = [&](const Box& box) {
        std::vector<WallPost> posts = wallPostsOf(map, box);
        if (!posts.empty()) shelter.wallPosts.push_back(std::move(posts));
    };
    for (const Box& house : map.houses) {
        addWalls(house);
        addCover(shelter, widened(house, WALL_COVER_RANGE));
    }
    for (const Prop& prop : map.props) {
        const bool isSolid = propKindOf(prop.kind).solid;
        if (isSolid) addWalls(boxOf(prop));
        else shelter.craters.push_back(prop);
        addCover(shelter, widened(boxOf(prop), isSolid ? PROP_COVER_RANGE : 0));
    }
}

int alive(const Unit& unit) {
    if (unit.men.empty()) return unit.hp > 0 ? 1 : 0;
    return static_cast<int>(std::ranges::count_if(unit.men, [](const Soldier& man) { return man.hp > 0; }));
}

double health(const Unit& unit) { return unit.men.empty() ? unit.hp / kindOf(unit).hp : alive(unit) / static_cast<double>(unit.men.size()); }

Point spotOf(const Unit& unit, const Soldier& man) { return {unit.x + man.x, unit.z + man.z}; }

Point facing(double right, double forward, double face) {
    const double cosine = math::cos(face), sine = math::sin(face);
    return {right * cosine + forward * sine, right * sine - forward * cosine};
}

std::vector<Point> formation(const Map& map, Shape shape, Point at, double face, std::size_t count) {
    std::vector<Point> spots;
    if (usesShelter(shape)) spots = takePosts(sheltersNear(map, at, face, shape == Shape::Stack), count);
    if (spots.size() * 2 < count) spots.clear(); // one or two sheltered men and the rest in the open is no shape at all
    for (const auto [right, forward] : OPEN_ORDER[shape]) {
        if (spots.size() == count) break;
        const Point offset = facing(right, forward, face);
        double pull = 1;
        const auto spot = [&] { return Point{at.x + offset.x * pull, at.z + offset.z * pull}; };
        while (pull > .05 && !canWalkOn(map, spot())) pull -= .1; // come in from water or a wall
        spots.push_back(spot());
    }
    return spots;
}

double guardFace(const Battle& battle, const Unit& unit, Point at, const Known* known) {
    const Unit* nearest = nullptr;
    double best = 600;
    for (const Unit& other : battle.units) {
        const double distance = gap(other, at);
        if (other.side == unit.side || kindOf(other).air || distance >= best || !sees(battle, unit.side, other, known)) continue;
        best = distance;
        nearest = &other;
    }
    const Point farEnd = {at.x, unit.side ? MH : 0};
    const Point ahead = nearest ? *nearest : gap(battle.goal, at) > 90 ? Point(battle.goal) : farEnd;
    return math::atan2(ahead.x - at.x, at.z - ahead.z);
}

void placeSquad(const Map& map, Unit& unit, Point at, double face, Shape shape) {
    if (isSoldier(unit)) { // he stands where he is told
        unit.x = at.x;
        unit.z = at.z;
        unit.face = face;
        unit.men[0].x = unit.men[0].z = 0;
        return;
    }
    const std::vector<Point> spots = formation(map, shape, at, face, static_cast<std::size_t>(alive(unit)));
    const Point middle = usesShelter(shape) ? middleOf(spots) : at;
    unit.x = middle.x;
    unit.z = middle.z;
    unit.face = face;
    unit.shape = shape;
    auto spot = spots.begin();
    for (Soldier& man : unit.men) {
        if (man.hp <= 0) continue;
        man.x = spot->x - middle.x;
        man.z = spot->z - middle.z;
        ++spot;
    }
}

std::vector<Point> previewSquad(const Battle& battle, const Unit& unit, Point at, std::optional<Shape> shape, std::optional<double> face) {
    return formation(*battle.map, shape.value_or(unit.shape), at, face ? *face : guardFace(battle, unit, at), static_cast<std::size_t>(alive(unit)));
}

std::optional<Outcome> doForm(Battle& battle, Unit& unit, Shape shape, std::optional<double> face) {
    if (battle.over || !canOrder(battle, unit) || unit.men.empty() || unit.left < FORM_COST) return std::nullopt;
    if (face && !std::isfinite(*face)) return std::nullopt;
    const Known known = knownEnemies(battle, unit.side);
    placeSquad(*battle.map, unit, unit, face ? *face : guardFace(battle, unit, unit), shape);
    if (!battle.setup) unit.left -= FORM_COST;
    battle.orders.push_back(order::Form{unit.id, shape, face});
    return Outcome{{event::Formed{unit.id}}, findsNewEnemy(battle, unit.side, known)};
}

// ── Each man's own cover and view ──

double manCover(const Map& map, Point at, bool airburst) {
    const Ground under = map.kindAt(at);
    if (under == Ground::Trench) return airburst ? .3 : .6;
    if (under == Ground::Woods) return .4;
    return isNearWall(map, at) ? .35 : 0;
}

Eyes eyesOf(const Unit& unit, Point target) {
    if (unit.men.empty()) return Eyes(unit);
    std::vector<Point> spots;
    for (const Soldier& man : unit.men) {
        if (man.hp > 0) spots.push_back(spotOf(unit, man));
    }
    if (spots.empty()) return {};
    Eyes eyes(*std::ranges::min_element(spots, {}, [&](Point spot) { return gap(spot, target); }));
    if (spots.size() < 2) return eyes;
    const Point nearest = eyes.spots[0];
    const double dx = target.x - nearest.x, dz = target.z - nearest.z;
    // The first of the furthest, as min_element gives the first of the nearest.
    eyes.spots[1] = *std::ranges::max_element(spots, {}, [&](Point spot) { return std::abs((spot.x - nearest.x) * dz - (spot.z - nearest.z) * dx); });
    eyes.count = 2;
    return eyes;
}

std::vector<std::size_t> exposedMen(const Field& field, const Unit& unit, const Unit& target) {
    const Eyes eyes = eyesOf(unit, target);
    const double eye = eyeOf(unit), height = isSoldier(target) ? bodyOf(target) : MAN_HEIGHT;
    return menWho(target, [&](Point spot) { return std::ranges::any_of(eyes, [&](Point from) { return clear(field, from, eye, spot, height); }); });
}

std::vector<std::size_t> shootersAt(const Field& field, const Unit& unit, const Target& target) {
    Point aim = target;
    if (target.unit && !target.unit->men.empty()) {
        std::vector<Point> exposed;
        for (const std::size_t man : exposedMen(field, unit, *target.unit)) exposed.push_back(spotOf(*target.unit, target.unit->men[man]));
        if (exposed.empty()) return {};
        aim = *std::ranges::min_element(exposed, {}, [&](Point spot) { return gap(spot, unit); });
    }
    return menWho(unit, [&](Point from) { return clear(field, from, eyeOf(unit), aim, heightOf(target)); });
}

bool hasLine(const Field& field, const Unit& unit, const Target& target) {
    if (target.unit && !target.unit->men.empty()) return !exposedMen(field, unit, *target.unit).empty();
    return std::ranges::any_of(eyesOf(unit, target), [&](Point from) { return clear(field, from, eyeOf(unit), target, heightOf(target)); });
}

// ── Riding ── a squad inside a vehicle is in Unit::riders and not in Battle::units, so nothing can see or hit it

Refusal whyNoBoarding(const Battle& battle, const Unit& unit, const Unit& carrier) {
    if (unit.men.empty() || carrier.side != unit.side || kindOf(carrier).seats == 0 || carrier.isParked || carrier.isTaken) return Refusal::CannotCarrySoldiers; // see ParkedVehicles.h
    if (!carrier.riders.empty()) return Refusal::AlreadyFull;
    if (alive(unit) > kindOf(carrier).seats) return Refusal::NotEnoughSeats;
    if (battle.map->kindAt(carrier) == Ground::Water) return Refusal::CarrierInWater;
    return unit.left < BOARD_COST ? Refusal::NotEnoughMovement : Refusal::Allowed;
}

/** Order a squad into a vehicle, walking up to it first if need be. In the set-up phase it is simply put inside. */
std::optional<Outcome> doBoard(Battle& battle, Unit& unit, Unit& carrier) {
    if (battle.over || !canOrder(battle, unit) || whyNoBoarding(battle, unit, carrier) != Refusal::Allowed) return std::nullopt;
    std::optional<Outcome> outcome = Outcome{};
    if (!battle.setup && gap(unit, carrier) > BOARD_RANGE) {
        const int id = unit.id;
        outcome = doMove(battle, unit, carrier);
        if (outcome && !findUnit(battle, id)) return outcome;
        if (!outcome || gap(unit, carrier) > BOARD_RANGE || unit.left < BOARD_COST) return outcome; // held up on the way
    }
    if (!battle.setup) spendMetres(unit, BOARD_COST);
    transfer(battle.units, unit, carrier.riders);
    battle.orders.push_back(order::Board{unit.id, carrier.id});
    outcome->events.push_back(event::Boarded{unit.id, carrier.id});
    return outcome;
}

Refusal whyNoUnloading(const Battle& battle, const Unit& carrier, Point at) {
    if (carrier.riders.empty() || carrier.isTaken) return Refusal::NobodyAboard;
    if (!isPoint(at)) return Refusal::OffTheMap;
    if (gap(carrier, at) > UNLOAD_RANGE) return Refusal::TooFarFromVehicle;
    return canWalkOn(*battle.map, at) ? Refusal::Allowed : Refusal::NoRoom;
}

/**
 * Let the squad out at a point beside the vehicle. A squad that has not acted this round joins the vehicle's group at
 * once with half its movement. One that boarded in its own turn this round has no movement left: the ride was its move.
 */
std::optional<Outcome> doUnload(Battle& battle, Unit& carrier, Point at) {
    if (battle.over || !canOrder(battle, carrier) || whyNoUnloading(battle, carrier, at) != Refusal::Allowed) return std::nullopt;
    const Known known = knownEnemies(battle, carrier.side);
    Unit& squad = carrier.riders.back();
    placeSquad(*battle.map, squad, at, guardFace(battle, squad, at), squad.shape);
    transfer(carrier.riders, squad, battle.units);
    if (battle.setup) refresh(squad);
    else if (squad.acted == battle.turn) spendMetres(squad, squad.left);
    else joinGroup(battle, squad, carrier, Reason::Dismounted);
    battle.orders.push_back(order::Unload{carrier.id, at});
    return Outcome{{event::Unloaded{squad.id, carrier.id, squad}}, findsNewEnemy(battle, squad.side, known)};
}

void bailOut(Battle& battle, Unit& carrier, Action& action) {
    while (!carrier.riders.empty()) {
        Unit& squad = carrier.riders.front();
        for (std::size_t man = 0; man < squad.men.size(); man++) {
            if (squad.men[man].hp > 0 && random(battle.rng) >= BAIL_OUT_CHANCE) fall(battle, squad, man);
        }
        const int survivors = alive(squad);
        action.events.push_back(event::Bailed{squad.id, squad.side, carrier, survivors});
        if (survivors) placeSquad(*battle.map, squad, carrier, squad.face, Shape::Cover);
        transfer(carrier.riders, squad, survivors ? battle.units : action.gone);
    }
}

} // namespace kombat
