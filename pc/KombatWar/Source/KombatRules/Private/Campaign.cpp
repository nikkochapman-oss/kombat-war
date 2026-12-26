#include "Kombat/Campaign.h"

#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

/** Soldiers can be recruited again and again; each vehicle comes only once. */
bool isUnique(KindId kind) { return !kindOf(kind).inf; }

template <class List, class Value> bool contains(const List& list, const Value& value) { return std::ranges::find(list, value) != std::ranges::end(list); }

bool isAtHeadquarters(const Campaign& campaign) { return !campaign.fighting && !campaign.over; }

bool hasGroundUnit(const Campaign& campaign) {
    return std::ranges::any_of(campaign.army, [](const Member& member) { return !kindOf(member.kind).air; });
}

// ── The army ──

/** Brings a crew up to its full number. */
NewCrew muster(Campaign& campaign, KindId kind, const std::vector<std::string>& crew = {}, std::optional<Trait> trait = {}) {
    std::set<std::string> taken(crew.begin(), crew.end());
    for (const Member& member : campaign.army) taken.insert(member.crew.begin(), member.crew.end());
    for (const SpareCrew& spare : campaign.crews) taken.insert(spare.crew.begin(), spare.crew.end());
    for (const Remembered& dead : campaign.wall) taken.insert(dead.name);
    std::uint32_t dice = campaign.seed + ++campaign.named * 7919u;
    return fillCrew(dice, Faction::UA, kind, taken, crew, trait);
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
    campaign.army.push_back({campaign.nid++, kind, what.hp, std::move(people.crew), people.trait, static_cast<int>(old.xp * known * NEW_VEHICLE_XP), what.drones ? what.drones->count : 0});
    if (isUnique(kind) && !contains(campaign.issued, kind)) campaign.issued.push_back(kind);
}

int dronesMissing(const Member& member) {
    const std::optional<DroneLoad>& load = kindOf(member.kind).drones;
    return load ? load->count - member.drones : 0;
}

// ── Into battle ──

Goal goalOf(const Mission& mission) {
    Goal goal;
    goal.x = mission.x;
    goal.z = mission.z;
    goal.r = mission.r;
    goal.name = mission.goalName;
    goal.win = mission.win;
    goal.limit = mission.limit;
    goal.holder = mission.holder;
    return goal;
}

