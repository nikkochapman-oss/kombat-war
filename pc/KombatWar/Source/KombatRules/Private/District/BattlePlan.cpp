// What a battle of the campaign looks like: who of ours is there with what, and what the enemy does with what he really has.
#include "Battlefield.h"
#include "Internals.h"
#include "Kombat/District/Battles.h"
#include "Kombat/Kit.h"
#include "Tables.h"

namespace kombat::district {
namespace {

using enum OperationKind;

// ── Numbers ──

constexpr double VEHICLE_PACE = .3;               // the field is a third as wide as the maps that vehicles were made for
constexpr double IN_THE_DARK = .5, WITH_NIGHT_SIGHTS = .7, AT_HOME_IN_IT = .85; // share of what people see by day: his, ours, and ours who own the night
constexpr double WEARY_LEGS = .25, WEARY_HANDS = .2; // what the worst tiredness takes away
constexpr double HEART = .2;                      // how much better somebody in the best of spirits aims than somebody in the worst
constexpr int FEW_MAGAZINES = 2;                  // that everybody has when the store is empty
constexpr int ROCKETS_CARRIED = 2, DRONES_CARRIED = 4, BOMBS_CARRIED = 3; // by one person

constexpr int HOLDS_FOR = 8;                      // rounds that brigade wants when a place is to be left afterwards
constexpr int ROUNDS_ON_IT = 3;                   // of standing on the middle alone that take a place
constexpr int LONG_FIGHT = 40, SHORT_VISIT = 26;  // rounds at most
constexpr std::array<double, 6> BREAKS_AT = {.5, .55, .65, .75, .8, .85}; // share of his people after whose loss he gives up a place, by rank from conscripts to the elite
constexpr double PUSHED_ON = .1;                  // so much more of them when he attacks: they are driven forward
constexpr int IN_ONE_WAVE = 6, FIRST_WAVE = 2, BETWEEN_WAVES = 2; // soldiers, and rounds. The first one belongs to the player
constexpr std::size_t AT_THEIR_POSTS = 5;         // defenders. The others rest further back, and come when it has begun
constexpr int RESERVE_AFTER = 5, VEHICLES_AFTER = 4, HELP_AFTER = 13, SOONER = 4; // rounds. SOONER: if he is ready for us
constexpr int FEWEST_GUARDS = 2, MOST_GUARDS = 3, GUARDS_OF = 3; // on a quiet day one in so many stands guard
constexpr std::size_t MOST_HELP = 5;              // soldiers who come running
constexpr int DRONES_EACH = 3;                    // for one of his pilots
constexpr int LEARNED_IT = 2;                     // ranks that a rifleman flies below his own, see Pilots.cpp

/** What he has in one battle. When there is more, the rest is busy beside us, and only one soldier in MORE_COMES of it finds his way to us. */
struct Crowd {
    int soldiers = 0, vehicles = 0, drones = 0;
};
constexpr EnumArray<Phase, Crowd> CROWDS = {{{{16, 2, 0}, {10, 2, 2}, {8, 2, 3}}}};
constexpr int MORE_COMES = 6;

// ── Our people ──

KindId kindFor(const Person& person, bool isLeader) {
    switch (person.speciality) {
        case Speciality::MachineGun: return KindId::UaGunner;
        case Speciality::Rockets: return KindId::UaRocket;
        case Speciality::Medic: return KindId::UaMedic;
        case Speciality::Drones: return KindId::UaPilot;
        default: return isLeader ? KindId::UaLeader : KindId::UaRifle;
    }
}

Traits traitsOf(const Person& person) {
    Traits traits;
    for (const TraitName name : person.traits) {
        if (const std::optional<SoldierTrait> trait = fromKey<SoldierTrait>(keyOf(name))) traits[*trait] = true;
    }
    return traits;
}

bool has(const BattleOrder& order, TeamTrait trait) { return std::ranges::find(order.teamTraits, trait) != order.teamTraits.end(); }

/** Has he been in the crew of a vehicle? There everybody learns the wheel and the gun. */
bool isCrewman(const Person& person) { return person.speciality == Speciality::Driver || person.practice[Speciality::Driver] > 0; }

/** How somebody of ours is today: tired or rested, in good heart or not, and what his team and his commander are good at. */
Boost shapeOf(const Person& person, const BattleOrder& order) {
    const double tired = person.tiredness / 100.0;
    Boost shape;
    shape.move = (1 - WEARY_LEGS * tired) * (order.school == School::Manoeuvre ? 1.15 : 1);
    shape.aim = (1 - WEARY_HANDS * tired) * (1 + HEART * (person.morale - 50) / 100) * (order.school == School::Assault ? 1.1 : 1);
    if (order.isNight) shape.sight = has(order, TeamTrait::OwnsTheNight) ? AT_HOME_IN_IT : WITH_NIGHT_SIGHTS;
    const bool isAtHome = (has(order, TeamTrait::Ghosts) && !isBig(order.kind)) || (has(order, TeamTrait::BridgeHolders) && order.kind == Hold);
    shape.exposed = isAtHome ? .9 : 1;
    if (has(order, TeamTrait::WornThin)) shape = shape * Boost{.move = .9, .aim = .9};
    return shape;
}

// ── What they take along ──

/** Hands out what is in the store until it is empty. */
class Quartermaster {
public:
    explicit Quartermaster(const BattleOrder& forOrder) : order(forOrder), left(forOrder.stores) {}

