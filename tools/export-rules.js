// Writes the numbers, names and maps of the rules in the form that the C++ rules of the PC version read.
//   node tools/export-rules.js
// Run it again after every change to bf/data.js or to the numbers, names, maps and missions in bf/core/.
//
// Written to pc/KombatWar/Source/KombatRules/:
//   Public/Kombat/Generated/Ids.h         an enum for everything that has an id: kinds of unit, weapons, ground, maps ...
//   Public/Kombat/Generated/Numbers.h     the constants of the rules, with the comments they have in bf/core/
//   Private/Generated/UnitData.cpp        kinds of unit and their weapons, starting forces
//   Private/Generated/PeopleData.cpp      names, heroes, traits
//   Private/Generated/CampaignData.cpp    missions, recruits, ranks
//
// Written to pc/KombatWar/Content/MapData/: one <id>.kmap for each map, with everything the rules read about it.
// All numbers are little-endian without padding. u8, u16, u32 are unsigned, f32 and f64 floating point,
// text is a u16 with the number of bytes and then UTF-8.
//
//   u8[4]  "KMAP"
//   u32    version of this layout, 1
//   text   id, name, look (what the map should look like)
//   place  the goal of a single battle:  f64 x, z, r;  text name
//   u8     1 if the map has a flank start for side 0, followed by its place;  else 0
//   u32    GX, GZ: cells across and down
//   u8     [GX * GZ]              kind of ground at each cell's centre, numbered like the enum Ground
//   u8     [GX * GZ]              height of the building on each cell in metres, 0 for none
//   f32    [GX * GZ]              slope at each cell's centre, metres up per metre along
//   f32    [(GX + 1) * (GZ + 1)]  height at the corners of the cells
//   u32    number of trenches;    each: u32 number of points, then f64 x, z for each point
//   u32    number of buildings;   each: f64 x, z, half width, half length, turn
//   u32    number of things;      each: u8 kind, numbered like the enum PropId;  f64 x, z, turn
const fs = require('fs'), path = require('path');
const { rules, ROOT } = require('../tests/core/load');
const { KINDS, MAPS, MISSIONS, PROP_KINDS, G, TOLL, TRAITS, SHAPES, JOBS, HEROES, NAMES, RECRUITS, RANKS, PRICE, DRONE_PRICE, WORTH, FORCES, REINFORCEMENTS, GX, GZ, useMap } = rules;

const RULES = path.join(ROOT, 'pc', 'KombatWar', 'Source', 'KombatRules'), MAP_FOLDER = path.join(ROOT, 'pc', 'KombatWar', 'Content', 'MapData');
const LAYOUT_VERSION = 1;

// ── Writing C++ ──

const text = value => JSON.stringify(value); // the same escapes as C++ for all that turns up here
/** uaSquad -> UaSquad, FIELD -> Field */
const pascal = id => { const word = /^[A-Z]+$/.test(id) ? id.toLowerCase() : id; return word[0].toUpperCase() + word.slice(1); };
const list = values => `{${values.join(', ')}}`;
/** A designated initialiser from the fields that have a value. */
const record = fields => `{${Object.entries(fields).filter(([, value]) => value !== undefined && value !== false).map(([name, value]) => `.${name} = ${value}`).join(', ')}}`;
const flag = value => value ? 'true' : undefined;
const kindId = id => `KindId::${pascal(id)}`;
const traitId = id => `Trait::${pascal(id)}`;

const BANNER = '// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.\n';
function write(file, body) {
    const target = path.join(RULES, file);
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.writeFileSync(target, BANNER + body);
}

// ── Ids ──

