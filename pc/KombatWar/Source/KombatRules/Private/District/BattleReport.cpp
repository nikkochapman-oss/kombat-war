// What a battle has come to, in the words of the campaign.
#include "Internals.h"
#include "Kombat/District/Battles.h"
#include "Kombat/Kit.h"
#include "Kombat/Leaving.h"
#include "Kombat/Prisoners.h"

namespace kombat::district {
namespace {

using enum OperationKind;

constexpr int PINNED_FOR_LONG = 2;                // rounds
constexpr int CRATE = 14;                         // magazines and belts in one
constexpr int LIVES_ON = 50;                      // percent chance for somebody who was left behind bleeding. Whoever takes the field may find him in time

/** The last round may have ended before its wave came, or in the middle of the enemy's turn. */
bool hasArrived(const Battle& battle, const Wave& wave) { return wave.round < battle.turn || (wave.round == battle.turn && battle.side == 1 && battle.at < battle.order.size()); }

/** Everybody of his who has been on the field, and what is left of them. */
struct Muster {
    int came = 0, left = 0;
    int lost() const { return came - left; }
};

// His pilots, and whoever is the target, come on top of the soldiers that the campaign counts.
bool isCounted(const PlannedUnit& unit) { return !unit.isTarget && !(unit.kit && unit.kit->drones); }
bool isCounted(const Unit& unit) { return !unit.isTarget && !unit.flies; }

template <class Which> Muster muster(const Battle& battle, int side, Which isMeant) {
    Muster count;
    const std::vector<const Unit*> prisoners = prisonersOf(battle);
    const auto isLeft = [&](const Unit& unit) { return unit.hasGivenUp ? std::ranges::find(prisoners, &unit) == prisoners.end() : isFighting(unit); }; // whoever has given up and was not taken goes home
    const auto enter = [&](const std::vector<PlannedUnit>& units) { count.came += static_cast<int>(std::ranges::count_if(units, isMeant)); };
    enter(battle.plan->forces[static_cast<std::size_t>(side)]);
    for (const Wave& wave : battle.plan->waves) {
        if (side == 1 && hasArrived(battle, wave)) enter(wave.units);
    }
    count.left = static_cast<int>(std::ranges::count_if(battle.units, [&](const Unit& unit) { return unit.side == side && isLeft(unit) && !unit.isParked && !unit.pilot && isMeant(unit); }));
    return count;
}

/** Ours hold the field in the end, so everybody who lies there is found. */
bool holdsField(const Battle& battle) { return battle.over->winner == 0 && battle.over->why != Ending::Away; }

int conditionOf(const Unit& vehicle) { return std::max(1, static_cast<int>(100 * vehicle.hp / kindOf(vehicle).hp)); }

class Account {
public:
    Account(const Battle& ofBattle, const BattleOrder& forOrder) : battle(ofBattle), order(forOrder), rng(ofBattle.rng) {}

    BattleResult write() {
        const bool isAsTold = battle.over->why == Ending::Away && battle.plan->leaveFrom > 0; // the place is given up, as brigade wanted
        result.isWon = battle.over->winner == 0 && !isAsTold && hasDoneIt();
        result.isWithdrawn = battle.over->why == Ending::Retreat || isAsTold;
        result.wasUnseen = !isBig(order.kind) && !battle.isNoticed;
        result.done = howMuch();
        for (std::size_t i = 0; i < order.people.size(); i++) tellOf(static_cast<int>(i) + 1, order.people[i].id);
        for (std::size_t i = 0; i < order.sought.size(); i++) {
            if (hasFound(battle.plan->sought[i])) tellOf(battle.plan->sought[i].uid, order.sought[i].id);
        }
        countLosses();
        countStores();
        takePrisoners();
        takeVehicles();
        tellWhatTheyShared();
        if (order.reporter) result.isReporterHurt = std::ranges::none_of(battle.units, [](const Unit& unit) { return unit.isUnarmed && !unit.isHurt; });
        if (order.kind == KillOrCapture && order.isTargetThere) result.target = fateOfTarget();
        return std::move(result);
    }

private:
    /** They have got to him and home again, or the field is theirs. */
    bool hasFound(const Casualty& sought) const { return (isErrandDone(battle) || holdsField(battle)) && fateOf(battle, sought.uid) != Fate::Missing; }