    Kit pack(const Person& person, KindId kind) {
        Kit kit = kitOf(kind);
        if (!order.stores[Supply::Ammunition]) {
            for (const Weapon& weapon : kindOf(kind).weapons) kit.ammo[weapon.id] = std::min(kit.ammo[weapon.id], FEW_MAGAZINES);
        } else if (order.school == School::Logistics) {
            for (const Weapon& weapon : kindOf(kind).weapons) kit.ammo[weapon.id] += weapon.magazine > 0;
        }
        if (kit.ammo[WeaponId::Law]) kit.ammo[WeaponId::Law] = take(Supply::M72, kit.ammo[WeaponId::Law]);
        if (kind == KindId::UaRocket) packRockets(kit);
        if (kit.drones) kit.drones = packDrones();
        if (kind == KindId::UaRifle) packMortar(kit);
        if (person.speciality == Speciality::Radio && take(Supply::Jammer, 1)) kit.gear[Item::Jammer] = true;
        if (kind == KindId::UaRifle && has(order, TeamTrait::DroneHunters) && !hasShotgun) hasShotgun = add(kit, WeaponId::Shotgun, 1);
        return kit;
    }

private:
    int take(Supply item, int number) {
        const int taken = std::min(number, left[item]);
        left[item] -= taken;
        return taken;
    }
    static bool add(Kit& kit, WeaponId weapon, int pieces) {
        kit.extras.push_back(weapon);
        kit.ammo[weapon] = pieces;
        return true;
    }
    /** The missile that the battle knows is the NLAW, so it stands for a Javelin from the store. */
    void packRockets(Kit& kit) {
        kit.ammo[WeaponId::Nlaw] = take(Supply::Javelin, 1);
        if (kit.ammo[WeaponId::Nlaw]) return;
        if (const int rockets = take(Supply::Rpg7, ROCKETS_CARRIED)) add(kit, WeaponId::Rpg, rockets);
    }
    std::optional<DroneLoad> packDrones() {
        const int most = DRONES_CARRIED + (order.school == School::Drones ? 1 : 0);
        for (const Supply item : {Supply::FibreFpv, Supply::RadioFpv, Supply::HomeMadeFpv}) {
            if (const int number = take(item, most)) return DroneLoad{item == Supply::FibreFpv ? KindId::Fpv : KindId::UaRadioFpv, number};
        }
        return std::nullopt;
    }
    /** The tube is heavy, so it comes only to where nobody has to carry it far, and the rounds with the one who fires them and the next one. */
    void packMortar(Kit& kit) {
        if (order.kind != Hold || !order.stores[Supply::Mortar60]) return;
        if (const int bombs = take(Supply::Mortar60Rounds, BOMBS_CARRIED)) {
            if (take(Supply::Mortar60, 1)) add(kit, WeaponId::Mortar60, bombs);
            else kit.ammo[WeaponId::Mortar60] = bombs;
        }
    }