const weaponIds = [...new Set(Object.values(KINDS).flatMap(kind => kind.weapons.map(weapon => weapon.id)))];
const icons = [...new Set(Object.values(KINDS).flatMap(kind => kind.weapons.map(weapon => weapon.icon)))];
const ENUMS = {
    KindId: ['Kinds of unit, the keys of KINDS.', Object.keys(KINDS)],
    WeaponId: ['Weapons. Different kinds of unit can carry one with the same id and other numbers.', weaponIds],
    WeaponIcon: ['What sort of weapon it is.', icons],
    WeaponSlot: ['What a shot uses up: the action or the bonus action.', ['main', 'bonus']],
    Need: ['Los: the unit must have a clear line to the target. Spot: anyone on its side must see it.', ['los', 'spot', 'any']],
    Drive: ['Ways of moving.', Object.keys(TOLL)],
    Ground: ['Kinds of ground, G in map.js.', Object.keys(G).sort((a, b) => G[a] - G[b])],
    PropId: ['Things that lie about on the maps.', Object.keys(PROP_KINDS)],
    Trait: ['What the leader of a crew is good at.', Object.keys(TRAITS)],
    Shape: ['How the men of a squad arrange themselves.', Object.keys(SHAPES)],
    MapId: ['The battlefields.', Object.keys(MAPS)],
};

function writeIds() {
    const enums = Object.entries(ENUMS).map(([name, [comment, ids]]) => `/** ${comment} */
enum class ${name} : std::uint8_t { ${ids.map(pascal).join(', ')} };
template <> inline constexpr std::array<std::string_view, ${ids.length}> KEYS<${name}> = ${list(ids.map(text))};
`);
    write('Public/Kombat/Generated/Ids.h', `#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "Kombat/EnumArray.h"

namespace kombat {

${enums.join('\n')}
} // namespace kombat
`);
}

// ── Numbers ──

/** The constants that the C++ rules use, by the file they stand in. `whole` ones are counted, `real` ones measured. */
const NUMBERS = {
    'map.js': { whole: ['GX', 'GZ', 'GOAL_WIN'], real: ['MW', 'MH', 'CELL', 'PROP_SCALE', 'BRIDGE_DECK', 'WATER_LEVEL'] },
    'sight.js': { real: ['SIGHT_STEP', 'TREE_HEIGHT', 'LEAVES_LIMIT', 'SMOKE_HEIGHT', 'SQUAD_REACH', 'SMALL_IN_SKY', 'SMOKE_DENSE'] },
    'movement.js': { real: ['SWIM_TOLL', 'NO_WAY', 'MIN_MOVE', 'LEG_STEP', 'WALK_STEP', 'STRAIGHTEN'] },
    'squads.js': { real: ['FORM_COST', 'SHELTER_REACH', 'WALL_COVER_RANGE', 'PROP_COVER_RANGE', 'MAN_HEIGHT', 'BOARD_COST', 'BOARD_RANGE', 'UNLOAD_RANGE', 'BAIL_OUT_CHANCE'] },
    'crews.js': { whole: ['EYES_BONUS'], real: ['AIM_BONUS', 'LEGS_BONUS', 'RELIEF_AIM', 'CREW_ESCAPE'] },
    'pilots.js': { real: ['LAUNCH_AHEAD'] },
    'combat.js': {
        whole: ['SMOKE_ROUNDS', 'SCAR_LIMIT'],
        real: ['FRONT_ARC', 'SIDE_ARC', 'SKILL_AIM', 'WALL_LEAK', 'AIR_DEFENCE_AIM', 'DRONE_AIM', 'DRONE_REACH', 'AIR_GUARD', 'MG_SCREEN', 'DOWNED', 'MG_SCREEN_RANGE', 'AIR_GUARD_RANGE', 'CORRECTED', 'BOUNCE'],
    },
    'deploy.js': { whole: ['FLANK_ROOM'], real: ['HOME_DEPTH', 'MAP_MARGIN', 'FLANK_CHANCE', 'PLACE_SEARCH', 'START_SPACING'] },
    'turns.js': { whole: ['ROUND_LIMIT'], real: ['HIGH_GROUND'] },
    'ai.js': { real: ['WORTH_FIRING', 'RIDE_BEYOND', 'DROP_WITHIN', 'DANGER_WITHIN'] },
    'campaign.js': { whole: ['ARMY_LIMIT', 'LOSSES_ALLOWED', 'LAST_RESERVE'], real: ['REPAIR_SHARE', 'NEW_VEHICLE_XP'] },
};

