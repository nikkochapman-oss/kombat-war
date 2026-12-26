// Loads the rules the way the page does (plain scripts sharing one global scope), so the tests see what the game sees.
const fs = require('fs'), path = require('path'), vm = require('vm');

const ROOT = path.join(__dirname, '..', '..');
const FILES = ['game.js', 'bf/data.js', 'bf/core/map.js', 'bf/core/maps.js', 'bf/core/sight.js', 'bf/core/movement.js', 'bf/core/squads.js', 'bf/core/crews.js', 'bf/core/pilots.js', 'bf/core/combat.js', 'bf/core/deploy.js', 'bf/core/turns.js', 'bf/core/ai.js', 'bf/core/campaign.js'];

const context = vm.createContext({ console });
for (const file of FILES) vm.runInContext(fs.readFileSync(path.join(ROOT, file), 'utf8'), context, { filename: file });

/** Any global of the game by name: const { doMove, KINDS } = rules. */
const rules = new Proxy({}, { get: (_, name) => vm.runInContext(name, context) });

/** The drawing code of the terrain, without a screen: enough to ask where the fields and plants are. */
function loadTerrain() {
    for (const file of ['bf/three.min.js', 'bf/terrain.js']) vm.runInContext(fs.readFileSync(path.join(ROOT, file), 'utf8'), context, { filename: file });
    return rules.Terrain;
}

const copy = value => JSON.parse(JSON.stringify(value));
const weapon = (kind, id) => rules.KINDS[kind].weapons.find(w => w.id === id);

/** A battle with only the given units, [side, kind, x, z, face], where all of side 0 acts first. */
function scene(...list) {
    const state = rules.newBattle('UA', 1);
    state.units = []; state.orders = []; state.side = 0; state.at = 0;
    for (const [side, kind, x, z, face = 0] of list) rules.addUnit(state, side, kind, x, z).face = face;
    state.order = state.units.map(u => ({ id: u.id, side: u.side, score: 0, why: [] })).sort((a, b) => a.side - b.side);
    return state;
}

/** The left end of a flat, open strip 200 m long, found from the map so that the tests survive map changes. */
const field = (() => {
    const { kindAt, clear, G } = rules;
    const isOpen = (x, z) => {
        for (let along = -20; along <= 220; along += 5) for (const aside of [-30, 0, 30]) if (kindAt(x + along, z + aside) !== G.FIELD) return false;
        return clear({ smokes: [] }, { x, z }, 1.3, { x: x + 200, z }, 1);
    };
    for (let z = 100; z < 1300; z += 10) for (let x = 100; x < 750; x += 10) if (isOpen(x, z)) return { x, z };
    throw new Error('the map has no open ground');
})();

/** Play a whole battle, computer against computer. */
const selfPlay = (faction, seed, onStep, size = 'full', map = 'river') => playOut(rules.newBattle(faction, seed, size, null, map), onStep);
function playOut(state, onStep = () => {}) {
    while (!state.over) {
        let events, steps = 0;
        while ((events = rules.aiStep(state))) { onStep(state, events); if (++steps > 60) throw new Error('the computer never finishes its turn'); }
        rules.endSide(state);
    }
    return state;
}

module.exports = { rules, loadTerrain, copy, weapon, scene, field, selfPlay, playOut, ROOT, FILES };
