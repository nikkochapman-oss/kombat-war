#include "Kombat/Campaign.h"

#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr std::size_t ARMY_LIMIT = 12;
constexpr int LOSSES_ALLOWED = 2;        // this many lost battles in a row end the campaign
constexpr int LAST_RESERVE = 8;          // points that a beaten army always gets, enough for two rifle squads
constexpr double REPAIR_SHARE = .5;      // a full repair costs this share of the price of a new one
constexpr double FAULT_REPAIR = .1;       // each thing that is broken counts as this share of the hull
constexpr double CREWMAN_PRICE = 1;       // for each new man in a vehicle
constexpr double NEW_VEHICLE_XP = .5;    // share of its experience that a crew can use in another vehicle
constexpr double NEW_SOLDIER_XP = .75;   // and of what a squad of six new people would leave of it
constexpr int START_POINTS = 8;
constexpr KindId START_ARMY[] = {KindId::T64, KindId::Mtlb, KindId::UaSquad, KindId::UaSquad, KindId::FpvTeam, KindId::LelekaTeam};

struct Reward {
    int base = 10, perStage = 2, beaten = 7;
    double bounty = .08;                 // share of the price of each enemy that is out of the fight
} constexpr REWARD;
struct Experience {
    int survived = 1, won = 1, kill = 2;
} constexpr XP;

/** What headquarters offers, after how many battles won. Vehicles of the other side were captured. */
struct Recruit {
    KindId kind{};
    std::size_t from = 0;
};
constexpr Recruit RECRUITS[] = {
    {KindId::UaSquad, 0}, {KindId::FpvTeam, 0}, {KindId::LelekaTeam, 1}, {KindId::Stugna, 1}, {KindId::Mtlb, 0}, {KindId::T64, 0}, {KindId::Bohdana, 1},
    {KindId::Btr, 2}, {KindId::Bradley, 2}, {KindId::Gepard, 3}, {KindId::Bmd4, 4}, {KindId::Msta, 5}, {KindId::T90, 6},
};

/** Soldiers can be recruited again and again; each vehicle comes only once. */
bool isUnique(KindId kind) { return !kindOf(kind).inf; }

template <class List, class Value> bool contains(const List& list, const Value& value) { return std::ranges::find(list, value) != std::ranges::end(list); }

bool isAtHeadquarters(const Campaign& campaign) { return !campaign.fighting && !campaign.over; }

bool hasGroundUnit(const Campaign& campaign) {
    return std::ranges::any_of(campaign.army, [](const Member& member) { return !kindOf(member.kind).air; });
}

// ── The commander ──

bool favours(const Perk& perk, KindId kind) { return !perk.branch || *perk.branch == branchOf(kind); }

Boost boostFor(const Campaign& campaign, KindId kind) {
    Boost boost;
    for (const Perk& perk : perksOf(campaign)) {
        if (favours(perk, kind)) boost = boost * perk.boost;
    }
    return boost;
}

/** Prices are whole points, and nothing is free. */
int rounded(double price) { return std::max(1, static_cast<int>(math::round(price))); }

/** Factor on repairs, new drones and parts for this kind of unit. */
double upkeepOf(const Campaign& campaign, KindId kind) {
    double factor = 1;
    for (const Perk& perk : perksOf(campaign)) factor *= favours(perk, kind) ? perk.upkeep : 1;
    return factor;
}

/** Drones that a team of this kind takes along. */
int loadOf(const Campaign& campaign, KindId kind) {
    if (!kindOf(kind).drones) return 0;
    int load = kindOf(kind).drones->count;
    for (const Perk& perk : perksOf(campaign)) load += favours(perk, kind) ? perk.drones : 0;
    return load;
}

// ── The army ──

/** Brings a crew up to its full number. */
NewCrew muster(Campaign& campaign, KindId kind, const std::vector<std::string>& crew = {}, std::optional<Trait> trait = {}) {
    std::set<std::string> taken(crew.begin(), crew.end());
    for (const Member& member : campaign.army) taken.insert(member.crew.begin(), member.crew.end());
    for (const SpareCrew& spare : campaign.crews) taken.insert(spare.crew.begin(), spare.crew.end());
    for (const Remembered& dead : campaign.wall) taken.insert(dead.name);
    std::uint32_t dice = campaign.seed + ++campaign.named * 7919u;
    return fillCrew(dice, Faction::UA, kindOf(kind), taken, crew, trait);
}

