// What the files of the rules use of each other and a view has no business with, by the file it is in.
#pragma once

#include <set>
#include <utility>

#include "Kombat/Battle.h"
#include "ExactMath.h"
#include "Tables.h"

namespace kombat {

/** An order while it is carried out. Units that are destroyed stay here until it is over, since the rest of a burst or a blast still refers to them. */
struct Action {
    std::vector<Event> events;
    std::list<Unit> gone;
};

/** Why a unit fires: it is its turn, it answers at once, or somebody moves in its sector of fire. */
enum class Occasion : std::uint8_t { OwnTurn, AtOnce, Sector };

/** The armour that a hit meets. */
struct Impact {
    double armour = 0;
    Plate plate{};
};

// ── Map.cpp ──

/** The same place for the other side: turned halfway round. */
inline Point flip(Point at) { return {MW - at.x, MH - at.z}; }
/** Distance from a point to the straight line between a and b. */
double segD(Point at, Point a, Point b);
bool insideBox(Point at, const Box& box);

// ── Sight.cpp ──

/** Ids of enemies. */
using Known = std::set<int>;
Known knownEnemies(const Battle& battle, int side);
/** Does this side see an enemy now that it did not know? */
bool findsNewEnemy(const Battle& battle, int side, const Known& known);
/** Does this side see the target? While the computer weighs up places it could go, it may only use the enemies it had already found: `known`. */
bool sees(const Battle& battle, int side, const Unit& target, const Known* known);

// ── Movement.cpp ──

/** Cost of one metre in each cell for a kind of unit, on dry ground. */
const Grid<float>& tollsFor(const Map& map, const UnitKind& kind);
/** Works out the costs of a map that is being loaded. */
void fillTolls(Map& map);
std::optional<Outcome> doMove(Battle& battle, Unit& unit, Point to, std::optional<Shape> shape = {});

// ── Squads.cpp ──

/** Can somebody on foot stand here? */
bool canWalkOn(const Map& map, Point at);
/** Lists the shelter on a map that is being loaded. */
void findShelter(Map& map);
/** The places a unit looks from: itself, or two men of a squad. */
struct Eyes {
    std::array<Point, 2> spots{};
    std::size_t count = 0;
    Eyes() = default;
    explicit Eyes(Point only) : spots{only}, count(1) {}
    const Point* begin() const { return spots.data(); }
    const Point* end() const { return spots.data() + count; }
};
/** For a squad these are the man nearest to `target` and the one furthest out to the side. */
Eyes eyesOf(const Unit& unit, Point target);
/** Turn (to the right, forward) into an offset on the map for somebody who faces `face`. */
Point facing(double right, double forward, double face);
/** Where `count` men stand on the map when a squad takes this shape around a place. */
std::vector<Point> formation(const Map& map, Shape shape, Point at, double face, std::size_t count);
/** Direction to guard from a place: the nearest enemy the unit's side knows of, else the goal, else the enemy's side of the map. */
double guardFace(const Battle& battle, const Unit& unit, Point at, const Known* known = nullptr);
/** Put the squad's men around a place. The squad's middle becomes the man nearest to their centre, so it is always a place where someone stands. */
void placeSquad(const Map& map, Unit& unit, Point at, double face, Shape shape);
std::optional<Outcome> doForm(Battle& battle, Unit& unit, Shape shape, std::optional<double> face);
std::optional<Outcome> doBoard(Battle& battle, Unit& unit, Unit& carrier);
std::optional<Outcome> doUnload(Battle& battle, Unit& carrier, Point at);
/** When a vehicle is destroyed, some of the squad inside get out beside the wreck. */
void bailOut(Battle& battle, Unit& carrier, Action& action);

// ── Crews.cpp ──

struct NewCrew {
    std::vector<std::string> crew;
    std::optional<Trait> trait;
};
/** Fills the empty places of a crew with new people whose names are not in `taken`. Whoever comes first in `crew` leads, and keeps `trait` if there is one. */
NewCrew fillCrew(std::uint32_t& dice, Faction faction, const UnitKind& kind, std::set<std::string>& taken, std::vector<std::string> crew = {}, std::optional<Trait> trait = {});
/** Gives a crew to every unit of a battle that has none. */
void nameCrews(Battle& battle);
/** Does this squad give up? Conscripts and reservists do when half of them are down. */
bool losesHeart(const Unit& unit);
/** Mans a new vehicle. Of a crew with fewer people than jobs, the last seats stay empty. */
void takeSeats(Unit& unit, std::size_t people);
/** Whose job it is to fire this weapon. */
Station stationOf(const Unit& unit, const Weapon& weapon);
Station stationNamed(std::string_view job);
/** Is this a vehicle with nobody at its wheel or its gun? */
bool isUnmanned(const Unit& unit);
/** Factor on the chance to hit when whoever fires this weapon is hurt or in the wrong seat. */
double steadinessOf(const Unit& unit, const Weapon& weapon);
/** Something came through the armour. It may hurt one of the crew, or of the squad inside if it did not come from the front. */
void hurtInside(Battle& battle, Unit& unit, Plate plate, bool isHeavy, Action& action);
/** Poor troops may run from their vehicle now. */
void startPanic(Battle& battle, Unit& unit, Action& action);
/** Kills about this share of everyone in a vehicle. */
void killInside(Battle& battle, Unit& unit, double share, Action& action);
std::optional<Outcome> doSwap(Battle& battle, Unit& unit, std::size_t from, std::size_t to);
/** Factor on the chance to hit from whoever pulls the trigger. */
double handsOf(const Unit& unit);
/** Soldier number `man` of a squad is dead. */
void fall(Battle& battle, Unit& unit, std::size_t man);
/** The crew of a vehicle that has just been destroyed tries to get out. */
void abandon(Battle& battle, const Unit& unit, Action& action);

// ── Protection.cpp ──

/** Bullets, by what it takes to stop them. */
enum class SmallArm : std::uint8_t { Rifle, MachineGun, HeavyMachineGun };
/** Nothing if the weapon is bigger than that. */
std::optional<SmallArm> smallArmOf(const Weapon& weapon);
/** Chance that a hit comes through the armour, from this many metres away. */
double pierceChance(const Weapon& weapon, const Unit& target, const Impact& impact, double distance);
/** Can splinters from this warhead come through the armour? */
bool splintersPierce(const Weapon& weapon, const Unit& target);
/** Chance that a hit which came through strikes somebody. */
double crewRisk(const Weapon& weapon, const Impact& impact);

// ── Damage.cpp ──

inline constexpr double THIN_ARMOUR = 20;

/** Armour that a tank's own reactive tiles add to a side. It is part of UnitKind::armour. */
double tilesOn(KindId kind, Plate plate);
/** Chance that a hit which has come through sets off the ammunition. */
double blastChance(const Weapon& weapon, const Unit& target, const Impact& impact);
/** Everything that a hit does to a vehicle. `damage`: to its hull, on average. */
void strike(Battle& battle, Point from, const Weapon& weapon, Unit& victim, const Impact& impact, double damage, Action& action);

// ── Soldiers.cpp ──

/** Height that a unit looks from, and height at which others see it. */
double eyeOf(const Unit& unit);
double bodyOf(const Unit& unit);
/** Metres within which a soldier who keeps low is found in the open, or 0. */
double foundWithin(const Unit& unit);
/** Factors on how far a soldier moves, how well he aims, and how easily he is hit. 1 for anything else. */
double paceOf(const Unit& unit);
double nerveOf(const Unit& unit);
double exposureOf(const Unit& unit);
/** Share of a blast's splinters that reach a soldier: fewer when he keeps low. */
double splintersOn(const Unit& unit);
/** Puts pressure on a soldier. */
void press(Unit& unit, double amount);
void pressByRound(Unit& unit);
void pressAround(Battle& battle, Point at, double reach);
/** Some of it wears off before his turn. */
void calmDown(Unit& unit);
/** Is he too frightened to do anything about it? */
bool isFrozen(const Unit& unit);
/** A bullet, or a blast that would do so much damage, has hit a soldier. */
void injure(Battle& battle, Unit& unit, const Weapon& weapon, Action& action);
void injureByBlast(Battle& battle, Unit& unit, double damage, Action& action);
/** Somebody falls, wounded this badly. */
void goDown(Battle& battle, Unit& unit, Severity severity, Action& action);
/** Puts down the casualty that a soldier carries, or leaves his prisoners to themselves, at the place where he is. */
void letGo(Battle& battle, Unit& unit);
/** This casualty dies. */
void die(Battle& battle, Casualty& casualty);
/** The casualty that a unit carries moves with it, and is safe at home. */
void bringAlong(Battle& battle, Unit& unit, Action& action);
/** Somebody of ours has brought a casualty to a collection point, or off the map. */
void noteRescue(Battle& battle, const Unit& unit, const Casualty& casualty);
/** Will he die unless somebody helps him? */
bool isBleeding(const Casualty& casualty);
/** A round has gone by for everybody who is bleeding. */
void bleed(Battle& battle, Outcome& outcome);
Area areaOf(const Battle& battle);
std::optional<Outcome> doPose(Battle& battle, Unit& unit, Posture posture);
std::optional<Outcome> doSuppress(Battle& battle, Unit& unit, const Weapon& weapon, Point at);
std::optional<Outcome> doTreat(Battle& battle, Unit& unit, int casualty);
std::optional<Outcome> doLift(Battle& battle, Unit& unit, int casualty);
std::optional<Outcome> doSetDown(Battle& battle, Unit& unit);
std::optional<Outcome> doCall(Battle& battle, Call call);

bool isMedic(const Unit& unit);
/** One of the player's own people, not of his allies. */
bool isOurs(const Unit& unit);
void tell(Action& action, event::Aid::Kind what, const Casualty& casualty, int by = 0);

// ── Prisoners.cpp ──

/** Once the player's side has had its turn: enemies who see no way out put their hands up, see Surrender.cpp. */
void loseHope(Battle& battle, Outcome& outcome);
/** Is the nearest armed man beside him one of his own? Then he does not give up, and if he has, they take him away. */
bool isAmongHisOwn(const Battle& battle, const Unit& unit);
/** A soldier puts his hands up. */
void giveUp(Battle& battle, Unit& unit, Action& action);
std::optional<Outcome> doCapture(Battle& battle, Unit& unit, Unit& prisoner);
std::optional<Outcome> doPassOn(Battle& battle, Unit& unit, Unit& prisoner, Unit& to);
std::optional<Outcome> doLeaveBe(Battle& battle, Unit& unit);
/** His prisoners come along when a guard has walked this path. */
void leadAlong(Battle& battle, Unit& guard, const std::vector<Point>& path, Action& action);
/** At the end of a round: prisoners whom nobody looks after go off with their own people, if those are nearest. */
void fetchPrisoners(Battle& battle, Outcome& outcome);

// ── Escorts.cpp ──

/** The unit moves, and everybody with him has been moved in this turn. */
void noteEscort(Battle& battle, Unit& unit);
/** Somebody has joined the unit or left it. If one of those with him has been moved by somebody else in this turn, all of them wait for the next. */
void waitForCompany(Battle& battle, Unit& unit);

// ── ParkedVehicles.cpp ──

std::optional<Outcome> doGetIn(Battle& battle, Unit& unit, Unit& vehicle, std::optional<std::size_t> job);
std::optional<Outcome> doGetOut(Battle& battle, Unit& vehicle, int rider, Point at);
std::optional<Outcome> doTell(Battle& battle, Unit& unit);
/** Has whoever does this job in a vehicle that was taken learned it? */
bool knowsJob(const Unit& vehicle, std::size_t job);
/** Would this unit take a vehicle of its own side for one of the enemy's? */
bool mistakes(const Unit& unit, const Unit& other);
/** Whose doing it is when this unit fires that weapon: in a vehicle that has been taken, that of whoever sits at it. */
Unit& marksmanOf(Unit& unit, const Weapon& weapon);
/** And when it brings somebody in: that of whoever drives it. */
const Unit& bringerOf(const Unit& unit);
/** Whoever sits or lies inside goes where the vehicle goes. */
void carryRiders(Battle& battle, Unit& vehicle, Action& action);
/** The counterparts of hurtInside() and killInside(), for people who stay soldiers inside. */
void hurtAboard(Battle& battle, Unit& vehicle, Plate plate, Action& action);
void tearAboard(Battle& battle, Unit& vehicle, double share, Action& action);
/** The vehicle is destroyed, and everybody who can gets out. */
void climbOut(Battle& battle, Unit& vehicle, Action& action);

// ── ScriptedHit.cpp ──

/** At the start of a round: the hit that the plan lays down, if this is the one. */
void strikeAsWritten(Battle& battle, Outcome& outcome);
/** Is it still to come, is whoever fired it still at his window, or does the man still bleed? Until then nobody has won, even if the enemy is beaten. */
bool isHitOpen(const Battle& battle);

// ── Pairs.cpp ──

/** What the people beside somebody do for him, or to him. */
Effects comfortFor(const Battle& battle, const Unit& unit);
/** Factor on the metres that an enemy gets in front of him before he reacts. */
double delayFor(const Battle& battle, const Unit& unit);
/** `by`, `to`: uids. */
void remember(Battle& battle, Shared::What what, int by, int to);
/** This unit has put an enemy out of the fight. Whose life may that have saved? */
void rememberCover(Battle& battle, const Unit& unit, const Unit& foe);
/** Whom of ours have the blasts nearly hit that this unit has caused? They are the events from number `since` on. */
void rememberScares(Battle& battle, const Unit& unit, const Action& action, std::size_t since);

// ── Traits.cpp ──

std::vector<SoldierTrait> traitsIn(const Traits& traits);
bool has(const Unit& unit, SoldierTrait trait);
/** Does he have this trait, with no leader near enough to keep it in check? */
bool isAtMercyOf(const Unit& unit, SoldierTrait trait);
/** One of the factors of Effects, from his own traits alone. */
double ownFactor(const Unit& unit, double Effects::* which);
/** The same with what his leader and his temper make of it. */
double traitFactor(const Unit& unit, double Effects::* which);
/** Factor on a soldier's aim at this distance, from his traits. */
double knackOf(const Unit& unit, double distance);
/** Does somebody with a good eye watch the picture of this drone beside its pilot? */
bool isGuided(const std::list<Unit>& units, const Unit& drone);
/** Opens the service records of everybody in the player's group. */
void enlist(Battle& battle);
/** Counts something in the service record of whoever has one. */
void note(Battle& battle, const Unit& unit, int ServiceRecord::* what);
void noteWalk(Battle& battle, const Unit& unit, double metres);
/** The unit has put this enemy out of the fight. */
void noteKill(Battle& battle, Unit& unit, const Unit& foe);

// ── Leaders.cpp, OffTheLeash.cpp ──

/** Has a leader so much hold on him that he does what he should? */
bool isInHand(const Unit& unit);
/** Works out anew what the leaders do for everybody. Call it when somebody has moved or is gone. */
void guide(Battle& battle);
/** One of ours goes down. Some of those who were close to him, or whom he led really well, go off the leash. */
void lose(Battle& battle, const Unit& fallen, Action& action);
std::optional<Outcome> doCallBack(Battle& battle, Unit& leader, Unit& soldier);
/** Everybody off the leash in the acting group does what he wants. */
void runWild(Battle& battle, Outcome& outcome);

// ── ActionPoints.cpp ──

bool canPay(const Unit& unit, double points);
void pay(Unit& unit, double points);
/** Works out how far a soldier's points still take him. Call it when his pace has changed. */
void settle(Unit& unit);
/** Walking, or something else that takes as long as so many metres. */
void spendMetres(Unit& unit, double metres);
/** Has it the time for this weapon? In points, or with its action. */
Refusal whyNoTime(const Unit& unit, const Weapon& weapon);
void spendTime(Unit& unit, const Weapon& weapon);

// ── CollectionPoints.cpp ──

std::optional<Outcome> doEstablish(Battle& battle, Unit& unit);
/** Has this casualty reached a collection point? Then he is looked after there. */
bool takeIn(const Battle& battle, Casualty& casualty, Action& action, int by);
/** At the end of a round: points that the enemy has taken are lost. */
void holdPoints(Battle& battle, Outcome& outcome);

// ── Kit.cpp ──

/** Gives a new soldier everything he takes along. */
void equip(Unit& unit, const Kit& kit);
/** Are there enough rounds in the weapon for this way of firing it? */
bool hasRounds(const Unit& unit, const Weapon& weapon);
/** At the start of his turn. */
void reloadIfEmpty(Unit& unit);
std::optional<Outcome> doReload(Battle& battle, Unit& unit, const Weapon& weapon);
std::optional<Outcome> doHandover(Battle& battle, Unit& unit, Unit& to, WeaponId weapon);
/** Does a bullet that has hit him end in one of his plates? */
bool plateStops(Battle& battle, Unit& unit, const Weapon& weapon);

// ── Weather.cpp ──

/** What each cell costs this kind of unit today, with the mud or the snow. */
Grid<float> tollsIn(const Battle& battle, const UnitKind& kind);
/** At the end of a round: bad weather brings down some of the drones in the air. */
void loseDrones(Battle& battle, Outcome& outcome);

// ── Listening.cpp ──

/** In radians, clockwise from up the map. */
double directionTo(Point from, Point to);
/** A drone has taken off. Whoever of the other side hears it knows the direction. */
void hearLaunch(Battle& battle, const Unit& team, const Unit& drone);
/** A drone has ended here. If it hung on a fibre, that lies on the ground from now on. */
void leaveThread(Battle& battle, const Unit& drone, Point end);
/** Somebody may have come close to such a thread. */
void findThreads(Battle& battle);

// ── Works.cpp ──

/** Does a roof keep these two places out of each other's sight? */
bool isWalledOff(const Field& field, Point from, Point to);
/** Shares that what people have dug at a place stops, of fire and of a blast. */
double stopsFire(const Field& field, Point at, Posture posture);
double stopsBlast(const Field& field, Point at, Posture posture, Point blast, bool isAirburst, bool cameIn);
/** So many metres ahead, or out through the entrance: an offset on the map. */
Point wayOut(const Battle& battle, const Unit& unit, double metres);
/** Something strikes the ground here. A heavy shell brings down the roof of a dugout before it does its work. */
void crushRoofs(Battle& battle, const Rings& rings, Point at, Action& action);
/** A launcher that throws its fire backwards has been used at this place. In a dugout it burns everybody. */
void burnInside(Battle& battle, const Weapon& weapon, Point at, Action& action);
std::optional<Outcome> doDig(Battle& battle, Unit& unit);
// ── Leaving.cpp ──

/** At the end of a round: people at the goal of a raid blow up an empty target if no enemy is near it. So it can be done when the rockets are gone. */
void destroyByHand(Battle& battle, Outcome& outcome);
/** At the end of a round: beaten enemies who have got back to their end of the field are gone, if the battle goes on without them. */
void letBeatenGo(Battle& battle);
/** At the end of a round: whoever stands at a way out leaves the battlefield if they may, with the casualty he carries. */
void letOut(Battle& battle);
/** Somebody of ours may be where the errand is done. */
void runErrand(Battle& battle);
/** Has the enemy seen them before they struck? */
void noticeIntruders(Battle& battle);

// ── Reactions.cpp ──

/** Does a place lie in this direction, or no more than `half` to either side of it? */
bool isInArc(double middle, double half, Point from, Point at);

/** What a unit's shot takes: a round, and with a big gun the time to load the next one. */
void spendRound(const Battle& battle, Unit& unit, const Weapon& weapon);
/** Moves a unit along a path, and lets its enemies fire at it on the way. Returns how far it got: the whole path, unless it was stopped or threw itself down. */
std::vector<Point> runGauntlet(Battle& battle, Unit& mover, const std::vector<Point>& path, Action& action);
std::optional<Outcome> doSector(Battle& battle, Unit& unit, const Weapon& weapon, Point at, bool isFinal);
/** The rifle or machine gun with which a soldier could fire at this enemy at once, or null. */
const Weapon* readyWeapon(const Battle& battle, const Unit& unit, const Unit& target);
/** Fires it, outside his own turn. */
void fireAtOnce(Battle& battle, Unit& unit, const Weapon& weapon, const Unit& target, double aim, Occasion occasion, Action& action);
std::optional<Outcome> doHoldFire(Battle& battle, Unit& unit, bool on);

// ── Instincts.cpp ──

/** Shells come down there, and he does something about it by himself. */
void takeCover(Battle& battle, Unit& unit, Point from, Action& action);
/** Is this unit about to fire from where its enemies have not seen it? */
bool isAmbushing(const Battle& battle, const Unit& unit);
/** A unit has fired at this place. Whoever is near it and did not expect that does something by himself. */
void startle(Battle& battle, int shooter, Point at, bool isAmbush, Action& action);

// ── Upgrades.cpp ──

/** Metres that a unit can see. */
double sightOf(const Unit& unit);
/** Share of its usual distance at which a unit is spotted. */
double showsAt(const Unit& unit);
/** Armour that extra bricks add to a side of a vehicle. */
double bricksOn(const Unit& unit, Plate plate);
/** Share of a hit's damage that gets through a cage or screens. */
double harmThrough(const Unit& target, const Weapon& weapon, Plate plate);

// ── Cameras.cpp ──

/** Factor on the distance at which a drone finds what is hidden: more if somebody beside the pilot watches as well. */
double pictureKeenness(const Field& field, const Unit& drone);

// ── Steering.cpp ──

/** Chance that a diving drone gets to its target at all, past jammers, trees and guns. By the rules of the phone game that is part of hitting it. */
double arrivalOf(const Battle& battle, const Unit& drone, Point target);
/** What the guns round a target leave of such a chance of a diving drone. */
double pastGuns(const Battle& battle, const Unit& drone, Point target, double chance = 1);
/** Does this unit's anti-air weapon cover `target` against a diving drone? */
bool guardsAir(const Unit& other, int attackingSide, Point target);
/** Share of its precision that a guided shell keeps, 0 to 1: the satellites are jammed, or nobody holds a laser on the target. */
double trustIn(const Battle& battle, const Unit& gun, const Weapon& weapon, Point target);

// ── Fires.cpp ──

std::optional<Outcome> doCallFire(Battle& battle, Unit& unit, const order::CallFire& call);
std::optional<Outcome> doCeaseFire(Battle& battle, Unit& unit);
/** Whoever of this side is near a place gets down, each in his own way, since something strikes there from `from`. */
void duck(Battle& battle, int side, Point at, Point from, double within, Action& action);
/** At the start of a round: what has been called and is due comes down. */
void fallShells(Battle& battle, Outcome& outcome);

// ── AntiDrone.cpp ──

/** Can he talk to anybody far away? */
bool isOnRadio(const Battle& battle, const Unit& unit);
/** A radio drone that comes to where a jammer runs, or hovers there when it is switched on, may fall. */
bool losesControl(Battle& battle, Unit& drone, Action& action);
std::optional<Outcome> doJam(Battle& battle, Unit& unit, bool on);
/** Everybody close to its target who has a shotgun in his hands fires at a drone in its dive. Is it down? */
bool fendOff(Battle& battle, const Unit& drone, Point target, Action& action);

// ── Pilots.cpp ──

inline Unit* droneOf(Battle& battle, const Unit& team) { return const_cast<Unit*>(droneOf(std::as_const(battle), team)); }
/** Is this a team that has its hands full with a drone in the air? */
bool isFlying(const Battle& battle, const Unit& unit);
std::optional<Outcome> doLaunch(Battle& battle, Unit& team);
std::optional<Outcome> doRecall(Battle& battle, Unit& drone);

// ── Combat.cpp ──

double coverOf(const Map& map, const Unit& unit, bool airburst, const std::vector<std::size_t>* men);
/** Does it fire through the main gun, or from the same turret? A Bradley's missiles have a launcher of their own. */
inline bool needsGun(const Weapon& weapon) { return weapon.slot == WeaponSlot::Main && weapon.id != WeaponId::Tow; }
/** Why this weapon can never hit this kind of unit. */
Refusal whyNoMatch(const Weapon& weapon, const UnitKind& kind);
double hitChance(const Battle& battle, const Unit& unit, const Weapon& weapon, const Unit& target);
/** Armour that a hit meets. It depends on the hull's facing, not the turret's. */
Impact plateOf(Point from, const Unit& target, const Weapon& weapon);
/** Average hull damage of one hit. */
double hullHit(const Battle& battle, Point from, const Weapon& weapon, const Unit& target, const Impact& impact);
/** Fires without asking whether it is allowed. `aim`: factor on the chance to hit. */
void shoot(Battle& battle, Unit& unit, const Weapon& weapon, const Target& target, double aim, Occasion occasion, Action& action);
/** What every round of a shot has in common, for the view. */
event::Shot shotOf(const Unit& unit, const Weapon& weapon, const Target& target);
/** Strength of a blast at a distance: 1 in the lethal ring, falling to .45 at the severe ring and .08 at the light ring. */
double ringDamage(const Rings& rings, double distance);
/** The forecast without the spotter, which the computer weighs thousands of times a turn and has no use for. */
Expected expectedResult(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target, const Known* known);
/** Hurt a vehicle, or soldier number `man` of a squad. */
void wound(Battle& battle, Unit& target, double amount, Action& action, std::size_t man = 0);
void destroy(Battle& battle, Unit& unit, Action& action, bool adrift = false);
/** `cameIn`: through the entrance of a dugout, if there is one at that place. */
void explode(Battle& battle, const Weapon& weapon, Point at, Action& action, bool cameIn = false);
std::optional<Outcome> doFire(Battle& battle, Unit& unit, const Weapon& weapon, const Target& target);

// ── Deploy.cpp ──

/** Artillery, which must stand still to fire. */
bool isGun(const UnitKind& kind);
struct Start : Point {
    KindId kind{};
};
/** Starting places for a list of kinds, each on free ground near the middle of its row, for the side at the bottom of the map. */
std::vector<Start> lineUp(const Map& map, std::span<const KindId> kinds);
/** Places on open ground around a point, nearest first, for enemies who are dug in there. Given for the side at the bottom of the map, like the others. */
std::vector<Start> digIn(const Map& map, Point centre, std::span<const KindId> kinds);
/** Puts a unit somewhere, facing where it should guard. */
void put(Battle& battle, Unit& unit, Point at);
/** The computer sometimes sends rifle squads round the side. */
void sendFlankers(Battle& battle, int side);
std::optional<Outcome> doSetup(Battle& battle);
std::optional<Outcome> doPlace(Battle& battle, Unit& unit, Point at);
std::optional<Outcome> doBegin(Battle& battle);

// ── Turns.cpp ──

/** Next random number from 0 up to 1 (mulberry32). All the rules' luck comes from here. */
double random(std::uint32_t& rng);
/** Damage varies by 15% either way. */
double spread(Battle& battle);
Unit& addUnit(Battle& battle, int side, KindId kind, Point at);
/** A unit of a campaign, which may start with its own crew, losses, experience, and an id that lets its army find it again. */
Unit& addPlanned(Battle& battle, int side, const PlannedUnit& planned);
void refresh(Unit& unit);
// As the public functions of the same name, for a battle that may be changed.
inline Unit* findUnit(Battle& battle, int id) { return const_cast<Unit*>(findUnit(std::as_const(battle), id)); }
std::vector<Unit*> active(Battle& battle);
/** Moves a unit to the end of another list, without disturbing what refers to it. */
void transfer(std::list<Unit>& from, const Unit& unit, std::list<Unit>& to);
/** Is this very unit still on the field? */
bool isOnField(const Battle& battle, const Unit& unit);
/** How many units of side 1 are still on their way. Those who only come if they are left alone are not. */
std::size_t stillToCome(const Battle& battle);
Entry readiness(Battle& battle, const Unit& unit);
void rollOrder(Battle& battle);
/** Let a unit that has just come onto the field act with the current group, at half its movement. */
void joinGroup(Battle& battle, Unit& unit, const Unit& companion, Reason::Cause why);
/** Give the group at Battle::at its turn. Returns how many of its units are still alive. */
std::size_t startGroup(Battle& battle);
Outcome endSide(Battle& battle);
/** Has side 1 lost so many of its units that the rest fall back? That ends the battle, unless the scripted hit keeps it open. */
bool hasBroken(const Battle& battle);
/** Has somebody won? */
void checkVictory(Battle& battle);

// ── Campaign.cpp ──

std::optional<Outcome> doRetreat(Battle& battle);

} // namespace kombat