    bool hasDoneIt() const {
        if (order.kind == Rescue) return std::ranges::any_of(battle.plan->sought, [&](const Casualty& sought) { return hasFound(sought); });
        return order.kind != KillOrCapture || isTargetHit(battle);
    }

    int howMuch() const {
        if (result.isWon) return 100;
        const Muster enemies = muster(battle, 1, [](const auto& unit) { return isCounted(unit); });
        if (order.kind == Hold && battle.plan->leaveFrom) return std::min(100, 100 * (battle.turn - 1) / (battle.plan->leaveFrom - 1));
        if (!isBig(order.kind)) return 0;
        const Force enemy = whoComes(order);
        const int all = enemy.soldiers + enemy.vehicles;
        return within(0, static_cast<int>(100 * enemies.lost() / (all * battle.plan->breaksAt)), 100);
    }

    void tellOf(int uid, int id) {
        Fared fared{.id = id, .fate = fateOf(battle, uid)};
        const ServiceRecord* record = serviceOf(battle, uid);
        fared.wasOverwhelmed = record && record->roundsPinned >= PINNED_FOR_LONG;
        if (fared.fate != Fate::Dead && fared.fate != Fate::Missing) fared.savedBy = saviourOf(uid);
        if (fared.fate == Fate::Missing) fared.isAlive = std::ranges::find(battle.casualties, uid, &Casualty::uid)->isStable || happens(rng, LIVES_ON);
        if (fared.fate == Fate::Dead) fared.isBroughtOut = holdsField(battle) || uid > static_cast<int>(order.people.size()); // whoever went to look for him brings him
        if (fared.fate != Fate::Unhurt || fared.wasOverwhelmed) result.people.push_back(fared);
    }

    /** Whoever brought him in, or else whoever stopped the bleeding. */
    std::optional<int> saviourOf(int uid) const {
        for (const Shared::What deed : {Shared::BroughtIn, Shared::Treated}) {
            const auto shared = std::ranges::find_if(battle.shared, [&](const Shared& other) { return other.what == deed && other.to == uid; });
            if (shared != battle.shared.end()) return idOf(shared->by);
        }
        return std::nullopt;
    }

    /** Somebody of the group by his number in the battle. */
    int idOf(int uid) const { return order.people[static_cast<std::size_t>(uid - 1)].id; }

    void countLosses() {
        const auto isMan = [](const auto& unit) { return kindOf(unit.kind).men == 1; };
        result.soldiersLost = std::min(order.enemy.soldiers, muster(battle, 1, [&](const auto& unit) { return isMan(unit) && isCounted(unit); }).lost());
        result.vehiclesLost = std::min(order.enemy.vehicles, muster(battle, 1, [&](const auto& unit) { return !isMan(unit) && isCounted(unit); }).lost());
        result.dronesLost = dronesGone();
        result.alliesLost = muster(battle, 0, [&](const auto& unit) { return unit.isAllied && !unit.isUnarmed && isMan(unit); }).lost();
        if (!order.vehicle) return;
        const auto vehicle = std::ranges::find_if(battle.units, [&](const Unit& unit) { return unit.isAllied && unit.men.empty(); });
        result.vehicleCondition = vehicle == battle.units.end() ? 0 : conditionOf(*vehicle);
    }

    /** Those that have flown, and those whose pilot has fallen. */
    int dronesGone() const {
        const auto countDrones = [](const auto& units) {
            int count = 0;
            for (const PlannedUnit& unit : units) count += unit.kit && unit.kit->drones ? unit.kit->drones->count : 0;
            return count;
        };
        int gone = 0;
        for (const Wave& wave : battle.plan->waves) gone += hasArrived(battle, wave) ? countDrones(wave.units) : 0;
        for (const Unit& unit : battle.units) gone -= unit.side == 1 && isFighting(unit) ? unit.drones + (unit.pilot ? 1 : 0) : 0;
        return within(0, gone, order.enemy.drones);
    }

