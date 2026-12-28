// Lets a web page play the test battle by the C++ rules. Built with build.sh.
//
// "start hold 5" starts a battle: a mission by its key in TestBattle.h, and any number for the dice. The group takes along what
// was packed for that mission: "pack hold 3 nlaw 2" gives the third of them two of these, "suggest hold" goes back to what is
// suggested, and "kits hold" only looks. "operation" with an order from the campaign opens another battle and says which map it
// needs, "begin" starts it, and "result" is what came of it.
//
// The page writes a line of text into buffer(), calls run() with its length and reads the answer, JSON, from the address
// that run() returns; answer_length() tells how long it is. The commands are listed in run(). Grids go the other way as
// plain numbers: reach_grid() and light_grid() are arrays over all cells of the map.
//
// Nothing that the player must not know leaves this file: hidden enemies, how badly somebody is wounded, what is coming.
#include <set>
#include <string>

#include "Kombat/Drones.h"
#include "Kombat/Fires.h"
#include "Kombat/Leaving.h"
#include "Kombat/Listening.h"
#include "Kombat/TestBattle.h"
#include "Operation.h"
#include "Rules.h"
#include "Talk.h"

using namespace kombat;

namespace {

constexpr std::size_t BUFFER = 1 << 20;
char input[BUFFER];
std::string answer;
EnumArray<MapId, MapPtr> maps;
Battle battle;
TestMission mission{};
Operation operation;               // of the campaign, if it is one of those that is fought
std::vector<Person> group;         // who fights in this battle, by uid from 1
EnumArray<TestMission, std::vector<Kit>> packed; // for each mission. Nothing yet means what is suggested
decltype(Battle::units) before; // the units as they were before the order that is being told
Commander allies(Commander::Whose::Allies), enemy;
Grid<float> reachCost(static_cast<float>(NO_WAY));
Grid<std::uint8_t> light(0);

constexpr std::size_t BEARINGS_SHOWN = 4; // the newest. More of them would cover the map
constexpr double WITHIN_CALL = 12; // metres within which the page offers to hand somebody something

// ── The state ──

/** Ranks are named for whole units: "Veterans". One person is a veteran. */
std::string_view rankNameOf(int skill) {
    std::string_view name = rankAt(skill).name;
    if (name.ends_with('s')) name.remove_suffix(1);
    return name;
}

bool isVisible(const Unit& unit) { return unit.side == 0 || battle.over || seen(battle, 0, unit); }

std::string_view keyOfAlert(Alert alert) {
    switch (alert) {
        case Alert::Ready: return "ready";
        case Alert::Covering: return "covering";
        case Alert::Reloading: return "reloading";
        case Alert::HoldingFire: return "holding";
        case Alert::Spent: return "spent";
    }
    return "";
}

void write(Json& json, const Sector& sector) { json.open('{').pair("face", sector.face).pair("half", sector.half).pair("reach", sector.reach).pair("shots", sector.shots).pair("final", sector.isFinal).close('}'); }

void writePath(Json& json, const std::vector<Point>& path) {
    json.open('[');
    for (const Point at : path) json.open('[').value(at.x).value(at.z).close(']');
    json.close(']');
}

void write(Json& json, const Unit& unit) {
    json.open('{').pair("id", unit.id).pair("side", unit.side).pair("kind", keyOf(unit.kind)).at(unit).pair("face", unit.face).pair("aim", unit.aim);
    json.pair("name", unit.crew.empty() ? "" : std::string_view(unit.crew[0])).pair("rank", rankNameOf(unit.skill)).pair("allied", unit.isAllied).pair("unarmed", unit.isUnarmed).pair("waiting", unit.isAllied && !unit.isUnarmed && !battle.call);
    json.pair("uid", unit.uid.value_or(0)).pair("alert", keyOfAlert(alertOf(battle, unit))).pair("loud", unit.loud).pair("flying", isFlying(battle, unit));
    if (isSoldier(unit)) json.pair("posture", keyOf(unit.posture)).pair("pressure", unit.pressure).pair("pinned", isPinned(unit)).pair("hurt", unit.isHurt).pair("givenUp", unit.hasGivenUp).pair("wild", unit.wild);
    if (unit.men.empty()) {
        json.pair("hp", unit.hp / kindOf(unit).hp).key("faults").open('[');
        for (const Fault fault : {Fault::Drive, Fault::Sights, Fault::Gun}) {
            if (unit.faults[fault]) json.value(detailsOf(fault).name);
        }
        json.close(']');
    }
    if (unit.sector) write(json.key("sector"), *unit.sector);
    if (unit.side == 0) {
        if (usesPoints(unit)) json.pair("points", unit.points).pair("pool", poolOf(unit)).pair("load", loadOf(unit)).pair("plates", unit.plates);
        json.pair("left", unit.left).pair("main", unit.main).pair("bonus", unit.bonus).pair("carrying", unit.carrying).pair("drones", unit.drones).pair("pilot", unit.pilot);
        json.pair("holdsFire", unit.holdsFire).pair("kills", unit.kills);
        json.pair("jamming", unit.isJamming).pair("flies", unit.flies ? keyOf(*unit.flies) : "");
        json.key("extras").open('[');
        for (const WeaponId id : unit.extras) json.value(keyOf(id));
        json.close(']');
        if (isOffTheLeash(unit)) writePath(json.key("charge"), chargeOf(battle, unit).path);
    }
    json.close('}');
}

std::string_view keyOfFate(Fate fate) {
    switch (fate) {
        case Fate::Unhurt: return "unhurt";
        case Fate::LightWound: return "light";
        case Fate::SeriousWound: return "serious";
        case Fate::Crippled: return "crippled";
        case Fate::Dead: return "dead";
        case Fate::Missing: return "missing";
    }
    return "";
}

std::string_view keyOfEnding(Ending ending) {
    switch (ending) {
        case Ending::Wiped: return "wiped";
        case Ending::Goal: return "goal";
        case Ending::Broken: return "broken";
        case Ending::Away: return "away";
        case Ending::Time: return "time";
        case Ending::Retreat: return "retreat";
    }
    return "";
}

/** What gives the enemy's drones and their pilots away: drones that are heard, where they took off, and the threads that some of them leave. */
void writeClues(Json& json) {
    json.key("heard").open('[');
    for (const Heard& heard : heardBy(battle, 0)) {
        const Unit &drone = *findUnit(std::as_const(battle), heard.drone), &listener = *findUnit(std::as_const(battle), heard.by);
        json.open('{').pair("id", heard.drone).at(listener).pair("name", listener.crew[0]).pair("face", heard.face).pair("close", heard.isClose).pair("attack", !kindOf(drone).weapons.empty()).pair("seen", isVisible(drone)).close('}');
    }
    json.close(']').key("bearings").open('[');
    std::vector<Bearing> ours;
    std::ranges::copy_if(battle.bearings, std::back_inserter(ours), [](const Bearing& bearing) { return bearing.side == 0; });
    for (std::size_t i = ours.size() - std::min(ours.size(), BEARINGS_SHOWN); i < ours.size(); i++) json.open('{').at(ours[i]).pair("face", ours[i].face).pair("half", ours[i].half).pair("reach", ours[i].reach).pair("round", ours[i].round).close('}');
    json.close(']').key("threads").open('[');
    for (const Thread& thread : battle.threads) {
        for (std::size_t piece = 1; piece < thread.found.size() && thread.side == 1; piece++) {
            if (thread.found[piece] && thread.found[piece - 1]) writePath(json, {pieceOf(thread, piece - 1), pieceOf(thread, piece)});
        }
    }
    json.close(']');
}

void writeState(Json& json) {
    json.open('{').pair("turn", battle.turn).pair("side", battle.side).pair("held", battle.hold[1]).pair("holding", battle.hold[0]).pair("canHold", canHoldGoal(battle));
    json.pair("mission", operation.isOpen() ? operation.name() : keyOf(mission)).pair("mayLeave", mayLeave(battle)).pair("brokenOff", battle.isBrokenOff);
    if (mission == TestMission::Assault && !operation.isOpen()) {
        const Side1Tally enemies = tallyOfSide1(battle);
        json.pair("beaten", enemies.sent - enemies.left);
    }
    json.key("away").open('[');
    for (const Unit& unit : battle.away) json.open('{').pair("uid", unit.uid.value_or(0)).pair("kills", unit.kills).close('}');
    json.close(']').key("units").open('[');
    for (const Unit& unit : battle.units) {
        if (isVisible(unit)) write(json, unit);
    }
    json.close(']').key("casualties").open('[');
    for (const Casualty& casualty : battle.casualties) {
        json.open('{').pair("id", casualty.id).pair("uid", casualty.uid).pair("name", casualty.name).pair("kind", keyOf(casualty.kind)).at(casualty);
        const bool isStillSought = isSought(battle, casualty) && !isErrandDone(battle); // nobody knows yet how he is
        if (isStillSought) json.pair("sought", true);
        json.pair("dead", casualty.severity == Severity::Deadly && !isStillSought).pair("stable", casualty.isStable).pair("safe", casualty.isSafe).pair("collected", casualty.isCollected).pair("carrier", casualty.carrier).close('}');
    }
    json.close(']').key("smokes").open('[');
    for (const Smoke& smoke : battle.smokes) json.open('{').at(smoke).pair("r", smoke.r).pair("ttl", smoke.rounds).close('}');
    json.close(']').key("wrecks").open('[');
    for (const Wreck& wreck : battle.wrecks) json.open('{').at(wreck).pair("kind", keyOf(wreck.kind)).pair("face", wreck.face).close('}');
    json.close(']').key("works").open('[');
    for (const Work& work : battle.works) json.open('{').at(work).pair("kind", keyOf(work.kind)).pair("r", detailsOf(work.kind).r).pair("left", work.left).close('}');
    json.close(']').key("points").open('[');
    for (const CollectionPoint& point : battle.collectionPoints) json.open('{').at(point).pair("rear", point.isRear).close('}');
    json.close(']');
    writeClues(json);
    json.key("fires").open('['); // that ours have called and that are still to fall
    for (const FireMission& fire : battle.missions) {
        if (fire.side == 0) json.open('{').at(fire.laying.at).pair("name", detailsOf(fire.battery).he.shortName).pair("rounds", fire.due - battle.turn).pair("salvos", fire.salvos).close('}');
    }
    json.close(']');
    if (battle.call) json.key("call").open('{').pair("kind", static_cast<int>(battle.call->kind)).at(battle.call->at).close('}');
    if (battle.over) {
        json.key("over").open('{').pair("won", battle.over->winner == 0).pair("why", keyOfEnding(battle.over->why));
        json.key("fates").open('[');
        for (std::size_t i = 1; i <= group.size(); i++) json.value(keyOfFate(fateOf(battle, static_cast<int>(i))));
        json.close(']').close('}');
    }
    json.close('}');
}

// ── Everything that stays the same ──

void write(Json& json, const Weapon& weapon, bool isCarried) {
    json.open('{').pair("id", keyOf(weapon.id)).pair("name", weapon.name).pair("short", weapon.shortName).pair("tip", weapon.tip).pair("icon", keyOf(weapon.icon)).pair("slot", keyOf(weapon.slot));
    json.pair("range", weapon.range).pair("min", weapon.min).pair("area", weapon.area).pair("smoke", weapon.clouds > 0).pair("arc", weapon.arc).pair("top", weapon.top).pair("shots", weapon.shots).pair("suicide", weapon.suicide);
    json.pair("points", weapon.points).pair("magazine", weapon.magazine).key("modes").open('[');
    for (const FireMode mode : {FireMode::Snap, FireMode::Burst, FireMode::Aimed}) {
        if (!isCarried || !hasMode(weapon, mode)) continue;
        const Weapon way = inMode(weapon, mode);
        json.open('{').pair("id", keyOf(mode)).pair("name", detailsOf(mode).name).pair("tip", detailsOf(mode).tip).pair("points", way.points).pair("shots", way.shots).close('}');
    }
    json.close(']').key("rings").open('[');
    if (weapon.blast) json.value(weapon.blast->lethal).value(weapon.blast->severe).value(weapon.blast->light);
    json.close(']').close('}');
}

/** Weapons as they are in the hands of somebody who does not have them by trade. */
void writeExtras(Json& json) {
    json.key("extras").open('{');
    for (std::size_t i = 0; i < COUNT_OF<WeaponId>; i++) {
        const auto id = static_cast<WeaponId>(i);
        if (const Weapon* weapon = anyWeapon(id)) write(json.key(keyOf(id)), *weapon, true);
    }
    json.close('}');
}

void writeBook(Json& json) {
    json.open('{').key("kinds").open('{');
    for (std::size_t i = 0; i < COUNT_OF<KindId>; i++) {
        const UnitKind& kind = kindOf(static_cast<KindId>(i));
        json.key(keyOf(kind.id)).open('{').pair("name", kind.name).pair("type", kind.type).pair("text", kind.description).pair("faction", kind.faction == Faction::UA ? "UA" : "RU");
        json.pair("soldier", kind.men == 1).pair("air", kind.air).pair("size", kind.size).key("weapons").open('[');
        for (const Weapon& weapon : kind.weapons) write(json, weapon, kind.men == 1);
        json.close(']').close('}');
    }
    json.close('}');
    writeExtras(json);
    json.key("sky").open('{').pair("weather", keyOf(battle.conditions.weather)).pair("isNight", operation.isOpen() && operation.isNight()).close('}');
    json.pair("jammer", JAMMER_REACH).key("people").open('[');
    for (const Person& person : group) {
        json.open('{').pair("kind", keyOf(person.kind)).pair("name", person.name).pair("rank", rankNameOf(person.skill)).pair("story", person.story).key("traits").open('[');
        for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
            const auto trait = static_cast<SoldierTrait>(i);
            if (person.traits[trait]) json.open('{').pair("name", detailsOf(trait).name).pair("tip", detailsOf(trait).tip).close('}');
        }
        json.close(']').close('}');
    }
    json.close(']').key("postures").open('[');
    for (const Posture posture : {Posture::Stand, Posture::Crouch, Posture::Prone}) json.open('{').pair("id", keyOf(posture)).pair("name", detailsOf(posture).name).pair("tip", detailsOf(posture).tip).close('}');
    json.close(']').key("goal").open('{').pair("name", battle.goal.name).at(battle.goal).pair("r", battle.goal.r).pair("limit", battle.goal.limit).pair("hold", battle.goal.win[1]).pair("take", battle.goal.win[0]).close('}');
    const Area area = areaOf(battle);
    json.key("area").open('{').pair("left", area.left).pair("top", area.top).pair("right", area.right).pair("bottom", area.bottom).close('}').close('}');
}