/** Everything that newBattle needs to set up the next battle. */
Plan planBattle(const Campaign& campaign, const Map& map) {
    const Mission& mission = missionOf(campaign);
    Plan plan{mission.map, campaign.stage, {}, goalOf(mission), {}};
    if (!campaign.hunter) plan.absent.emplace_back(hunter().name);

    std::vector<KindId> kinds;
    for (const Member& member : campaign.army) kinds.push_back(member.kind);
    const std::vector<Start> starts = lineUp(map, kinds);
    for (std::size_t i = 0; i < starts.size(); i++) {
        const Member& member = campaign.army[i];
        plan.forces[0].push_back({starts[i], member.kind, static_cast<int>(rankOf(member.xp)), PlannedUnit::Veteran{member.id, member.hp, member.crew, member.trait, member.drones}});
    }
    for (const Start& start : lineUp(map, mission.enemy)) plan.forces[1].push_back({start, start.kind, mission.skill, {}});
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

/** What the battle has done to a unit that came back. */
void welcome(const Battle& battle, const Unit& unit, Member& member, Report& report) {
    const std::size_t before = rankOf(member.xp);
    if (unit.men.empty()) {
        member.hp = std::max(1.0, math::round(unit.hp));
    } else {
        member.crew.clear();
        for (std::size_t man = 0; man < unit.crew.size(); man++) {
            if (unit.men[man].hp > 0) member.crew.push_back(unit.crew[man]);
        }
        member.trait = unit.trait;
    }
    member.drones = unit.drones + (isFlying(battle, unit) ? 1 : 0); // the one in the air comes home too
    member.xp += XP.survived + (report.won ? XP.won : 0) + unit.kills * XP.kill;
    if (rankOf(member.xp) > before) report.promoted.push_back({member.crew[0], member.kind, rankOf(member.xp)});
}

void bringHome(Campaign& campaign, const Battle& battle, Report& report) {
    const std::vector<const Unit*> home = survivorsOf(battle, 0);
    std::vector<Member> army;
    for (Member& member : campaign.army) {
        const auto unit = std::ranges::find_if(home, [&](const Unit* other) { return other->uid == member.id; });
        if (unit == home.end()) {
            bury(campaign, battle, member, report);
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

std::vector<KindId> destroyedOf(const Mission& mission, const Battle& battle) {
    std::vector<KindId> left, destroyed;
    for (const Unit* unit : survivorsOf(battle, 1)) left.push_back(unit->kind);
    for (const KindId kind : mission.enemy) {
        const auto at = std::ranges::find(left, kind);
        if (at == left.end()) destroyed.push_back(kind);
        else left.erase(at);
    }
    return destroyed;
}

int pointsFor(const Campaign& campaign, const Report& report) {
    double bounty = 0;
    for (const KindId kind : report.destroyed) bounty += kindOf(kind).price * REWARD.bounty;
    const int reward = report.won ? REWARD.base + static_cast<int>(campaign.stage) * REWARD.perStage : REWARD.beaten;
    return static_cast<int>(math::round(bounty + reward));
}

/** On to the next battle, or the same one again, or the end. */
void advance(Campaign& campaign, bool won) {
    if (won) campaign.stage++;
    campaign.losses = won ? 0 : campaign.losses + 1;
    if (campaign.stage >= missions().size()) campaign.over = CampaignResult::Won;
    else if (campaign.losses >= LOSSES_ALLOWED) campaign.over = CampaignResult::Lost;
    else if (!hasGroundUnit(campaign)) campaign.points = std::max(campaign.points, LAST_RESERVE);
}

} // namespace

Campaign newCampaign(std::uint32_t seed) {
    Campaign campaign;
    campaign.seed = seed;
    campaign.points = START.points;
    for (const KindId kind : START.army) enlist(campaign, kind);
    return campaign;
}

const Mission& missionOf(const Campaign& campaign) { return missions()[std::min(campaign.stage, missions().size() - 1)]; }

std::size_t rankOf(int xp) {
    std::size_t best = 0;
    for (std::size_t rank = 0; rank < ranks().size(); rank++) {
        if (xp >= ranks()[rank].xp) best = rank;
    }
    return best;
}

const SpareCrew* nextCrew(const Campaign& campaign) {
    const auto best = std::ranges::max_element(campaign.crews, {}, &SpareCrew::xp);
    return best == campaign.crews.end() ? nullptr : &*best;
}

std::vector<KindId> offers(const Campaign& campaign) {
    std::vector<KindId> kinds;
    for (const auto [kind, from] : recruits()) {
        if (campaign.stage >= from && !(isUnique(kind) && contains(campaign.issued, kind))) kinds.push_back(kind);
    }
    return kinds;
}

Refusal whyNoRecruit(const Campaign& campaign, KindId kind) {
    if (!isAtHeadquarters(campaign)) return Refusal::NotNow;
    if (!contains(offers(campaign), kind)) return Refusal::NotOnOffer;
    if (campaign.army.size() >= ARMY_LIMIT) return Refusal::ArmyFull;
    return campaign.points < kindOf(kind).price ? Refusal::NotEnoughPoints : Refusal::Allowed;
}

bool recruit(Campaign& campaign, KindId kind) {
    if (whyNoRecruit(campaign, kind) != Refusal::Allowed) return false;
    campaign.points -= static_cast<int>(kindOf(kind).price);
    enlist(campaign, kind);
    return true;
}

double strengthOf(const Member& member) {
    const UnitKind& kind = kindOf(member.kind);
    return kind.men ? static_cast<double>(member.crew.size()) / kind.men : member.hp / kind.hp;
}

int repairCost(const Member& member) {
    const UnitKind& kind = kindOf(member.kind);
    const double damage = 1 - strengthOf(member);
    const int missing = dronesMissing(member);
    const double repairs = damage > 0 ? std::max(1.0, math::round(kind.price * REPAIR_SHARE * damage)) : 0;
    const double drones = missing ? std::ceil(missing * kindOf(kind.drones->kind).price) : 0;
    return static_cast<int>(repairs + drones);
}

bool repair(Campaign& campaign, int id) {
    const auto member = std::ranges::find(campaign.army, id, &Member::id);
    if (member == campaign.army.end() || !isAtHeadquarters(campaign)) return false;
    const int cost = repairCost(*member);
    if (cost == 0 || cost > campaign.points) return false;
    campaign.points -= cost;
    const UnitKind& kind = kindOf(member->kind);
    member->hp = kind.hp;
    if (kind.drones) member->drones = kind.drones->count;
    if (strengthOf(*member) < 1) {
        NewCrew people = muster(campaign, member->kind, member->crew, member->trait);
        member->crew = std::move(people.crew);
        member->trait = people.trait;
    }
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
    if (battle.over || !battle.plan) return std::nullopt;
    battle.orders.push_back(order::Retreat{});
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
    report.destroyed = destroyedOf(missionOf(campaign), battle);
    report.points = pointsFor(campaign, report);
    campaign.points += report.points;
    campaign.fighting.reset();
    const bool won = report.won;
    campaign.report = std::move(report);
    advance(campaign, won);
    return true;
}

} // namespace kombat