    const BattleOrder& order;
    Stores left;
    bool hasShotgun = false;
};

// ── The plan ──

class Planner {
public:
    Planner(const Map& map, const BattleOrder& forOrder) : order(forOrder), field(map, placeOf(forOrder.place), forOrder.seed ^ 0xF1E1D) {
        plan.map = map.id;
        plan.area = field.area;
        plan.sideBySide = true;
        plan.conditions = {order.weather, order.isMuddy};
        plan.goal.name = placeOf(order.place).goal;
        static_cast<Point&>(plan.goal) = field.middle;
        plan.goal.r = 45;
        plan.goal.limit = LONG_FIGHT;
        plan.goal.holder = order.kind == Hold ? 0 : 1;
        plan.rearPoint = field.nearest({field.middle.x, field.area.bottom});
    }

    Plan make() {
        switch (order.kind) {
            case Hold: hold(); break;
            case Assault: assault(); break;
            case Raid: raid(); break;
            case KillOrCapture: hunt(); break;
            case Reconnaissance: look(); break;
            case Rescue: rescue(); break;
            case Snatch: case BreakOut: break; // see canBeFought()
        }
        callGuns();
        return std::move(plan);
    }

private:
    /** What the ground and the night do to somebody without a name, on either side. */
    Boost usualShape(KindId kind) const {
        if (!kindOf(kind).inf) return {.move = VEHICLE_PACE};
        return {.sight = order.isNight ? IN_THE_DARK : 1};
    }

    // ── Theirs ──

    int addBand(Band band) {
        plan.bands.push_back(std::move(band));
        return static_cast<int>(plan.bands.size());
    }

    PlannedUnit theirs(KindId kind, Point at, int skill, int band) const {
        PlannedUnit unit;
        static_cast<Point&>(unit) = flip(at);
        unit.kind = kind;
        unit.skill = within(CONSCRIPT, skill, ELITE);
        unit.band = band;
        unit.boost = usualShape(kind);
        return unit;
    }

    /** One in five has a machine gun, and one in five a rocket launcher. */
    KindId nextKind() {
        const int number = armed++ % 5;
        return number == 1 ? KindId::RuGunner : number == 3 ? KindId::RuRocket : KindId::RuRifle;
    }

    double breakingPoint() const { return BREAKS_AT.at(static_cast<std::size_t>(order.enemy.skill - CONSCRIPT)); }

    std::vector<PlannedUnit> squad(const std::vector<Point>& places, int skill, int band) {
        std::vector<PlannedUnit> units;
        for (const Point at : places) units.push_back(theirs(nextKind(), at, skill, band));
        return units;
    }

    /** The first is the usual carrier. A tank comes only where he has many. */
    static KindId vehicleKind(int number) { return number == 0 ? KindId::Btr : number == 1 ? KindId::Bmd4 : KindId::T90; }

    void sendVehicle(int number, int round) {
        const int band = addBand({Way::Assault, {}});
        plan.waves.push_back({round, {theirs(vehicleKind(number), field.nearest({field.middle.x + (number % 2 ? 90 : -20), field.area.top}, true), order.enemy.skill, band)}});
    }

    /** The first of his vehicles there. Its crew sleeps, so whoever gets that far can take it. */
    void park(Point near) {
        const Point at = field.nearest({near.x + between(rng, -30, 30), near.z - 30}, true);
        plan.parked.push_back(theirs(vehicleKind(0), flip(at), order.enemy.skill, 0)); // it belongs to nobody, so it lies as the map does
    }

    /** His pilots stand far back, and come after the others, so that nobody is hit before he can do anything about it. */
    void sendPilots(int round) {
        if (order.kind == Raid && !order.enemy.hasGuns) return; // it is they who are raided
        for (int drones = enemy.drones; drones > 0; drones -= DRONES_EACH, round += BETWEEN_WAVES) {
            PlannedUnit pilot = theirs(KindId::RuRifle, field.arrive(random(rng), 1).front(), order.enemy.skill + LEARNED_IT, 0);
            pilot.kit = kitOf(KindId::RuRifle);
            pilot.kit->drones = DroneLoad{KindId::Ghoul, std::min(drones, DRONES_EACH)};
            pilot.isGuard = true;
            plan.waves.push_back({round, {pilot}});
        }
    }