// ── Events ──

/** Turns what happened into what the player sees of it. */
class EventWriter {
public:
    explicit EventWriter(Json& into) : json(into) {}

    void operator()(const event::Moved& moved) {
        const Unit* unit = findUnit(std::as_const(battle), moved.unit);
        if (!unit) { // it did not survive the way
            const auto lost = std::ranges::find(before, moved.unit, &Unit::id);
            if (lost == before.end()) return;
            unit = &*lost;
        }
        const auto isInSight = [&](Point at) { return unit->side == 0 || wouldSee(*unit, at); };
        if (std::ranges::none_of(moved.path, isInSight)) return;
        json.open('{').pair("t", "move").pair("id", moved.unit);
        write(json.key("unit"), *unit);
        writePath(json.key("path"), moved.path);
        json.key("seen").open('[');
        for (const Point at : moved.path) json.value(isInSight(at));
        json.close(']').close('}');
    }
    void operator()(const event::Said& said) {
        static constexpr std::string_view WORDS[] = {"Way blocked", "Contact!", "Bounced", "Missed", "Off course"};
        json.open('{').pair("t", "say").pair("text", WORDS[static_cast<std::size_t>(said.note)]).pair("id", said.unit).at(said.at).close('}');
    }
    void operator()(const event::Shot& shot) {
        json.open('{').pair("t", "shot").pair("id", shot.unit).pair("kind", keyOf(shot.kind)).pair("weapon", keyOf(shot.weapon)).at(shot.at).key("from").open('{').at(shot.from).close('}');
        json.pair("hit", shot.hit).pair("reaction", shot.reaction).pair("air", shot.atDrone).pair("quick", shot.quick).pair("shotDown", shot.shotDown).pair("astray", shot.astray).close('}');
    }
    void operator()(const event::Smoke& smoke) { json.open('{').pair("t", "smoke").pair("id", smoke.unit).at(smoke.at).pair("r", smoke.r).close('}'); }
    void operator()(const event::Blast& blast) { json.open('{').pair("t", "blast").at(blast.at).key("rings").open('[').value(blast.rings.lethal).value(blast.rings.severe).value(blast.rings.light).close(']').close('}'); }
    void operator()(const event::Hurt& hurt) { json.open('{').pair("t", "hurt").pair("id", hurt.unit).pair("amount", hurt.amount).at(hurt.at).close('}'); }
    void operator()(const event::Down& down) { json.open('{').pair("t", "down").pair("id", down.unit).pair("name", down.name).close('}'); }
    void operator()(const event::Broken& broken) { json.open('{').pair("t", "broken").pair("id", broken.unit).pair("text", detailsOf(broken.fault).name).close('}'); }
    void operator()(const event::Exploded& exploded) { json.open('{').pair("t", "explode").pair("id", exploded.unit).at(exploded.at).close('}'); }
    void operator()(const event::Abandoned& left) { json.open('{').pair("t", "abandon").pair("id", left.unit).at(left.at).close('}'); }
    void operator()(const event::Dead& dead) { json.open('{').pair("t", "dead").pair("id", dead.unit).pair("kind", keyOf(dead.kind)).pair("side", dead.side).at(dead.at).close('}'); }
    void operator()(const event::Launched& launched) {
        const Unit* drone = findUnit(std::as_const(battle), launched.drone);
        if (drone && isVisible(*drone)) json.open('{').pair("t", "launch").pair("id", launched.drone).close('}');
    }
    void operator()(const event::Recalled& recalled) { json.open('{').pair("t", "recall").pair("id", recalled.drone).close('}'); }
    void operator()(const event::Posed& posed) { json.open('{').pair("t", "pose").pair("id", posed.unit).close('}'); }
    void operator()(const event::Reacted& reacted) {
        const Unit* unit = findUnit(std::as_const(battle), reacted.unit);
        if (!unit || !isVisible(*unit)) return; // he must not give away that he is there
        json.open('{').pair("t", "react").pair("id", reacted.unit).pair("what", keyOf(reacted.instinct)).close('}');
    }
    void operator()(const event::OffTheLeash& wild) { json.open('{').pair("t", "wild").pair("id", wild.unit).close('}'); }
    void operator()(const event::CalledBack& back) { json.open('{').pair("t", "calledback").pair("id", back.unit).pair("turns", back.turns).close('}'); }
    void operator()(const event::Stopped& stopped) { json.open('{').pair("t", "stopped").pair("id", stopped.unit).close('}'); }
    void operator()(const event::Grazed& grazed) { json.open('{').pair("t", "graze").pair("id", grazed.unit).close('}'); }
    void operator()(const event::Suppressed& fire) { json.open('{').pair("t", "suppress").pair("id", fire.unit).pair("weapon", keyOf(fire.weapon)).at(fire.at).close('}'); }
    void operator()(const event::Aid& aid) {
        static constexpr std::string_view WHAT[] = {"down", "treated", "failed", "lifted", "setdown", "collected", "safe", "died"};
        json.open('{').pair("t", "aid").pair("what", WHAT[static_cast<std::size_t>(aid.kind)]).pair("id", aid.casualty).pair("by", aid.by).pair("name", aid.name).at(aid.at).close('}');
    }
    void operator()(const event::Established& point) { json.open('{').pair("t", "established").pair("id", point.unit).at(point.at).close('}'); }
    void operator()(const event::Overrun& point) { json.open('{').pair("t", "overrun").at(point.at).close('}'); }
    void operator()(const event::Jamming& jammer) { json.open('{').pair("t", "jamming").pair("id", jammer.unit).pair("on", jammer.on).close('}'); }
    void operator()(const event::DangerClose& danger) {
        json.open('{').pair("t", "dangerclose").pair("id", danger.unit).at(danger.at).pair("battery", keyOf(danger.battery)).pair("carried", danger.battery == BatteryId::Mortar60).key("names").open('[');
        bool isNearAllies = false;
        for (const int id : danger.inside) {
            const Unit& own = *findUnit(std::as_const(battle), id);
            if (own.isAllied) isNearAllies = true;
            else json.value(std::string_view(own.crew[0]));
        }
        json.close(']').pair("allies", isNearAllies).close('}');
    }
    void operator()(const event::FireCalled& call) {
        const Unit* unit = findUnit(std::as_const(battle), call.unit);
        if (unit && unit->side == 0) json.open('{').pair("t", "firecalled").pair("id", call.unit).pair("carried", call.battery == BatteryId::Mortar60).at(call.at).pair("rounds", call.rounds).close('}');
    }
    void operator()(const event::Incoming& fire) { json.open('{').pair("t", "incoming").at(fire.at).pair("name", detailsOf(fire.battery).he.shortName).close('}'); }
    void operator()(const event::Round&) { json.open('{').pair("t", "round").close('}'); }
    /** The view needs no word of the rest, or finds it in the state. */
    template <class Other> void operator()(const Other&) {}

private:
    static bool wouldSee(const Unit& unit, Point at) {
        Unit there = unit;
        there.x = at.x;
        there.z = at.z;
        return seen(battle, 0, there);
    }
    Json& json;
};