/** Takes the most experienced crew without a vehicle for one of this size. A smaller one leaves some of them behind. */
SpareCrew takeCrew(Campaign& campaign, std::size_t size) {
    const SpareCrew* next = nextCrew(campaign);
    if (!next) return {};
    const auto waiting = campaign.crews.begin() + (next - campaign.crews.data());
    SpareCrew crew = std::move(*waiting);
    campaign.crews.erase(waiting);
    if (crew.crew.size() > size) {
        const auto firstLeft = crew.crew.begin() + static_cast<std::ptrdiff_t>(size);
        campaign.crews.push_back({{std::make_move_iterator(firstLeft), std::make_move_iterator(crew.crew.end())}, {}, crew.xp});
        crew.crew.erase(firstLeft, crew.crew.end());
    }
    return crew;
}

void enlist(Campaign& campaign, KindId kind) {
    const UnitKind& what = kindOf(kind);
    const std::size_t size = what.jobs.size();
    const SpareCrew old = isUnique(kind) ? takeCrew(campaign, size) : SpareCrew{};
    const double known = static_cast<double>(old.crew.size()) / static_cast<double>(size); // share of the places that experienced people fill
    NewCrew people = muster(campaign, kind, old.crew, old.trait);
    campaign.army.push_back({campaign.nid++, kind, what.hp, std::move(people.crew), people.trait, static_cast<int>(old.xp * known * NEW_VEHICLE_XP), loadOf(campaign, kind), {}});
    if (isUnique(kind) && !contains(campaign.issued, kind)) campaign.issued.push_back(kind);
}

// ── Into battle ──

/** Puts a group of enemies down where it starts. */
std::vector<PlannedUnit> placeGroup(const Group& group, const std::vector<Start>& starts) {
    std::vector<PlannedUnit> units;
    for (const Start& start : starts) {
        PlannedUnit unit{start, start.kind, group.skill, {}, {}, false, {}};
        if (!kindOf(start.kind).inf) {
            for (const Upgrade upgrade : group.fitted) unit.fitted[upgrade] = true;
        }
        units.push_back(std::move(unit));
    }
    return units;
}

/** Lines up all groups that come together, so that none of them stands in the way of another. */
std::vector<PlannedUnit> deploy(const Mission& mission, const Map& map, int round, Post post) {
    std::vector<KindId> kinds;
    const auto isMeant = [&](const Group& group) { return group.round == round && group.post == post; };
    for (const Group& group : mission.enemy) {
        if (isMeant(group)) kinds.insert(kinds.end(), group.kinds.begin(), group.kinds.end());
    }
    const std::vector<Start> starts = post == Post::Goal ? digIn(map, mission.goal, kinds) : lineUp(map, kinds);
    std::vector<PlannedUnit> units;
    auto next = starts.begin();
    for (const Group& group : mission.enemy) {
        if (!isMeant(group)) continue;
        const auto end = next + static_cast<std::ptrdiff_t>(group.kinds.size());
        std::ranges::move(placeGroup(group, {next, end}), std::back_inserter(units));
        next = end;
    }
    return units;
}

/** Everything that newBattle needs to set up the next battle. */
Plan planBattle(const Campaign& campaign, const Map& map) {
    const Mission& mission = missionOf(campaign);
    Plan plan;
    plan.map = mission.map;
    plan.stage = campaign.stage;
    plan.goal = mission.goal;
    if (!campaign.hunter) plan.absent.emplace_back(hunter().name);

    std::vector<KindId> kinds;
    for (const Member& member : campaign.army) kinds.push_back(member.kind);
    const std::vector<Start> starts = lineUp(map, kinds);
    for (std::size_t i = 0; i < starts.size(); i++) {
        const Member& member = campaign.army[i];
        plan.forces[0].push_back({starts[i], member.kind, skillFor(member.xp), member.fitted, boostFor(campaign, member.kind), false, PlannedUnit::Veteran{member.id, member.hp, member.crew, member.trait, member.drones}});
    }
    for (const Post post : {Post::Home, Post::Goal}) std::ranges::move(deploy(mission, map, 1, post), std::back_inserter(plan.forces[1]));
    std::set<int> rounds;
    for (const Group& group : mission.enemy) rounds.insert(group.round);
    for (const int round : rounds) {
        if (round > 1) plan.waves.push_back({round, deploy(mission, map, round, Post::Home)});
    }
    return plan;
}

// ── Afterwards ──

/** Everyone of a side who is left, including squads inside vehicles. */
std::vector<const Unit*> survivorsOf(const Battle& battle, int side) {
    std::vector<const Unit*> survivors;
    for (const Unit& unit : battle.units) {
        if (unit.side != side) continue;
        survivors.push_back(&unit);
        for (const Unit& rider : unit.riders) survivors.push_back(&rider);
    }
    return survivors;
}