    /** People at their posts, each in what has been dug there. */
    void post(std::vector<PlannedUnit> units, Works works, bool isUnaware) {
        for (PlannedUnit& unit : units) {
            unit.isGuard = true;
            unit.holdsFire = isUnaware;
            dig(flip(unit), works, math::HALF_TURN);
            plan.forces[1].push_back(std::move(unit));
        }
    }

    void dig(Point at, Works works, double face) {
        if (works == Works::None) return;
        const bool hasRoof = works == Works::Dugouts && dug++ % 3 == 2; // a dugout sees little, so most people stay outside
        plan.works.push_back({at, works == Works::Scrapes ? WorkKind::Scrape : hasRoof ? WorkKind::Dugout : WorkKind::Trench, face});
    }

    /** Those who stand guard on a quiet day, who are not his best, and the others who come when it gets loud. The trenches face the front, and here somebody comes in behind them. */
    void guard(Point at, double around) {
        const int number = within(std::min(FEWEST_GUARDS, order.enemy.soldiers), order.enemy.soldiers / GUARDS_OF, MOST_GUARDS);
        const int band = addBand({Way::Defend, {field.nearest({at.x, at.z - 25})}});
        armed = 2; // the machine guns stand in the trenches, or come with the others
        post(squad(field.idle(at, around, static_cast<std::size_t>(number)), order.enemy.skill - 1, band), std::min(order.enemyWorks, Works::Scrapes), !order.isExpected);
        const std::size_t others = std::min(MOST_HELP, static_cast<std::size_t>(order.enemy.soldiers - number));
        const int round = HELP_AFTER - (order.isExpected ? SOONER : 0);
        for (std::size_t sent = 0; sent < others; sent += 3) {
            const int help = addBand({Way::Assault, {at}});
            plan.waves.push_back({round + static_cast<int>(sent), squad(field.arrive(random(rng), std::min<std::size_t>(3, others - sent)), order.enemy.skill, help)});
        }
        sendPilots(round);
        const int vehicles = enemy.vehicles - (order.kind == Raid && !order.enemy.hasGuns && !order.enemy.drones ? 1 : 0); // that one is the target
        if (vehicles > 0) park(at);
        if (vehicles > 1) sendVehicle(1, round + BETWEEN_WAVES);
    }

    // ── Ours ──

    void addPeople(const std::vector<Point>& places) {
        Quartermaster store(order);
        std::vector<PlannedUnit>& group = plan.forces[0];
        for (std::size_t i = 0; i < order.people.size(); i++) {
            const Person& person = order.people[i];
            PlannedUnit unit;
            static_cast<Point&>(unit) = places[i];
            unit.kind = kindFor(person, i == 0);
            unit.skill = skillFor(person.xp);
            unit.boost = shapeOf(person, order);
            unit.leads = i == 0;
            unit.traits = traitsOf(person);
            unit.drives = unit.guns = isCrewman(person);
            unit.kit = store.pack(person, unit.kind);
            unit.kit->gear[Item::Radio] = true;
            unit.veteran = PlannedUnit::Veteran{static_cast<int>(i) + 1, kindOf(unit.kind).hp, {person.name}, std::nullopt, 0};
            for (std::size_t other = 0; other < order.people.size(); other++) {
                const Tie tie = tieBetween(person.id, order.people[other].id);
                if (tie == Tie::Trusts) unit.friends.push_back(static_cast<int>(other) + 1);
                if (tie == Tie::DoesNotGetOn) unit.grudges.push_back(static_cast<int>(other) + 1);
            }
            group.push_back(std::move(unit));
        }
    }

    Tie tieBetween(int a, int b) const {
        const auto bond = std::ranges::find_if(order.bonds, [&](const Bond& other) { return other.a == std::min(a, b) && other.b == std::max(a, b); });
        return bond == order.bonds.end() ? Tie::None : bond->tie;
    }

    PlannedUnit ally(KindId kind, Point at, int band) const {
        PlannedUnit unit;
        static_cast<Point&>(unit) = at;
        unit.kind = kind;
        unit.isAllied = true;
        unit.band = band;
        unit.boost = usualShape(kind);
        return unit;
    }