    /** Whatever they do not bring back is gone, with the drones that are still in the air. */
    void countStores() {
        const std::span<const PlannedUnit> packed = std::span(battle.plan->forces[0]).first(order.people.size());
        std::vector<const Unit*> back;
        for (std::size_t i = 0; i < packed.size(); i++) {
            const Unit* unit = findPerson(battle, static_cast<int>(i) + 1);
            if (unit) {
                back.push_back(unit);
                continue;
            }
            const Kit& lost = *packed[i].kit;
            result.used[Supply::Jammer] += lost.gear[Item::Jammer];
            result.used[Supply::Mortar60] += static_cast<int>(std::ranges::count(lost.extras, WeaponId::Mortar60));
        }
        const auto spent = [&](WeaponId weapon) { // they hand things to each other, so all of it counts together
            int left = 0;
            for (const PlannedUnit& unit : packed) left += unit.kit->ammo[weapon];
            for (const Unit* unit : back) left -= unit->ammo[weapon];
            return std::max(0, left);
        };
        for (const auto& [item, weapon] : {std::pair{Supply::M72, WeaponId::Law}, std::pair{Supply::Rpg7, WeaponId::Rpg}, std::pair{Supply::Javelin, WeaponId::Nlaw}, std::pair{Supply::Mortar60Rounds, WeaponId::Mortar60}}) result.used[item] = spent(weapon);
        const int magazines = spent(WeaponId::Ak) + spent(WeaponId::Pk);
        result.used[Supply::Ammunition] = std::min(order.stores[Supply::Ammunition], (magazines + CRATE - 1) / CRATE);
        int flown = 0;
        for (const PlannedUnit& unit : packed) flown += unit.kit->drones ? unit.kit->drones->count : 0;
        for (const Unit* unit : back) flown -= unit->drones;
        for (const Supply item : {Supply::FibreFpv, Supply::RadioFpv, Supply::HomeMadeFpv}) { // in the order in which they were given out
            result.used[item] = std::min(flown, order.stores[item]);
            flown -= result.used[item];
        }
    }

    bool isTheOfficer(const Unit& unit) const { return order.kind == KillOrCapture && unit.isTarget; }

    TargetFate fateOfTarget() const {
        if (std::ranges::any_of(prisonersOf(battle), [&](const Unit* prisoner) { return isTheOfficer(*prisoner); })) return TargetFate::Captured;
        return isTargetHit(battle) ? TargetFate::Killed : TargetFate::GotAway;
    }

    void takePrisoners() {
        for (const Unit* unit : prisonersOf(battle)) {
            const PrisonerRank rank = isTheOfficer(*unit) ? PrisonerRank::Officer : unit->skill <= RESERVIST ? PrisonerRank::Conscript : unit->skill <= SEASONED ? PrisonerRank::Soldier : PrisonerRank::Sergeant;
            const PrisonerRole role = isTheOfficer(*unit) ? PrisonerRole::Staff : unit->flies ? PrisonerRole::DronePilot : PrisonerRole::Rifle;
            result.prisoners.push_back({rank, role, static_cast<PrisonerNature>(between(rng, 0, 3))});
        }
    }

    /** Those that ours have driven off the map, and every one that stands there if the field is theirs. Whatever is destroyed is lost to him as well. */
    void takeVehicles() {
        std::vector<const Unit*> taken;
        for (const Unit& unit : battle.away) {
            if (unit.isTaken) taken.push_back(&unit);
        }
        int left = 0;
        for (const Unit& unit : battle.units) {
            if (!unit.isTaken && !unit.isParked) continue;
            if (holdsField(battle)) taken.push_back(&unit);
            else left++;
        }
        for (const Unit* vehicle : taken) result.taken.push_back({0, vehicle->kind, conditionOf(*vehicle)});
        result.vehiclesLost = std::min(order.enemy.vehicles, result.vehiclesLost + static_cast<int>(battle.plan->parked.size()) - left);
    }

    void tellWhatTheyShared() {
        for (const Shared& shared : battle.shared) {
            const bool isGood = shared.what == Shared::Covered;
            if (isGood || shared.what == Shared::NearlyHit) result.incidents.push_back({idOf(shared.by), idOf(shared.to), isGood}); // the others are in Fared::savedBy
        }
    }

    const Battle& battle;
    const BattleOrder& order;
    std::uint32_t rng;
    BattleResult result;
};

} // namespace

BattleResult resultOf(const Battle& battle, const BattleOrder& order) { return Account(battle, order).write(); }

} // namespace kombat::district