/** The comment that stands behind a constant in its source file, or ''. */
function commentOn(source, name) {
    const line = source.split('\n').find(row => new RegExp(`^const .*\\b${name} = `).test(row)) || '';
    return line.includes('//') ? ' // ' + line.split('//').at(-1).trim() : '';
}

function writeNumbers() {
    const groups = Object.entries(NUMBERS).map(([file, { whole = [], real = [] }]) => {
        const source = fs.readFileSync(path.join(ROOT, 'bf', 'core', file), 'utf8');
        const constants = (type, names) => names.map(name => {
            if (!Number.isFinite(rules[name])) throw new Error(`${file} has no number ${name}`);
            return `inline constexpr ${type} ${name} = ${rules[name]};${commentOn(source, name)}`;
        });
        return [`// ── ${file} ──`, ...constants('int', whole), ...constants('double', real)].join('\n');
    });
    write('Public/Kombat/Generated/Numbers.h', `#pragma once

namespace kombat {

${groups.join('\n\n')}

} // namespace kombat
`);
}

// ── Units ──

const weaponRecord = weapon => record({
    id: `WeaponId::${pascal(weapon.id)}`, name: text(weapon.n), shortName: text(weapon.short || weapon.n), tip: text(weapon.tip),
    icon: `WeaponIcon::${pascal(weapon.icon)}`, slot: `WeaponSlot::${pascal(weapon.slot)}`, need: `Need::${pascal(weapon.need)}`,
    range: weapon.range, min: weapon.min, acc: weapon.acc, shots: weapon.shots, perMan: weapon.perMan, dmg: weapon.dmg, pen: weapon.pen,
    blast: weapon.blast && `Rings${list(weapon.blast)}`, scatter: weapon.scatter, ammo: weapon.ammo, setup: weapon.setup,
    clouds: weapon.clouds, cloudR: weapon.cloudR, throwTo: weapon.throwTo,
    area: flag(weapon.area), arc: flag(weapon.arc), top: flag(weapon.top), still: flag(weapon.still), flat: flag(weapon.flat), dart: flag(weapon.dart), airburst: flag(weapon.airburst),
    quiet: flag(weapon.quiet), suicide: flag(weapon.suicide), antiAir: flag(weapon.antiAir), airOnly: flag(weapon.airOnly),
});

const kindRecord = (id, kind) => record({
    id: kindId(id), name: text(kind.info.name), type: text(kind.info.type), description: text(kind.info.description), senseNote: text(kind.senseNote),
    faction: `Faction::${kind.side}`, inf: flag(kind.inf), air: flag(kind.air), high: flag(kind.high), swims: flag(kind.swims), team: flag(kind.team),
    men: kind.men, hp: kind.hp, armour: list(kind.armour), move: kind.move, drive: `Drive::${pascal(kind.drive)}`, seats: kind.seats,
    sight: kind.sight, radar: kind.radar, sense: kind.sense, eye: kind.eye, size: kind.size, post: kind.post,
    drones: kind.drones && `DroneLoad{${kindId(kind.drones.k)}, ${kind.drones.n}}`, weapons: kind.weapons.length ? `${id}Weapons` : undefined, jobs: JOBS[id] && `${id}Jobs`,
    worth: WORTH[id], price: PRICE[id] ?? DRONE_PRICE[id],
});