void writeOutcome(Json& json, const std::optional<Outcome>& outcome) {
    json.open('{').pair("ok", outcome.has_value()).key("events").open('[');
    if (outcome) {
        EventWriter writer(json);
        for (const Event& event : outcome->events) std::visit(writer, event);
    }
    json.close(']').key("state");
    writeState(json);
    json.close('}');
}

// ── What can be done ──

/** What he could give to people close by who are short of it. */
void writeHandovers(Json& json, const Unit& unit) {
    json.key("handovers").open('[');
    for (const Unit& to : battle.units) {
        if (!isSoldier(unit) || !isSoldier(to) || !isOurs(to) || to.id == unit.id || gap(unit, to) > WITHIN_CALL) continue;
        for (const Weapon* weapon : weaponsOf(to)) {
            if (unit.ammo[weapon->id] == 0 || to.ammo[weapon->id] >= std::max(1, kitOf(to.kind).ammo[weapon->id])) continue;
            json.open('{').pair("to", to.id).pair("name", to.crew[0]).pair("weapon", keyOf(weapon->id)).pair("short", weapon->shortName).pair("why", describe(whyNoHandover(unit, to, weapon->id))).close('}');
        }
    }
    json.close(']');
}

/** People off the leash whom a leader could call back. */
void writeRunaways(Json& json, const Unit& unit) {
    json.key("runaways").open('[');
    for (const Unit& other : battle.units) {
        if (unit.leads && isOffTheLeash(other)) json.open('{').pair("id", other.id).pair("name", other.crew[0]).pair("why", describe(whyNoCallingBack(battle, unit, other))).close('}');
    }
    json.close(']');
}