    /** Brigade's soldiers. They wait for the enemy or for a call. */
    void addAllies(std::span<const Point> places) {
        constexpr std::array SQUAD = {KindId::UaLeader, KindId::UaRifle, KindId::UaGunner, KindId::UaRocket, KindId::UaRifle, KindId::UaRifle};
        const int band = addBand({Way::Defend, {}});
        for (std::size_t i = 0; i < places.size(); i++) plan.forces[0].push_back(ally(SQUAD[i % SQUAD.size()], places[i], band));
    }

    /** Whoever else is on our side: the vehicle that was brought along, with a crew of brigade's, and the reporter. */
    void addCompany(Point at) {
        if (order.vehicle) {
            PlannedUnit vehicle = ally(order.vehicle->kind, field.nearest({at.x, std::min(at.z + 10, field.area.bottom - 25)}, true), addBand({Way::Defend, {}}));
            const UnitKind& kind = kindOf(vehicle.kind);
            std::set<std::string> taken;
            for (const Person& person : order.people) taken.insert(person.name);
            NewCrew crew = fillCrew(rng, Faction::UA, kind, taken);
            vehicle.veteran = PlannedUnit::Veteran{0, kind.hp * order.vehicle->condition / 100, std::move(crew.crew), crew.trait, 0};
            field.hide(vehicle);
            plan.forces[0].push_back(std::move(vehicle));
        }
        if (order.reporter) {
            constexpr EnumArray<Closeness, double> KEEPS_AWAY = {{{140, 45, 12}}};
            PlannedUnit reporter = ally(KindId::UaRifle, field.nearest({at.x, std::min(at.z + 15, field.area.bottom - 25)}), addBand({Way::Follow, {}, 0, KEEPS_AWAY[*order.reporter]}));
            reporter.isUnarmed = true;
            field.hide(reporter);
            plan.forces[0].push_back(std::move(reporter));
        }
    }

    /** Everybody starts at our end, out of sight. This comes first, because the enemy's posts must not see them there. Returns where the leader is. */
    Point sneakIn() {
        const std::vector<Point> places = field.gather(order.people.size() + static_cast<std::size_t>(order.allies));
        addPeople(places);
        if (order.allies) addAllies(std::span(places).subspan(order.people.size()));
        addCompany(places.front());
        return places.front();
    }

    void callGuns() {
        if (!order.fireSupport) return;
        const bool isTheirTrade = order.school == School::Fires;
        plan.support.push_back({order.fireSupport->guns == Guns::Artillery ? BatteryId::Howitzers155 : BatteryId::Mortars82, 0, isTheirTrade ? SEASONED : REGULAR, order.fireSupport->calls + (isTheirTrade ? 1 : 0)});
    }

    // ── The kinds of operation ──

    /** He comes in waves, the worst first. How depends on the phase of the war. */
    void hold() {
        const Point ours = {field.middle.x, field.middle.z + 42};
        std::vector<Point> places = field.watch(Holder::Us, ours, 58, order.people.size());
        addPeople(places);
        for (const Point at : places) dig(at, order.works, 0);
        const std::vector<Point> posts = field.watch(Holder::Us, {ours.x - 75, ours.z}, 65, static_cast<std::size_t>(order.allies));
        addAllies(posts);
        for (const Point at : posts) dig(at, order.works, 0);
        places.insert(places.end(), posts.begin(), posts.end());
        addCompany(ours);

        plan.goal.win = {0, ROUNDS_ON_IT};
        plan.breaksAt = std::min(.9, breakingPoint() + PUSHED_ON);
        if (order.order == HoldOrder::ThenLeave) plan.leaveFrom = HOLDS_FOR + 1;
        const int soldiers = enemy.soldiers, waves = std::max(1, (soldiers + IN_ONE_WAVE / 2) / IN_ONE_WAVE);
        for (int wave = 0, left = soldiers; wave < waves; wave++) {
            const int number = left / (waves - wave);
            left -= number;
            sendWave(wave, number, places, FIRST_WAVE + wave * (BETWEEN_WAVES - (order.isExpected && wave > 1 ? 1 : 0)));
        }
        const bool isColumn = order.phase == Phase::Armour && order.enemy.vehicles;
        for (int vehicle = isColumn ? 1 : 0; vehicle < enemy.vehicles; vehicle++) sendVehicle(vehicle, FIRST_WAVE + BETWEEN_WAVES * (vehicle + 1));
        sendPilots(FIRST_WAVE + 1);
    }

