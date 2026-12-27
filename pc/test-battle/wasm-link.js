// Opens rules that were compiled for the browser and travel as text. A line goes in, JSON comes out: see Talk.h.
/* global WebAssembly */
window.openRules = async packed => {
    const OK = 0;
    const bytesOf = text => Uint8Array.from(atob(text), letter => letter.charCodeAt(0));
    // The C++ library wants to know how to write to a file. The rules never do.
    const noFiles = { fd_close: () => OK, fd_seek: () => OK, fd_write: () => OK };
    const { instance } = await WebAssembly.instantiate(bytesOf(packed), { wasi_snapshot_preview1: noFiles });
    const { memory, buffer, run, answer_length, _initialize } = instance.exports;
    _initialize();

    /** Puts bytes where the rules read them, and says how many. */
    function send(bytes) {
        new Uint8Array(memory.buffer).set(bytes, buffer());
        return bytes.length;
    }

    const writer = new TextEncoder();
    const reader = new TextDecoder();
    function ask(line) {
        const at = run(send(writer.encode(line)));
        return JSON.parse(reader.decode(new Uint8Array(memory.buffer, at, answer_length())));
    }
    return { exports: instance.exports, bytesOf, send, ask };
};