function writeUnits() {
    const { ROWS, FOUND } = rules, kinds = Object.entries(KINDS), forces = table => list(Object.keys(table).map(side => `${side}${table === FORCES ? 'Forces' : 'Reinforcements'}`));
    const arrays = kinds.flatMap(([id, kind]) => [
        ...(kind.weapons.length ? [`constexpr Weapon ${id}Weapons[] = {\n${kind.weapons.map(weapon => `    ${weaponRecord(weapon)},\n`).join('')}};`] : []),
        ...(JOBS[id] ? [`constexpr std::string_view ${id}Jobs[] = ${list(JOBS[id].map(text))};`] : []),
    ]);
    const forceArrays = [[FORCES, 'Forces'], [REINFORCEMENTS, 'Reinforcements']].flatMap(([table, name]) => Object.entries(table).map(([side, ids]) => `constexpr KindId ${side}${name}[] = ${list(ids.map(kindId))};`));
    write('Private/Generated/UnitData.cpp', `
#include "../Tables.h"

namespace kombat {
namespace {

${arrays.join('\n')}

constexpr EnumArray<KindId, UnitKind> ALL_KINDS{{{
${kinds.map(([id, kind]) => `    ${kindRecord(id, kind)},\n`).join('')}}}};

constexpr EnumArray<PropId, PropKind> ALL_PROPS{{{
${Object.values(PROP_KINDS).map(({ n, w, l, h, solid }) => `    ${record({ name: text(n), halfWidth: w, halfLength: l, height: h, solid: flag(solid) })},\n`).join('')}}}};

${forceArrays.join('\n')}
constexpr std::span<const KindId> ALL_FORCES[] = ${forces(FORCES)};
constexpr std::span<const KindId> ALL_REINFORCEMENTS[] = ${forces(REINFORCEMENTS)};

} // namespace

const UnitKind& kindOf(KindId kind) { return ALL_KINDS[kind]; }
const PropKind& propKindOf(PropId prop) { return ALL_PROPS[prop]; }
std::span<const KindId> forcesOf(Faction faction) { return ALL_FORCES[static_cast<std::size_t>(faction)]; }
std::span<const KindId> reinforcementsOf(Faction faction) { return ALL_REINFORCEMENTS[static_cast<std::size_t>(faction)]; }

const EnumArray<Ground, std::string_view> GROUND_NAME{${list([list(rules.GROUND_NAME.map(text))])}};

// Cost of one metre by kind of ground. 0 means no way through.
const EnumArray<Drive, EnumArray<Ground, double>> TOLL{{{
${Object.values(TOLL).map(costs => `    {${list([list(costs)])}},\n`).join('')}}}};

const Discovery MAN_IN_WOODS${list(FOUND.manInWoods)}, VEHICLE_IN_WOODS${list(FOUND.vehicleInWoods)}, MAN_IN_TRENCH${list(FOUND.manInTrench)};

const EnumArray<Shape, ShapeText> SHAPES{{{
${Object.values(SHAPES).map(({ n, tip }) => `    {${text(n)}, ${text(tip)}},\n`).join('')}}}};
const EnumArray<Shape, OpenOrder> OPEN_ORDER{{{
${Object.keys(SHAPES).map(shape => `    ${list([list(rules.OPEN_ORDER[shape].map(list))])},\n`).join('')}}}};

const StartRows ROWS${record(ROWS)};

} // namespace kombat
`);
}

// ── People ──

function writePeople() {
    const heroes = Object.entries(HEROES).flatMap(([side, byKind]) => Object.entries(byKind).map(([kind, { n, trait, bio }]) => `    ${record({ faction: `Faction::${side}`, kind: kindId(kind), name: text(n), trait: traitId(trait), bio: text(bio) })},\n`));
    const names = Object.entries(NAMES).flatMap(([side, { first, last }]) => [`constexpr std::string_view ${side}First[] = ${list(first.map(text))};`, `constexpr std::string_view ${side}Last[] = ${list(last.map(text))};`]);
    write('Private/Generated/PeopleData.cpp', `
#include "../Tables.h"

namespace kombat {
namespace {

constexpr Hero ALL_HEROES[] = {
${heroes.join('')}};

${names.join('\n')}
constexpr NameLists ALL_NAMES[] = ${list(Object.keys(NAMES).map(side => `{${side}First, ${side}Last}`))};

} // namespace

const EnumArray<Trait, TraitText> TRAITS{{{
${Object.values(TRAITS).map(({ n, tip }) => `    {${text(n)}, ${text(tip)}},\n`).join('')}}}};

std::span<const Hero> heroes() { return ALL_HEROES; }
const NameLists& namesOf(Faction faction) { return ALL_NAMES[static_cast<std::size_t>(faction)]; }

} // namespace kombat
`);
}