/** A unit that did not come back. Its crew may have got out, and waits for another vehicle. */
void bury(Campaign& campaign, const Battle& battle, const Member& member, Report& report) {
    const auto saved = std::ranges::find_if(battle.escaped, [&](const Escaped& crew) { return crew.side == 0 && crew.uid == member.id; });
    if (saved != battle.escaped.end()) {
        campaign.crews.push_back({saved->crew, saved->trait, member.xp});
        report.escaped.insert(report.escaped.end(), saved->crew.begin(), saved->crew.end());
    }
    report.lost.push_back(member.kind);
}

std::vector<std::string> livingCrew(const Unit& unit) {
    std::vector<std::string> crew;
    for (std::size_t man = 0; man < unit.crew.size(); man++) {
        if (unit.wounds[man] != Wound::Dead) crew.push_back(unit.crew[man]);
    }
    return crew;
}

/** What the battle has done to a unit that came back. */
void welcome(const Battle& battle, const Unit& unit, Member& member, Report& report) {
    const int before = skillFor(member.xp);
    if (unit.men.empty()) {
        const auto broken = static_cast<double>(std::ranges::count(unit.faults, true));
        member.hp = std::max(1.0, math::round(unit.hp - broken * FAULT_REPAIR * kindOf(unit).hp)); // the workshop sees to it, for a price
        member.crew = livingCrew(unit); // wounds heal until the next battle
        member.trait = unit.trait;
    } else {
        member.crew.clear();
        for (std::size_t man = 0; man < unit.crew.size(); man++) {
            if (unit.men[man].hp > 0) member.crew.push_back(unit.crew[man]);
        }
        member.trait = unit.trait;
    }
    member.drones = unit.drones + (isFlying(battle, unit) ? 1 : 0); // the one in the air comes home too
    member.xp += XP.survived + (report.won ? XP.won : 0) + unit.kills * XP.kill;
    if (skillFor(member.xp) > before) report.promoted.push_back({member.crew[0], member.kind, skillFor(member.xp)});
}

/** A vehicle that cannot move is lost with the ground it stands on. Its crew walks home. */
void leaveBehind(Campaign& campaign, const Unit& unit, const Member& member, Report& report) {
    const std::vector<std::string> crew = livingCrew(unit);
    campaign.crews.push_back({crew, unit.trait, member.xp});
    report.escaped.insert(report.escaped.end(), crew.begin(), crew.end());
    report.lost.push_back(member.kind);
}

void bringHome(Campaign& campaign, const Battle& battle, Report& report) {
    const std::vector<const Unit*> home = survivorsOf(battle, 0);
    std::vector<Member> army;
    for (Member& member : campaign.army) {
        const auto unit = std::ranges::find_if(home, [&](const Unit* other) { return other->uid == member.id; });
        if (unit == home.end()) {
            bury(campaign, battle, member, report);
        } else if (!report.won && (*unit)->faults[Fault::Drive]) {
            leaveBehind(campaign, **unit, member, report);
        } else {
            welcome(battle, **unit, member, report);
            army.push_back(std::move(member));
        }
    }
    campaign.army = std::move(army);
}

void rememberFallen(Campaign& campaign, const Battle& battle, Report& report) {
    for (const Fallen& dead : battle.fallen) {
        if (dead.side != 0) continue;
        campaign.wall.push_back({dead.name, dead.job, dead.kind, campaign.stage});
        report.fallen.push_back(dead.name);
    }
}

void followHunter(Campaign& campaign, const Battle& battle, Report& report) {
    const std::string_view name = hunter().name;
    if (std::ranges::any_of(battle.fallen, [&](const Fallen& dead) { return dead.name == name; })) {
        campaign.hunter = false;
        report.hunter = HunterFate::Dead;
    } else if (std::ranges::any_of(battle.escaped, [&](const Escaped& crew) { return contains(crew.crew, name); })) {
        report.hunter = HunterFate::Escaped;
    }
}

/** Enemies who came onto the field and are no longer there. */
std::vector<KindId> beatenIn(const Battle& battle) {
    std::vector<KindId> beaten;
    const auto add = [&](const std::vector<PlannedUnit>& units) {
        for (const PlannedUnit& unit : units) beaten.push_back(unit.kind);
    };
    add(battle.plan->forces[1]);
    for (const Wave& wave : battle.plan->waves) {
        if (wave.round <= battle.turn) add(wave.units);
    }
    for (const Unit* unit : survivorsOf(battle, 1)) {
        const auto at = std::ranges::find(beaten, unit->kind);
        if (at != beaten.end()) beaten.erase(at); // a drone in the air is not on the list
    }
    return beaten;
}