/** Fire that falls from above: with the mortar that he carries, and with the guns behind the map if he has a radio to call them. */
void writeCalls(Json& json, const Unit& unit) {
    json.key("calls").open('[');
    for (const BatteryId id : {BatteryId::Mortar60, BatteryId::Mortars82, BatteryId::Howitzers155}) {
        const Battery& battery = detailsOf(id);
        const bool isCarried = id == BatteryId::Mortar60;
        const auto support = std::ranges::find_if(battle.support, [&](const Support& other) { return other.side == 0 && other.battery == id; });
        const Unit* voice = kindOf(unit).air ? findUnit(std::as_const(battle), unit.pilot) : &unit;
        if (isCarried ? !weaponOf(unit, battery.he.id) : support == battle.support.end() || !voice || !voice->gear[Item::Radio]) continue;
        for (const bool isSmoke : {false, true}) {
            const Weapon& shell = isSmoke ? battery.smoke : battery.he;
            const bool isRunning = std::ranges::any_of(battle.missions, [&](const FireMission& fire) { return fire.battery == id && fire.laying.observer == voice->id; });
            json.open('{').pair("battery", keyOf(id)).pair("smoke", isSmoke).pair("carried", isCarried).pair("running", isRunning).pair("short", shell.shortName).pair("tip", isSmoke ? shell.tip : battery.tip);
            json.pair("left", isCarried ? unit.ammo[shell.id] : support->missions).pair("points", usesPoints(unit) ? fireCallCost(battle, unit, id, isSmoke) : 0);
            json.pair("why", describe(whyNoFireCall(battle, unit, id, isSmoke))).close('}');
        }
    }
    json.close(']');
    if (const Refusal refusal = whyNoCeaseFire(battle, unit); refusal != Refusal::NotNow) json.pair("cease", describe(refusal));
}