// ── Campaign ──

function writeCampaign() {
    const { REWARD, XP } = rules, start = rules.newCampaign(1);
    const missions = MISSIONS.map(({ map, n, text: story, goal, limit, holder, skill, enemy }, i) => record({
        map: `MapId::${pascal(map)}`, name: text(n), text: text(story), goalName: text(goal.n), x: goal.x, z: goal.z, r: goal.r,
        win: list(goal.win), limit, holder, skill, enemy: `enemy${i + 1}`,
    }));
    write('Private/Generated/CampaignData.cpp', `
#include "Kombat/Campaign.h"
#include "../Tables.h"

namespace kombat {
namespace {

${MISSIONS.map(({ enemy }, i) => `constexpr KindId enemy${i + 1}[] = ${list(enemy.map(kindId))};`).join('\n')}
constexpr Mission ALL_MISSIONS[] = {
${missions.map(mission => `    ${mission},\n`).join('')}};
constexpr Recruit ALL_RECRUITS[] = ${list(RECRUITS.map(({ k, from }) => list([kindId(k), from])))};
constexpr Rank ALL_RANKS[] = ${list(RANKS.map(({ n, xp }) => list([text(n), xp])))};
constexpr KindId startArmy[] = ${list(start.army.map(({ k }) => kindId(k)))};

} // namespace

std::span<const Mission> missions() { return ALL_MISSIONS; }
std::span<const Recruit> recruits() { return ALL_RECRUITS; }
std::span<const Rank> ranks() { return ALL_RANKS; }

const StartOfCampaign START{${start.points}, startArmy};
const Reward REWARD${record(REWARD)};
const Experience XP${record(XP)};

} // namespace kombat
`);
}

// ── Maps ──

function mapFile(id) {
    const { n, text: look, goal, flank, shapes } = useMap(id), { kindMap, tallMap, steep, highMap } = rules, parts = [];
    const add = (size, method) => (...values) => { for (const value of values) { const bytes = Buffer.alloc(size); bytes[method](value); parts.push(bytes); } };
    const u8 = add(1, 'writeUInt8'), u16 = add(2, 'writeUInt16LE'), u32 = add(4, 'writeUInt32LE'), f64 = add(8, 'writeDoubleLE');
    const string = value => { const bytes = Buffer.from(value, 'utf8'); u16(bytes.length); parts.push(bytes); };
    const place = ({ x, z, r, n: name }) => { f64(x, z, r); string(name); };
    const floats = values => { const bytes = Buffer.alloc(values.length * 4); values.forEach((value, i) => bytes.writeFloatLE(value, i * 4)); parts.push(bytes); };

    parts.push(Buffer.from('KMAP')); u32(LAYOUT_VERSION);
    string(id); string(n); string(look);
    place(goal);
    u8(flank ? 1 : 0);
    if (flank) place(flank);
    u32(GX, GZ);
    parts.push(Buffer.from(kindMap), Buffer.from(tallMap));
    floats(steep); floats(highMap);
    u32(shapes.TRENCHES.length);
    for (const line of shapes.TRENCHES) { u32(line.length); for (const point of line) f64(...point); }
    u32(shapes.HOUSES.length);
    for (const house of shapes.HOUSES) f64(...house.slice(0, 5));
    u32(shapes.PROPS.length);
    for (const { k, x, z, turn } of shapes.PROPS) { u8(ENUMS.PropId[1].indexOf(k)); f64(x, z, turn); }
    return Buffer.concat(parts);
}

function writeMaps() {
    fs.mkdirSync(MAP_FOLDER, { recursive: true });
    for (const id of Object.keys(MAPS)) fs.writeFileSync(path.join(MAP_FOLDER, `${id}.kmap`), mapFile(id));
}

writeIds();
writeNumbers();
writeUnits();
writePeople();
writeCampaign();
writeMaps();
console.log(`${Object.keys(KINDS).length} kinds of unit, ${weaponIds.length} weapons, ${MISSIONS.length} missions, ${Object.keys(MAPS).length} maps`);
