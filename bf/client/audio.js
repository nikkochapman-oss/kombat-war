// Places the sounds of sound.js in the scene: quieter with distance, left or right as seen on the screen.
/* global Client, Sound, mid */
Client.createAudio = ({ camera, settings }) => {
    const { pose } = camera;
    const ENGINE_LOOPS = ['engine_track', 'engine_wheel', 'drone', 'steps'];

    // Browsers block or break audio in many ways. None of them may ever stop the game.
    function safely(action) {
        try {
            action();
        } catch {
            // Silence is fine.
        }
    }

    /** Plays a sound at a spot on the map, or in the middle of the view. `size` is 0..1, `shots` the length of a burst. */
    function play(name, x = pose.x, z = pose.z, size = 0.5, shots = undefined) {
        if (settings.mute) return;
        const dx = x - pose.x;
        const dz = z - pose.z;
        const toTheRight = dx * Math.cos(pose.yaw) + dz * Math.sin(pose.yaw);
        const near = mid(1.15 - Math.hypot(dx, dz) / 700 - pose.distance / 1400, 0.15, 1);
        safely(() => Sound.play(name, { near, pan: mid(toTheRight / 250, -0.8, 0.8), size, shots }));
    }

    /** A short buzz of the phone for a heavy blast. */
    function rumble() {
        if (!settings.mute) safely(() => navigator.vibrate?.(35));
    }

    const loop = (name, isOn) => safely(() => Sound.loop(name, isOn && !settings.mute));

    /** Hands the player's sound setting on to sound.js. */
    const applyMute = () => safely(() => Sound.setMuted(settings.mute));
    applyMute();

    return {
        play,
        loop,
        rumble,
        applyMute,
        /** Browsers only allow sound from inside a tap, so this is called on every one. */
        unlock: () => safely(() => Sound.unlock()),
        startAmbience: () => loop('ambient', true),
        stopEngines: () => ENGINE_LOOPS.forEach(name => loop(name, false)),
    };
};