int pointsFor(const Campaign& campaign, const Report& report) {
    double bounty = 0;
    for (const KindId kind : report.beaten) bounty += kindOf(kind).price * REWARD.bounty;
    const int reward = report.won ? REWARD.base + static_cast<int>(campaign.stage) * REWARD.perStage : REWARD.beaten;
    return static_cast<int>(math::round(bounty + reward));
}

/** On to the next battle, or the same one again, or the end. */
void advance(Campaign& campaign, bool won) {
    if (won) {
        campaign.stage++;
        for (const Perk& perk : profileOf(campaign.profile).perks) {
            if (perk.from == campaign.stage) campaign.report->perks.push_back(perk.name);
        }
    }
    campaign.losses = won ? 0 : campaign.losses + 1;
    if (campaign.stage >= missions().size()) campaign.over = CampaignResult::Won;
    else if (campaign.losses >= LOSSES_ALLOWED) campaign.over = CampaignResult::Lost;
    else if (!hasGroundUnit(campaign)) campaign.points = std::max(campaign.points, LAST_RESERVE);
}

} // namespace

Campaign newCampaign(std::uint32_t seed, ProfileId profile) {
    Campaign campaign;
    campaign.seed = seed;
    campaign.profile = profile;
    campaign.points = START_POINTS;
    for (const KindId kind : START_ARMY) enlist(campaign, kind);
    enlist(campaign, profileOf(profile).brings);
    return campaign;
}

std::vector<Perk> perksOf(const Campaign& campaign) {
    std::vector<Perk> perks;
    std::ranges::copy_if(profileOf(campaign.profile).perks, std::back_inserter(perks), [&](const Perk& perk) { return campaign.stage >= perk.from; });
    return perks;
}

const Mission& missionOf(const Campaign& campaign) { return missions()[std::min(campaign.stage, missions().size() - 1)]; }

const SpareCrew* nextCrew(const Campaign& campaign) {
    const auto best = std::ranges::max_element(campaign.crews, {}, &SpareCrew::xp);
    return best == campaign.crews.end() ? nullptr : &*best;
}

std::vector<KindId> offers(const Campaign& campaign) {
    std::vector<KindId> kinds;
    for (const auto [kind, from] : RECRUITS) {
        if (campaign.stage >= from && !(isUnique(kind) && contains(campaign.issued, kind))) kinds.push_back(kind);
    }
    return kinds;
}

int priceOf(const Campaign& campaign, KindId kind) {
    double price = kindOf(kind).price;
    for (const Perk& perk : perksOf(campaign)) price *= favours(perk, kind) ? perk.price : 1;
    return rounded(price);
}

std::size_t armyLimit(const Campaign& campaign) {
    std::size_t limit = ARMY_LIMIT;
    for (const Perk& perk : perksOf(campaign)) limit += static_cast<std::size_t>(perk.room);
    return limit;
}

Refusal whyNoRecruit(const Campaign& campaign, KindId kind) {
    if (!isAtHeadquarters(campaign)) return Refusal::NotNow;
    if (!contains(offers(campaign), kind)) return Refusal::NotOnOffer;
    if (campaign.army.size() >= armyLimit(campaign)) return Refusal::ArmyFull;
    return campaign.points < priceOf(campaign, kind) ? Refusal::NotEnoughPoints : Refusal::Allowed;
}

bool recruit(Campaign& campaign, KindId kind) {
    if (whyNoRecruit(campaign, kind) != Refusal::Allowed) return false;
    campaign.points -= priceOf(campaign, kind);
    enlist(campaign, kind);
    return true;
}

double strengthOf(const Member& member) {
    const UnitKind& kind = kindOf(member.kind);
    return kind.men ? static_cast<double>(member.crew.size()) / kind.men : member.hp / kind.hp;
}

/** Share of a unit's people who are there. */
double mannedShare(const Member& member) { return static_cast<double>(member.crew.size()) / static_cast<double>(kindOf(member.kind).jobs.size()); }