void writeOptions(Json& json, const Unit& unit) {
    const auto reason = [&](std::string_view name, Refusal refusal, const Weapon* weapon = nullptr) { json.pair(name, describe(refusal, weapon)); };
    json.open('{').key("weapons").open('[');
    for (const Weapon* carried : weaponsOf(unit)) {
        const Weapon& weapon = *carried;
        if (weapon.called) continue;
        json.open('{').pair("id", keyOf(weapon.id)).pair("ammo", weapon.ammo ? unit.ammo[weapon.id] : -1);
        if (weapon.magazine) json.pair("loaded", unit.loaded[weapon.id]).pair("magazines", unit.ammo[weapon.id]).pair("full", unit.loaded[weapon.id] == weapon.magazine).pair("reload", describe(whyNoReload(unit, weapon))).pair("reloadCost", reloadCost(unit, weapon));
        reason("why", whyNoWeapon(unit, weapon), &weapon);
        json.key("modes").open('[');
        for (const FireMode mode : {FireMode::Snap, FireMode::Burst, FireMode::Aimed}) {
            if (isSoldier(unit) && hasMode(weapon, mode)) json.value(describe(whyNoWeapon(unit, inMode(weapon, mode)), &weapon));
        }
        json.close(']');
        reason("sector", whyNoSector(unit, weapon, false), &weapon);
        reason("final", whyNoSector(unit, weapon, true), &weapon);
        reason("suppress", whyNoSuppression(battle, unit, weapon, unit), &weapon); // the aim is not known yet, so it asks about his own feet
        json.pair("suppresses", smallArmOf(weapon).has_value() && weapon.slot == WeaponSlot::Main && isSoldier(unit)).close('}');
    }
    json.close(']').key("postures").open('[');
    for (const Posture posture : {Posture::Stand, Posture::Crouch, Posture::Prone}) json.value(describe(whyNoPosture(unit, posture)));
    json.close(']').key("aid").open('[');
    for (const Casualty& casualty : battle.casualties) {
        if (casualty.severity == Severity::Deadly || casualty.isSafe || gap(casualty, unit) > 30) continue;
        json.open('{').pair("id", casualty.id).pair("name", casualty.name);
        reason("treat", whyNoTreatment(battle, unit, casualty));
        json.pair("collected", casualty.isCollected);
        reason("lift", whyNoLift(battle, unit, casualty));
        json.close('}');
    }
    json.close(']');
    writeHandovers(json, unit);
    writeRunaways(json, unit);
    writeCalls(json, unit);
    if (unit.gear[Item::Jammer]) reason("jam", whyNoJamming(unit, !unit.isJamming));
    reason("dig", whyNoDigging(battle, unit));
    reason("launch", whyNoLaunch(battle, unit));
    reason("establish", whyNoCollectionPoint(battle, unit));
    if (isSoldier(unit)) {
        json.key("costs").open('{').pair("pose", costOf(unit, Deed::Pose)).pair("treat", costOf(unit, Deed::Treat)).pair("lift", costOf(unit, Deed::Lift)).pair("launch", costOf(unit, Deed::Launch)).pair("establish", costOf(unit, Deed::Establish)).pair("handover", costOf(unit, Deed::HandOver)).pair("jam", costOf(unit, Deed::Jam)).close('}');
    }
    if (unit.pilot) reason("recall", whyNoRecall(battle, unit));
    json.close('}');
}

