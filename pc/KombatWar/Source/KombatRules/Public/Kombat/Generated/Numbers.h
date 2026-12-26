// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.
#pragma once

namespace kombat {

// ── map.js ──
inline constexpr int GX = 200; // cells across and down
inline constexpr int GZ = 280; // cells across and down
inline constexpr int GOAL_WIN = 5; // rounds of holding the goal alone that win a single battle
inline constexpr double MW = 1000; // map width and height
inline constexpr double MH = 1400; // map width and height
inline constexpr double CELL = 5; // lookup tables hold one value per 5 x 5 m cell
inline constexpr double PROP_SCALE = 1.6; // like the vehicles, they are a good deal larger than life, or they would be specks on a phone
inline constexpr double BRIDGE_DECK = 3.6;
inline constexpr double WATER_LEVEL = 1.2;

// ── sight.js ──
inline constexpr double SIGHT_STEP = 6; // a sight line is tested every 6 m
inline constexpr double TREE_HEIGHT = 9;
inline constexpr double LEAVES_LIMIT = 32; // metres of wood that a sight line can pass through
inline constexpr double SMOKE_HEIGHT = 25; // smoke hides the line if either end is below this
inline constexpr double SQUAD_REACH = 20; // no soldier stands further than this from the middle of his squad
inline constexpr double SMALL_IN_SKY = 0.5; // share of its sight at which a unit without radar notices a drone
inline constexpr double SMOKE_DENSE = 0.85; // the thin outer edge of a cloud can be seen through

// ── movement.js ──
inline constexpr double SWIM_TOLL = 3;
inline constexpr double NO_WAY = 1000000000;
inline constexpr double MIN_MOVE = 3; // metres a unit must have left to move at all
inline constexpr double LEG_STEP = 2.5; // a leg's cost is sampled this often
inline constexpr double WALK_STEP = 7.5; // while walking, a unit looks where it is going this often
inline constexpr double STRAIGHTEN = 1.02; // a straight line may cost 2% more than the winding path it replaces

// ── squads.js ──
inline constexpr double FORM_COST = 10; // metres of movement to change shape
inline constexpr double SHELTER_REACH = 18; // men look for shelter this far from the place they were sent to
inline constexpr double WALL_COVER_RANGE = 4; // this close to a wall a man can use it
inline constexpr double PROP_COVER_RANGE = 3; // and this close to a wrecked car, sandbags and the like
inline constexpr double MAN_HEIGHT = 1.3;
inline constexpr double BOARD_COST = 15;
inline constexpr double BOARD_RANGE = 30;
inline constexpr double UNLOAD_RANGE = 25;
inline constexpr double BAIL_OUT_CHANCE = 0.5; // for each man when his vehicle is destroyed

// ── crews.js ──
inline constexpr int EYES_BONUS = 2;
inline constexpr double AIM_BONUS = 0.1;
inline constexpr double LEGS_BONUS = 0.15;
inline constexpr double RELIEF_AIM = 0.2; // how much worse the man shoots or flies who takes over
inline constexpr double CREW_ESCAPE = 0.6; // chance for each of the crew to get out of a destroyed vehicle

// ── pilots.js ──
inline constexpr double LAUNCH_AHEAD = 12; // metres in front of the team

// ── combat.js ──
inline constexpr int SMOKE_ROUNDS = 2; // rest of this round and all of the next
inline constexpr int SCAR_LIMIT = 40;
inline constexpr double FRONT_ARC = 0.9; // radians away from straight ahead
inline constexpr double SIDE_ARC = 2.3; // radians away from straight ahead
inline constexpr double SKILL_AIM = 0.05; // each rank of experience adds this share to the chance to hit
inline constexpr double WALL_LEAK = 0.15; // share of a blast that gets past a building
inline constexpr double AIR_DEFENCE_AIM = 0.7; // share of its chance to hit that an anti-air weapon keeps against something as small as a drone
inline constexpr double DRONE_AIM = 0.15; // the same for every other weapon
inline constexpr double DRONE_REACH = 200; // and those can only try this close, in metres
inline constexpr double AIR_GUARD = 0.7; // what each defender near the target leaves of a dive's chance to hit
inline constexpr double MG_SCREEN = 0.96; // what each defender near the target leaves of a dive's chance to hit
inline constexpr double DOWNED = 0.25; // share of missed dives that end in the air instead of beside the target
inline constexpr double MG_SCREEN_RANGE = 130; // machine guns this close to a diving drone's target shoot at it
inline constexpr double AIR_GUARD_RANGE = 280; // anti-air weapons cover everything this close to them against diving drones
inline constexpr double CORRECTED = 0.5; // share of its scatter that artillery keeps when a spotter drone watches the target
inline constexpr double BOUNCE = 0.06;

// ── deploy.js ──
inline constexpr int FLANK_ROOM = 2; // units a side can start on the flank
inline constexpr double HOME_DEPTH = 175; // metres
inline constexpr double MAP_MARGIN = 20; // nobody starts closer to the edge than this
inline constexpr double FLANK_CHANCE = 0.5; // how often the computer uses its own
inline constexpr double PLACE_SEARCH = 40; // a tap this close to a free spot finds it
inline constexpr double START_SPACING = 40;

// ── turns.js ──
inline constexpr int ROUND_LIMIT = 25;
inline constexpr double HIGH_GROUND = 13;

// ── ai.js ──
inline constexpr double WORTH_FIRING = 0.12; // a shot must promise at least this much
inline constexpr double RIDE_BEYOND = 300; // a squad further than this from where it is going looks for a lift
inline constexpr double DROP_WITHIN = 190; // the vehicle lets it out this close to the bridge
inline constexpr double DANGER_WITHIN = 420;

// ── campaign.js ──
inline constexpr int ARMY_LIMIT = 12;
inline constexpr int LOSSES_ALLOWED = 2; // this many lost battles in a row end the campaign
inline constexpr int LAST_RESERVE = 8; // points that a beaten army always gets, enough for two rifle squads
inline constexpr double REPAIR_SHARE = 0.5; // a full repair costs this share of the price of a new one
inline constexpr double NEW_VEHICLE_XP = 0.5; // share of its experience that a crew can use in another vehicle

} // namespace kombat