int repairCost(const Campaign& campaign, const Member& member) {
    const UnitKind& kind = kindOf(member.kind);
    const double damage = 1 - strengthOf(member), upkeep = upkeepOf(campaign, member.kind);
    const int missing = loadOf(campaign, member.kind) - member.drones;
    const int repairs = damage > 0 ? rounded(kind.price * REPAIR_SHARE * damage * upkeep) : 0;
    const double recruits = kind.inf ? 0 : static_cast<double>(kind.jobs.size() - member.crew.size()) * CREWMAN_PRICE;
    const int people = recruits > 0 ? rounded(recruits * upkeep) : 0;
    const int drones = missing > 0 ? rounded(missing * kindOf(kind.drones->kind).price * upkeep) : 0;
    return repairs + people + drones;
}

bool repair(Campaign& campaign, int id) {
    const auto member = std::ranges::find(campaign.army, id, &Member::id);
    if (member == campaign.army.end() || !isAtHeadquarters(campaign)) return false;
    const int cost = repairCost(campaign, *member);
    if (cost == 0 || cost > campaign.points) return false;
    campaign.points -= cost;
    const UnitKind& kind = kindOf(member->kind);
    member->hp = kind.hp;
    member->drones = std::max(member->drones, loadOf(campaign, member->kind));
    if (const double left = mannedShare(*member); left < 1) {
        member->xp = static_cast<int>(member->xp * (left + (1 - left) * NEW_SOLDIER_XP)); // new people water down what a squad knows
        NewCrew people = muster(campaign, member->kind, member->crew, member->trait);
        member->crew = std::move(people.crew);
        member->trait = people.trait;
    }
    return true;
}

int priceOf(const Campaign& campaign, Upgrade upgrade) { return rounded(detailsOf(upgrade).price * upkeepOf(campaign, KindId::T64)); }

Refusal whyNoUpgrade(const Campaign& campaign, const Member& member, Upgrade upgrade) {
    if (!isAtHeadquarters(campaign)) return Refusal::NotNow;
    if (kindOf(member.kind).inf) return Refusal::OnlyForVehicles;
    if (member.fitted[upgrade]) return Refusal::AlreadyFitted;
    if (campaign.stage < detailsOf(upgrade).from) return Refusal::NotOnOffer;
    return campaign.points < priceOf(campaign, upgrade) ? Refusal::NotEnoughPoints : Refusal::Allowed;
}

bool fit(Campaign& campaign, int id, Upgrade upgrade) {
    const auto member = std::ranges::find(campaign.army, id, &Member::id);
    if (member == campaign.army.end() || whyNoUpgrade(campaign, *member, upgrade) != Refusal::Allowed) return false;
    campaign.points -= priceOf(campaign, upgrade);
    member->fitted[upgrade] = true;
    return true;
}

bool dismiss(Campaign& campaign, int id) {
    return isAtHeadquarters(campaign) && std::erase_if(campaign.army, [&](const Member& member) { return member.id == id; }) > 0;
}

bool canMarch(const Campaign& campaign) { return isAtHeadquarters(campaign) && hasGroundUnit(campaign); }

std::optional<Battle> march(Campaign& campaign, MapPtr map) {
    if (!canMarch(campaign) || !map || map->id != missionOf(campaign).map) return std::nullopt;
    campaign.fights++;
    const std::uint32_t seed = campaign.seed + campaign.fights * 7919u;
    campaign.fighting = seed ? seed : 1;
    campaign.report.reset();
    Plan plan = planBattle(campaign, *map);
    return newBattle(std::move(map), Faction::UA, *campaign.fighting, std::move(plan));
}

/** Leave a battle that cannot be won. The units that are left come home, but it counts as lost. */
std::optional<Outcome> doRetreat(Battle& battle) {
    if (battle.over || !battle.plan || battle.isBrokenOff) return std::nullopt;
    battle.orders.push_back(order::Retreat{});
    battle.isBrokenOff = true;
    if (battle.plan->sideBySide) return Outcome{}; // they have to walk
    battle.over = {1, Ending::Retreat};
    return Outcome{};
}

bool settle(Campaign& campaign, const Battle& battle) {
    if (!battle.over || !battle.plan || campaign.fighting != battle.seed) return false;
    Report report;
    report.stage = campaign.stage;
    report.won = battle.over->winner == 0;
    report.why = battle.over->why;
    bringHome(campaign, battle, report);
    rememberFallen(campaign, battle, report);
    followHunter(campaign, battle, report);
    report.beaten = beatenIn(battle);
    report.points = pointsFor(campaign, report);
    campaign.points += report.points;
    campaign.fighting.reset();
    const bool won = report.won;
    campaign.report = std::move(report);
    advance(campaign, won);
    return true;
}

} // namespace kombat