void writeForecast(Json& json, const Unit& unit, const Weapon& weapon, const Target& target) {
    const Forecast result = forecast(battle, unit, weapon, target);
    json.open('{').pair("why", describe(result.why, &weapon)).pair("p", result.p.value_or(-1)).pair("shots", weapon.shots).pair("dmg", result.dmg).pair("kill", result.kill).pair("men", result.men);
    if (result.plate) json.pair("plate", *result.plate == Plate::Front ? "front" : *result.plate == Plate::Side ? "side" : *result.plate == Plate::Rear ? "rear" : "roof");
    if (target.unit && isSoldier(*target.unit)) json.pair("cover", coverFrom(battle, target, unit, target.unit->posture));
    json.key("own").open('[');
    for (const Harm& harm : result.own) json.value(harm.unit->id);
    json.close(']').pair("foes", result.foes.size()).close('}');
}

/** Who would watch the fire on a place, how near the first rounds would be, and whether he has seen some fall there already. */
void writeFireForecast(Json& json, const Unit& unit, BatteryId id, bool isSmoke, Point at) {
    const Battery& battery = detailsOf(id);
    const Weapon& shell = isSmoke ? battery.smoke : battery.he;
    const Unit* observer = observerFor(battle, unit, id, at);
    json.open('{').pair("why", describe(whyNoFireCall(battle, unit, id, isSmoke, at))).pair("min", battery.min).pair("range", battery.range).pair("cloud", shell.cloudR);
    json.pair("observer", observer ? std::string_view(observer->crew[0]) : "").pair("byAlly", observer && observer->isAllied).pair("error", observer ? errorOf(battle, *observer, at) : 0.0).pair("corrects", isCorrection(battle, unit, id, at)).key("rings").open('[');
    if (shell.blast) json.value(shell.blast->lethal).value(shell.blast->severe).value(shell.blast->light);
    json.close(']').pair("own", isSmoke ? 0 : dangerClose(battle, unit, id, at).size()).close('}');
}

/** Would somebody who lies still there be found by a camera only from close by? Asked while an enemy drone is about. */
bool isHardToSeeFromAbove(const Unit& unit, Point at) {
    Unit lying = unit, camera;
    lying.posture = Posture::Prone;
    lying.moved = lying.loud = false;
    camera.kind = KindId::Quad;
    const Point open = {1, 1}; // the corner of the map is a field
    return shownWithin(battle, camera, lying, at) < shownWithin(battle, camera, lying, open);
}