    void sendWave(int wave, int number, const std::vector<Point>& watchers, int round) {
        const double lane = wave == 0 ? .3 + .4 * random(rng) : random(rng);
        const std::vector<Point> places = field.arrive(lane, static_cast<std::size_t>(number), watchers);
        const bool isFirst = wave == 0, isColumn = isFirst && order.phase == Phase::Armour && order.enemy.vehicles;
        const bool canHide = order.phase == Phase::SmallGroups && order.enemy.skill >= REGULAR;
        Band band{Way::Assault, {}, wave == 1 ? firstWave : 0};
        if (isColumn) band = {Way::Column, {}};
        else if (isFirst && order.phase != Phase::Armour) band = {Way::Probe, {}};
        else if (!isFirst && canHide) band = {Way::Infiltrate, {field.nearest({field.middle.x + (lane < .5 ? -95 : 95), field.middle.z - 45})}};
        const int bandNumber = addBand(std::move(band));
        if (isFirst) firstWave = bandNumber;
        std::vector<PlannedUnit> units = squad(places, order.enemy.skill - (isFirst ? 1 : 0) + (wave == 2 ? 1 : 0), bandNumber);
        if (isColumn) units.insert(units.begin(), theirs(vehicleKind(0), field.nearest({places.front().x, field.area.top}, true), order.enemy.skill, bandNumber));
        plan.waves.push_back({round, std::move(units)});
    }

    /** He is dug in round the middle, and falls back once enough of his people are lost. */
    void assault() {
        sneakIn();
        plan.goal.win = {ROUNDS_ON_IT, 0};
        plan.breaksAt = breakingPoint();
        const std::size_t posted = std::min(AT_THEIR_POSTS, static_cast<std::size_t>(order.enemy.soldiers)), forward = (posted * 2 + 2) / 3;
        const Point back = {field.middle.x, field.middle.z - 80};
        const int front = addBand({Way::Defend, {field.nearest(field.middle), field.nearest(back)}}), rear = addBand({Way::Defend, {field.nearest(back)}});
        post(squad(field.watch(Holder::Them, {field.middle.x, field.middle.z + 25}, 70, forward), order.enemy.skill - 1, front), order.enemyWorks, false);
        post(squad(field.watch(Holder::Them, {field.middle.x, field.middle.z - 20}, 60, posted - forward), order.enemy.skill + (order.enemy.skill < SEASONED ? 1 : 0), rear), order.enemyWorks, false);
        const int sooner = order.isExpected ? SOONER : 0;
        for (std::size_t left = static_cast<std::size_t>(order.enemy.soldiers) - posted, wave = 0; left > 0; wave++) {
            const std::size_t number = std::min<std::size_t>(IN_ONE_WAVE, left);
            left -= number;
            const int reserve = addBand({Way::Assault, {}});
            plan.waves.push_back({RESERVE_AFTER - sooner + BETWEEN_WAVES * static_cast<int>(wave), squad(field.arrive(random(rng), number), order.enemy.skill, reserve)});
        }
        for (int vehicle = 0; vehicle < enemy.vehicles; vehicle++) sendVehicle(vehicle, VEHICLES_AFTER - sooner + BETWEEN_WAVES * vehicle);
        sendPilots(VEHICLES_AFTER - sooner);
    }

