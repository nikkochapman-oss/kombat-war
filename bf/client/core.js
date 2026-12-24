// Kombat-War 3D client: the shared namespace, names used everywhere and small helpers.
//
// Every file in bf/client/ adds one factory to `Client`. A factory receives everything it needs as arguments and
// returns a small object, so any part can be swapped (for a PC version, say) without touching the others.
// app.js is the only file that builds the parts and connects them. Rules come from bf/core/ and data.js as plain
// functions; each file lists the ones it uses in its `global` comment.
/* global THREE */
(() => {
    const motionQuery = matchMedia('(prefers-reduced-motion: reduce)');

    window.Client = {
        // The player is always side 0 in the rules, whichever faction he picked.
        PLAYER: 0,
        ENEMY: 1,

        FACTIONS: {
            UA: { name: 'Ukraine', flagged: '🇺🇦 Ukraine', color: 0x4d9bff },
            RU: { name: 'Russia', flagged: '🇷🇺 Russia', color: 0xff5a3c },
            BOTH: { flagged: '🇺🇦 Ukraine and 🇷🇺 Russia' },
        },

        /** True when the player asked the system for less motion. */
        prefersCalm: () => motionQuery.matches,

        /** Tells the browser about an error that the game survived, just as if nobody had caught it. */
        reportError(error) {
            if (window.reportError) window.reportError(error);
            else console.error(error);
        },

        byId: id => document.getElementById(id),

        /** Overview of a map, taken from the drawn battlefield by tools/map-pictures.py. */
        mapPicture: id => `photos/maps/${id}.jpg`,

        /**
         * Builds one element. Text is always added as text nodes, so names from data files need no escaping,
         * and no markup or inline style is parsed, so a strict content policy has nothing to block.
         */
        element(tag, attributes = {}, ...children) {
            const node = document.createElement(tag);
            for (const [name, value] of Object.entries(attributes)) {
                if (value === undefined || value === null || value === false) continue;
                if (name === 'onclick') node.addEventListener('click', value);
                else node.setAttribute(name, value === true ? '' : value);
            }
            for (const child of children.flat()) if (child || child === 0) node.append(child);
            return node;
        },

        /** A deep copy of rules state, which is always plain data. */
        cloneState: state => JSON.parse(JSON.stringify(state)),

        smoothstep: t => t * t * (3 - 2 * t),

        /** The signed turn, in radians, that takes one heading to another the short way round. */
        turnBetween(from, to) {
            const full = Math.PI * 2;
            return ((((to - from + Math.PI) % full) + full) % full) - Math.PI;
        },

        /** Share of the way to go this frame, so that easing looks the same at 30, 60 and 120 frames per second. */
        easeShare: (sharePerFrameAt60, dt) => 1 - Math.pow(1 - sharePerFrameAt60, dt * 60),

        point: (x, y, z) => new THREE.Vector3(x, y, z),
    };
})();