void writeRoute(Json& json, const Unit& unit, Point to) {
    const std::optional<Route> path = isInArea(battle, to) && whyNoDriving(unit) == Refusal::Allowed ? route(battle, unit, flood(battle, unit, unit.left), to) : std::nullopt;
    writePath(json.open('{').key("path"), path ? path->points : std::vector<Point>{});
    json.pair("cost", path ? path->cost : 0.0).pair("left", unit.left).pair("points", path && unit.left > 0 ? path->cost / unit.left * unit.points : 0.0).key("danger").open('[');
    if (path) {
        std::set<int> danger; // enemies who could fire at some place along the way
        for (std::size_t i = 1; i < path->points.size(); i++) {
            const Point a = path->points[i - 1], b = path->points[i];
            for (const double t : {.34, .67, 1.0}) {
                for (const int id : whoCovers(battle, 0, {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t})) danger.insert(id);
            }
        }
        for (const int id : danger) json.value(id);
    }
    json.close(']');
    if (path && isSoldier(unit)) {
        const Point end = path->points.back();
        double cover = -1;
        double nearest = 1e9;
        for (const Unit& foe : battle.units) { // cover from the nearest enemy in sight
            if (foe.side == 0 || kindOf(foe).air || gap(foe, end) >= nearest || !seen(battle, 0, foe)) continue;
            nearest = gap(foe, end);
            cover = coverFrom(battle, end, foe);
        }
        if (cover < 0) cover = coverFrom(battle, end, {end.x, end.z - 200}); // or from the enemy's end
        json.pair("cover", cover).pair("hidden", isHardToSeeFromAbove(unit, end));
    }
    json.close('}');
}

/** Everything that the player's side can see, as the ground that is lit. */
void lookAround() {
    for (int cell = 0; cell < light.CELLS; cell++) {
        const Point at = cellCentre(cell);
        light[cell] = 0;
        if (!isInArea(battle, at)) continue;
        for (const Unit& unit : battle.units) {
            if (unit.side != 0 || gap(unit, at) > sightOf(unit)) continue;
            if (gap(unit, at) > 12 && !clear(battle, unit, eyeOf(unit), at, 1.2)) continue;
            light[cell] = 255;
            break;
        }
    }
}

// ── What they take along ──

std::vector<Kit>& kitsFor(TestMission goal) {
    if (packed[goal].empty()) packed[goal] = suggestedKits(goal);
    return packed[goal];
}

/** One line of somebody's list: how many he has, how many he could have, and whether he has learned to use it. */
void writeLoad(Json& json, Load load, KindId who, int count) {
    const LoadKind kind = detailsOf(load, who);
    json.open('{').pair("id", keyOf(load)).pair("one", kind.one).pair("many", kind.many).pair("tip", kind.tip).pair("most", kind.most).pair("count", count).pair("trained", isOfHisTrade(who, load)).close('}');
}

/** Everybody with what he has in his kit, and what the weight of it does to him. */
void writeKits(Json& json, TestMission goal) {
    const std::span<const Person> group = testGroup(goal);
    const std::vector<Kit>& kits = kitsFor(goal);
    const Battle trial = newTestBattle(maps[MapId::Village], goal, 1, kits);
    json.open('[');
    for (std::size_t i = 0; i < group.size(); i++) {
        const Unit& unit = *std::ranges::find(trial.units, std::optional(static_cast<int>(i) + 1), &Unit::uid);
        json.open('{').pair("kind", keyOf(unit.kind)).pair("name", group[i].name).pair("kilograms", loadOf(unit)).pair("comfortable", comfortableLoad(unit)).pair("points", poolOf(unit)).pair("most", pointsAt(unit.skill)).key("loads").open('[');
        for (const Load load : storeFor(goal)) writeLoad(json, load, unit.kind, countOf(kits[i], unit.kind, load));
        json.close(']').key("tooHeavyFor").open('['); // he could not use it with the points that are left to him
        for (const Weapon* weapon : weaponsOf(unit)) {
            if (weapon->points > poolOf(unit)) json.value(weapon->shortName);
        }
        if (unit.drones && costOf(unit, Deed::Launch) > poolOf(unit)) json.value("a drone");
        Battle alone;
        alone.units = {unit}; // with nobody beside him who hands him the rounds
        if (weaponOf(unit, WeaponId::Mortar60) && fireCallCost(alone, unit, BatteryId::Mortar60, false) > poolOf(unit)) json.value("the mortar without a helper");
        json.close(']').close('}');
    }
    json.close(']');
}

// ── Commands ──

std::optional<Order> orderFrom(Words& words) {
    const std::string_view what = words.word();
    if (what == "end") return order::End{};
    if (what == "retreat") return order::Retreat{};
    if (what == "call") {
        const auto kind = static_cast<Call::Kind>(words.number());
        return order::Call{{kind, words.point()}};
    }
    const int unit = words.number();
    if (what == "move") return order::Move{unit, words.point()};
    if (what == "launch") return order::Launch{unit};
    if (what == "recall") return order::Recall{unit};
    if (what == "treat") return order::Treat{unit, words.number()};
    if (what == "lift") return order::Lift{unit, words.number()};
    if (what == "dig") return order::Dig{unit};
    if (what == "jam") return order::Jam{unit, words.number() != 0};
    if (what == "cease") return order::CeaseFire{unit};
    if (what == "callfire") {
        const std::optional<BatteryId> battery = fromKey<BatteryId>(words.word());
        const bool isSmoke = words.number() != 0;
        const Point at = words.point();
        return battery ? std::optional<Order>(order::CallFire{unit, *battery, isSmoke, at, words.number() != 0}) : std::nullopt;
    }
    if (what == "callback") return order::CallBack{unit, words.number()};
    if (what == "setdown") return order::SetDown{unit};
    if (what == "establish") return order::Establish{unit};
    if (what == "hold") return order::HoldFire{unit, words.number() != 0};
    if (what == "pose") {
        const std::optional<Posture> posture = fromKey<Posture>(words.word());
        return posture ? std::optional<Order>(order::Pose{unit, *posture}) : std::nullopt;
    }
    const std::optional<WeaponId> weapon = fromKey<WeaponId>(words.word());
    if (!weapon) return std::nullopt;
    if (what == "reload") return order::Reload{unit, *weapon};
    if (what == "handover") return order::HandOver{unit, words.number(), *weapon};
    if (what == "fire") {
        const int target = words.number();
        return order::Fire{unit, *weapon, target, fromKey<FireMode>(words.word()).value_or(FireMode::Burst)};
    }
    if (what == "fireat") return order::Fire{unit, *weapon, words.point(), FireMode::Burst};
    if (what == "suppress") return order::Suppress{unit, *weapon, words.point()};
    if (what == "sector") return order::Sector{unit, *weapon, words.point(), false};
    if (what == "final") return order::Sector{unit, *weapon, words.point(), true};
    return std::nullopt;
}

