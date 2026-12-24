// The dark parts of the map: everything that none of the player's units can see.
// Looking from every unit at 2240 cells adds up on a slow phone, so what each unit sees is kept until that unit or a
// smoke screen changes. After a move only the unit that moved looks around again; when an enemy acts, nobody does.
/* global Client, KINDS, MW, MH, clear */
Client.createFogOfWar = ({ terrain }) => {
    const COLUMNS = 40;
    const ROWS = 56;
    const NEAR = 40; // metres around a unit that are never dark
    const EYE_LEVEL = 1.5; // the height of what is looked at

    const lit = new Uint8Array(COLUMNS * ROWS);
    const merged = new Uint8Array(COLUMNS * ROWS);
    const viewById = new Map(); // unit id -> { key, cells }
    const spot = { x: 0, z: 0 };
    let isDrawn = false;

    function lookAround(battle, unit, cells) {
        const { sight, eye } = KINDS[unit.k];
        for (let row = 0; row < ROWS; row++) {
            for (let column = 0; column < COLUMNS; column++) {
                spot.x = ((column + 0.5) * MW) / COLUMNS;
                spot.z = ((row + 0.5) * MH) / ROWS;
                const distance = Math.hypot(unit.x - spot.x, unit.z - spot.z);
                const canSee =
                    distance < NEAR || (distance < sight && clear(battle, unit, eye, spot, EYE_LEVEL));
                cells[row * COLUMNS + column] = canSee ? 255 : 0;
            }
        }
    }

    function viewOf(battle, unit, smokeKey) {
        const key = `${unit.k} ${unit.x} ${unit.z} ${smokeKey}`;
        let view = viewById.get(unit.id);
        if (!view) viewById.set(unit.id, (view = { key: '', cells: new Uint8Array(COLUMNS * ROWS) }));
        if (view.key !== key) {
            view.key = key;
            lookAround(battle, unit, view.cells);
        }
        return view.cells;
    }

    function update(battle) {
        const smokeKey = battle.smokes.map(({ x, z, r }) => `${x},${z},${r}`).join(';');
        const mine = battle.units.filter(unit => unit.side === Client.PLAYER);
        for (const id of viewById.keys()) if (!mine.some(unit => unit.id === id)) viewById.delete(id);

        merged.fill(0);
        for (const unit of mine) {
            const cells = viewOf(battle, unit, smokeKey);
            for (let i = 0; i < merged.length; i++) merged[i] |= cells[i];
        }
        if (isDrawn && merged.every((value, i) => value === lit[i])) return;
        lit.set(merged);
        isDrawn = true;
        terrain.setFog(lit, COLUMNS, ROWS);
    }

    /** For another battle, perhaps on another map. */
    function forget() {
        viewById.clear();
        isDrawn = false;
    }

    return { update, clear: forget };
};
