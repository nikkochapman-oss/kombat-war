// The rules of the test battle in rules.wasm. See bridge.cpp for the lines they understand.
/* global GX, GZ */
window.createRules = async () => {
    const { exports, bytesOf, send, ask } = await window.openRules(window.RULES_WASM);
    const { memory, load_map, reach_grid, light_grid } = exports;
    for (const map of window.KMAPS) if (!load_map(send(bytesOf(map)))) throw new Error('The map does not fit these rules');

    return {
        ask,
        /** Where a unit can go this turn, in the form that terrain.setReach() takes. */
        reachOf(id) {
            const limit = ask(`reach ${id}`);
            return { cost: new Float32Array(memory.buffer, reach_grid(), GX * GZ), limit };
        },
        /** One byte for every cell of the map: 255 where one of ours can see. */
        light() {
            ask('light');
            return new Uint8Array(memory.buffer, light_grid(), GX * GZ);
        },
    };
};
