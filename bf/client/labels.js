// Page elements that hang over a spot on the battlefield: health bars, the length of a path, rising notes.
/* global Client, surface */
Client.createLabels = ({ layer, camera, requestFrame }) => {
    const NOTE_MS = 1300;
    const NOTE_RISE = 46; // pixels
    const TAG_HEIGHT = 4; // metres above the ground

    const labels = [];
    let pathTag = null;

    /**
     * Hangs an element over a point. `anchor` is a CSS translate that says which part of the element sits there,
     * `lift` moves it up by pixels. Change x, y, z and shown at will; step() follows.
     */
    function add(element, { x = 0, y = 0, z = 0, lift = 0, anchor = '' } = {}) {
        const label = {
            element,
            x,
            y,
            z,
            lift,
            anchor,
            shown: true,
            born: 0,
            lastX: NaN,
            lastY: NaN,
            visible: true,
        };
        layer.append(element);
        labels.push(label);
        requestFrame();
        return label;
    }

    function remove(label) {
        const at = labels.indexOf(label);
        if (at < 0) return;
        labels.splice(at, 1);
        label.element.remove();
    }

    /** A few words that rise and fade. The tone is 'plain', 'good' or 'bad' for the player. */
    function note(text, x, z, tone = 'plain') {
        const element = Client.element('div', { class: `note ${tone}` }, text);
        const label = add(element, { x, y: surface(x, z) + TAG_HEIGHT, z, anchor: 'translate(-50%, -140%)' });
        label.born = performance.now();
    }

    /** The one tag at the end of a planned path. Call without arguments to take it away. */
    function showPathTag(text, x, z) {
        if (pathTag) remove(pathTag);
        pathTag = null;
        if (!text) return;
        const element = Client.element('div', { class: 'spot' }, text);
        pathTag = add(element, { x, y: surface(x, z) + TAG_HEIGHT, z, anchor: 'translate(-50%, -160%)' });
    }

    /** Puts one label in place. Styles are only written when something changed, so a still picture costs nothing. */
    function place(label, rise) {
        const at = camera.project(label.x, label.y, label.z);
        const x = Math.round(at.x * 10) / 10;
        const y = Math.round((at.y - label.lift - rise) * 10) / 10;
        if (at.visible !== label.visible) {
            label.visible = at.visible;
            label.element.style.visibility = at.visible ? '' : 'hidden';
        }
        if (x === label.lastX && y === label.lastY) return;
        label.lastX = x;
        label.lastY = y;
        label.element.style.transform = `translate(${x}px, ${y}px) ${label.anchor}`;
    }

    /** Follows the camera after each frame. Returns true while a note is still rising. */
    function step(now) {
        let rising = false;
        for (let i = labels.length - 1; i >= 0; i--) {
            const label = labels[i];
            if (!label.shown) continue;
            if (!label.born) {
                place(label, 0);
                continue;
            }
            const age = Math.max(0, now - label.born) / NOTE_MS;
            if (age >= 1) {
                remove(label);
                continue;
            }
            place(label, age * NOTE_RISE);
            label.element.style.opacity = 1 - age * age;
            rising = true;
        }
        return rising;
    }

    function clear() {
        for (const label of labels) label.element.remove();
        labels.length = 0;
        pathTag = null;
    }

    return { add, remove, note, showPathTag, step, clear };
};