    /** What a raid is for is the most dangerous thing he has there, as in wreck(). His crews sleep. If there is nothing any more, it is the carrier that brings up his supplies. */
    void raid() {
        sneakIn();
        plan.goal.limit = SHORT_VISIT;
        plan.goal.r = 16;
        const bool isForPilots = !order.enemy.hasGuns && order.enemy.drones;
        const Point at = field.nearest({field.middle.x + between(rng, -35, 35), field.middle.z - 25}, !isForPilots);
        static_cast<Point&>(plan.goal) = at;
        const KindId kind = order.enemy.hasGuns ? KindId::Msta : isForPilots ? KindId::RuRifle : order.enemy.vehicles ? KindId::Btr : KindId::Mtlb;
        plan.goal.name = order.enemy.hasGuns ? "the howitzer" : isForPilots ? "the drone pilots" : "the carrier";
        for (const Point place : isForPilots ? field.idle(at, 14, 2) : std::vector{at}) {
            PlannedUnit target = theirs(kind, place, order.enemy.skill, 0);
            target.isTarget = target.isGuard = true;
            target.holdsFire = isForPilots;
            if (!isForPilots) {
                target.veteran = PlannedUnit::Veteran{0, kindOf(kind).hp, {}, std::nullopt, 0}; // nobody is in it
                target.boost.sight = 0;
                if (order.enemy.hasGuns) target.fitted[Upgrade::Netting] = target.fitted[Upgrade::Cage] = true;
            }
            plan.forces[1].push_back(std::move(target));
        }
        guard(at, 65);
    }

    /** An important man sleeps here tonight, or so we were told. */
    void hunt() {
        sneakIn();
        plan.goal.limit = SHORT_VISIT;
        plan.goal.r = 12;
        plan.goal.name = "the place where he sleeps";
        const Point bed = field.watch(Holder::Them, {field.middle.x, field.middle.z - 20}, 40, 1).front();
        static_cast<Point&>(plan.goal) = bed;
        if (order.isTargetThere) {
            PlannedUnit officer = theirs(KindId::RuRifle, bed, SEASONED, 0);
            officer.isTarget = officer.isGuard = true;
            officer.holdsFire = true;
            plan.forces[1].push_back(std::move(officer));
        } else plan.errand = Errand::Search;
        guard(bed, 65);
    }

    void look() {
        sneakIn();
        plan.goal.limit = SHORT_VISIT;
        plan.errand = Errand::Look;
        guard(field.middle, 95);
    }

    /** Somebody lies between the lines, or several of them close together. The enemy is near, and does not know it yet. */
    void rescue() {
        plan.goal.limit = SHORT_VISIT;
        const Point from = sneakIn();
        guard({field.middle.x, field.middle.z - 30}, 80);
        const Point at = field.nearest({(from.x + field.middle.x) / 2, (from.z + field.middle.z) / 2});
        static_cast<Point&>(plan.goal) = at;
        plan.goal.r = 10;
        plan.goal.name = "where he was last seen";
        plan.errand = Errand::Fetch;
        for (const Sought& sought : order.sought) leaveThere(field.nearest(at), KindId::UaRifle, sought.name, sought.isAlive ? Severity::Serious : Severity::Deadly);
        if (!order.sought.empty()) return;
        const NameLists& names = namesOf(Faction::UA);
        leaveThere(at, KindId::UaPilot, std::string(pick(rng, names.first)) + ' ' + std::string(pick(rng, names.last)), Severity::Serious);
    }

    /** Whoever has lasted until now will last for another hour. */
    void leaveThere(Point at, KindId kind, const std::string& name, Severity severity) {
        Casualty sought{at, 0, static_cast<int>(order.people.size() + plan.sought.size()) + 1, kind, name, severity};
        sought.isStable = true;
        plan.sought.push_back(std::move(sought));
    }

    const BattleOrder& order;
    std::uint32_t rng = order.seed ^ 0xB471E;
    Battlefield field;
    Plan plan;
    Force enemy = whoComes(order);     // the part of his people there that fights
    int armed = 0, dug = 0, firstWave = 0;
};

} // namespace

Force whoComes(const BattleOrder& order) {
    const Crowd& crowd = CROWDS[order.phase];
    Force enemy = order.enemy;
    if (order.kind == Hold) enemy.soldiers = std::min(enemy.soldiers, crowd.soldiers + std::max(0, enemy.soldiers - crowd.soldiers) / MORE_COMES);
    enemy.vehicles = std::min(enemy.vehicles, crowd.vehicles);
    enemy.drones = std::min(enemy.drones, crowd.drones);
    return enemy;
}

bool canBeFought(OperationKind kind) { return kind != Snatch && kind != BreakOut; }

Battle battleFor(MapPtr map, const BattleOrder& order) {
    Plan plan = Planner(*map, order).make();
    return newBattle(std::move(map), Faction::UA, order.seed ? order.seed : 1, std::move(plan));
}

} // namespace kombat::district