void begin(Json& json) {
    allies = Commander(Commander::Whose::Allies);
    enemy = Commander();
    writeState(json);
}

void command(std::string_view line, Json& json) {
    Words words(line);
    const std::string_view what = words.word();
    if (what == "start") {
        mission = fromKey<TestMission>(words.word()).value_or(TestMission::Hold);
        operation.close();
        group.assign(testGroup(mission).begin(), testGroup(mission).end());
        battle = newTestBattle(maps[MapId::Village], mission, static_cast<std::uint32_t>(words.number()), kitsFor(mission));
        return begin(json);
    }
    if (what == "operation") { // the text of the order follows
        const bool isOpen = operation.open(line.substr(std::min(what.size() + 1, line.size())));
        json.value(isOpen ? keyOf(operation.map()) : "");
        return;
    }
    if (what == "begin" && operation.isOpen()) {
        battle = operation.begin(maps[operation.map()]);
        group = operation.people(battle);
        return begin(json);
    }
    if (what == "result" && operation.isOpen() && battle.over) {
        json.value(operation.result(battle));
        return;
    }
    if (what == "kits" || what == "suggest" || what == "pack") {
        const TestMission goal = fromKey<TestMission>(words.word()).value_or(TestMission::Hold);
        if (what == "suggest") packed[goal].clear();
        if (what == "pack") {
            const auto who = static_cast<std::size_t>(words.number() - 1);
            const std::optional<Load> load = fromKey<Load>(words.word());
            if (load && who < kitsFor(goal).size()) pack(kitsFor(goal)[who], testGroup(goal)[who].kind, *load, words.number());
        }
        return writeKits(json, goal);
    }
    if (what == "book") return writeBook(json);
    if (what == "state") return writeState(json);
    before = battle.units;
    if (what == "allies") return writeOutcome(json, battle.side == 0 ? allies.step(battle) : std::nullopt);
    if (what == "enemy") return writeOutcome(json, battle.side == 1 ? enemy.step(battle) : std::nullopt);
    if (what == "order") {
        const std::optional<Order> order = orderFrom(words);
        return writeOutcome(json, order ? applyOrder(battle, *order) : std::nullopt);
    }
    if (what == "light") {
        lookAround();
        json.value(true);
        return;
    }
    const Unit* unit = findUnit(std::as_const(battle), words.number());
    if (!unit) {
        json.open('{').close('}');
        return;
    }
    if (what == "options") return writeOptions(json, *unit);
    if (what == "reach") {
        Reach reach = flood(battle, *unit, unit->left);
        reachCost = std::move(reach.cost);
        json.value(reach.limit);
        return;
    }
    if (what == "route") return writeRoute(json, *unit, words.point());
    if (what == "aimfire") {
        const BatteryId battery = fromKey<BatteryId>(words.word()).value_or(BatteryId::Mortar60);
        const bool isSmoke = words.number() != 0;
        return writeFireForecast(json, *unit, battery, isSmoke, words.point());
    }
    const std::optional<WeaponId> id = fromKey<WeaponId>(words.word());
    const Weapon* weapon = id ? weaponOf(*unit, *id) : nullptr;
    if (!weapon) {
        json.open('{').close('}');
        return;
    }
    if (what == "sector" || what == "final") return write(json, sectorFor(*unit, *weapon, words.point(), what == "final"));
    if (what == "aimat") return writeForecast(json, *unit, *weapon, words.point());
    const Unit* target = findUnit(std::as_const(battle), words.number());
    if (what == "aim" && target) return writeForecast(json, *unit, inMode(*weapon, fromKey<FireMode>(words.word()).value_or(FireMode::Burst)), *target);
    json.open('{').close('}');
}

} // namespace

#define EXPORT(name) __attribute__((export_name(#name)))
extern "C" {
EXPORT(buffer) char* buffer() { return input; }
/** The bytes of a .kmap file lie in the buffer. */
EXPORT(load_map) int load_map(int length) {
    const MapPtr map = loadMap(std::as_bytes(std::span(input, static_cast<std::size_t>(length))));
    if (map) maps[map->id] = map;
    return map != nullptr;
}
EXPORT(run) const char* run(int length) {
    Json json;
    command({input, static_cast<std::size_t>(length)}, json);
    answer = std::move(json.text);
    return answer.data();
}
EXPORT(answer_length) int answer_length() { return static_cast<int>(answer.size()); }
EXPORT(reach_grid) const float* reach_grid() { return &reachCost[0]; }
EXPORT(light_grid) const std::uint8_t* light_grid() { return &light[0]; }
}
