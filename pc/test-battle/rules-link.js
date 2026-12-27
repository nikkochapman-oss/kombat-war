// Talks to the C++ rules in rules.wasm: a line of text goes in, JSON comes out. See bridge.cpp for the lines.
/* global WebAssembly, GX, GZ */
window.createRules = async () => {
    const OK = 0;
    const bytesOf = text => Uint8Array.from(atob(text), letter => letter.charCodeAt(0));
    // The C++ library wants to know how to write to a file. The rules never do.
    const noFiles = { fd_close: () => OK, fd_seek: () => OK, fd_write: () => OK };
    const { instance } = await WebAssembly.instantiate(bytesOf(window.RULES_WASM), { wasi_snapshot_preview1: noFiles });
    const { memory, buffer, load_map, run, answer_length, reach_grid, light_grid, _initialize } = instance.exports;
    _initialize();

    function send(bytes) {
        new Uint8Array(memory.buffer).set(bytes, buffer());
        return bytes.length;
    }

    if (!load_map(send(bytesOf(window.VILLAGE_KMAP)))) throw new Error('The map does not fit these rules');

    const writer = new TextEncoder();
    const reader = new TextDecoder();
    function ask(line) {
        const at = run(send(writer.encode(line)));
        return JSON.parse(reader.decode(new Uint8Array(memory.buffer, at, answer_length())));
    }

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
