// The view over the battlefield: where it looks, how it glides there, and the way between screen and ground.
/* global Client, THREE, MW, MH, mid, ground, surface */
Client.createCamera = ({ viewport, timeline, onMove }) => {
    const NEAREST = 60;
    const FARTHEST = 680;
    const MAP_EDGE = 20;
    const LONGEST_DRAG = 60; // metres per event, so a finger near the horizon cannot fling the map away
    const HIGHEST_GROUND = 60; // no terrain is above this, so the search for the ground starts here

    /** The spot on the ground in the middle of the view, how far away the camera is, and its heading. */
    const pose = { x: 500, z: 1180, distance: 260, yaw: 0 };
    const lens = new THREE.PerspectiveCamera(35, 1, 5, 2600);

    // One glide at a time. `distance` or `yaw` is null when the glide leaves it alone.
    const glide = {
        on: false,
        start: 0,
        ms: 0,
        from: { ...pose },
        to: { x: null, z: null, distance: null, yaw: null },
    };
    let shaking = 0;

    const raycaster = new THREE.Raycaster();
    const pointer = new THREE.Vector2();
    const projected = new THREE.Vector3();
    const screenPoint = { x: 0, y: 0, visible: false };
    const grip = { x: 0, z: 0 };
    const release = { x: 0, z: 0 };

    /** Brings the lens in line with the pose. Call it after changing the pose. */
    function apply() {
        pose.distance = mid(pose.distance, NEAREST, FARTHEST);
        pose.x = mid(pose.x, MAP_EDGE, MW - MAP_EDGE);
        pose.z = mid(pose.z, MAP_EDGE, MH - MAP_EDGE);
        const height = ground(pose.x, pose.z);
        const pitch = 0.87 + mid((pose.distance - NEAREST) / 620, 0, 1) * 0.33; // steeper from high up
        const back = Math.cos(pitch) * pose.distance;
        lens.position.set(
            pose.x - Math.sin(pose.yaw) * back,
            height + Math.sin(pitch) * pose.distance,
            pose.z + Math.cos(pose.yaw) * back
        );
        lens.lookAt(pose.x, height, pose.z);
        // Shift the picture up, so that the dock does not cover the middle.
        const { width, height: tall, dock } = viewport;
        lens.aspect = width / tall;
        lens.setViewOffset(width, tall, 0, (dock - 60) / 2, width, tall);
        lens.updateMatrixWorld();
        onMove(pose.x, height, pose.z, pose.distance);
    }

    /** Writes the spot on the ground under a screen position into `out`. Returns null above the horizon. */
    function groundAt(screenX, screenY, out = { x: 0, z: 0 }) {
        pointer.set((screenX / viewport.width) * 2 - 1, 1 - (screenY / viewport.height) * 2);
        raycaster.setFromCamera(pointer, lens);
        const { origin, direction } = raycaster.ray;
        if (direction.y > -0.05) return null;
        const isBelow = t =>
            origin.y + direction.y * t < ground(origin.x + direction.x * t, origin.z + direction.z * t);
        // Walk along the ray until it is under the ground, then close in on the crossing.
        let below = Math.max(0, (HIGHEST_GROUND - origin.y) / direction.y);
        let above = below;
        for (let i = 0; i < 400 && !isBelow(below); i++) {
            above = below;
            below += 5;
        }
        for (let i = 0; i < 8; i++) {
            const middle = (below + above) / 2;
            if (isBelow(middle)) below = middle;
            else above = middle;
        }
        out.x = origin.x + direction.x * below;
        out.z = origin.z + direction.z * below;
        return out;
    }

    /** Screen position of a point in the world. The result is reused by the next call: copy what you keep. */
    function project(x, y, z) {
        projected.set(x, y, z).project(lens);
        screenPoint.x = ((projected.x + 1) / 2) * viewport.width;
        screenPoint.y = ((1 - projected.y) / 2) * viewport.height;
        screenPoint.visible = projected.z < 1;
        return screenPoint;
    }

    /** Pulls the ground along with a finger, so the same spot stays under it. */
    function drag(fromX, fromY, toX, toY) {
        if (!groundAt(fromX, fromY, grip) || !groundAt(toX, toY, release)) return;
        pose.x += mid(grip.x - release.x, -LONGEST_DRAG, LONGEST_DRAG);
        pose.z += mid(grip.z - release.z, -LONGEST_DRAG, LONGEST_DRAG);
        apply();
    }

    /** Zooms while the ground under this screen position stays put. */
    function zoomAt(screenX, screenY, factor) {
        const held = groundAt(screenX, screenY, grip);
        pose.distance *= factor;
        apply();
        if (!held || !groundAt(screenX, screenY, release)) return;
        pose.x += mid(grip.x - release.x, -80, 80);
        pose.z += mid(grip.z - release.z, -80, 80);
        apply();
    }

    /** Moves by steps to the right and down as seen on the screen. */
    function slide(right, down) {
        pose.x += right * Math.cos(pose.yaw) - down * Math.sin(pose.yaw);
        pose.z += right * Math.sin(pose.yaw) + down * Math.cos(pose.yaw);
        apply();
    }

    function startGlide(to, ms) {
        Object.assign(glide.from, pose);
        Object.assign(glide.to, { x: null, z: null, distance: null, yaw: null }, to);
        glide.start = performance.now();
        glide.ms = Client.prefersCalm() ? 0 : ms;
        glide.on = true;
        step(glide.start);
    }

    /** Glides to a spot and resolves when it should be there, even if the player took over on the way. */
    function lookAt(x, z, { distance = null, ms = 450 } = {}) {
        startGlide({ x, z, distance }, ms);
        return timeline.wait(glide.ms);
    }

    /** Turns the view. A second tap during a turn adds to it instead of cutting it short. */
    function turn(angle) {
        const from = glide.on && glide.to.yaw !== null ? glide.to.yaw : pose.yaw;
        startGlide({ yaw: from + angle }, 300);
    }

    /** Looks at a spot only if it is off the screen or behind the panels. */
    async function bringIntoView(x, z) {
        if (!isInView(x, surface(x, z), z, { left: 40, right: 60, top: 90, bottom: 40 })) await lookAt(x, z);
    }

    /** True when a point lies on the open part of the picture, this far from its edges. */
    function isInView(x, y, z, { left, right, top, bottom }) {
        const at = project(x, y, z);
        return (
            at.x >= left &&
            at.x <= viewport.width - right &&
            at.y >= top &&
            at.y <= viewport.height - viewport.dock - bottom
        );
    }

    const glideTo = (name, share) => {
        const { from, to } = glide;
        if (to[name] !== null) pose[name] = from[name] + (to[name] - from[name]) * share;
    };

    /** Moves a running glide on. Returns true while it needs more frames. */
    function step(now) {
        if (!glide.on) return false;
        const share = glide.ms ? mid((now - glide.start) / glide.ms, 0, 1) : 1;
        const eased = Client.smoothstep(share);
        glideTo('x', eased);
        glideTo('z', eased);
        glideTo('distance', eased);
        glideTo('yaw', eased);
        glide.on = share < 1;
        apply();
        return glide.on;
    }

    /** Rattles the picture after a big shot or blast. */
    function shake(strength) {
        if (!Client.prefersCalm()) shaking = Math.max(shaking, strength);
    }

    /** Moves the lens a little, just before drawing. Returns true while it needs more frames. */
    function stepShake(dt) {
        if (!shaking) return false;
        lens.position.x += (Math.random() - 0.5) * shaking;
        lens.position.y += (Math.random() - 0.5) * shaking;
        shaking *= Math.pow(0.86, dt * 60);
        if (shaking > 0.01) return true;
        shaking = 0;
        apply();
        return true;
    }

    return {
        pose,
        lens,
        apply,
        groundAt,
        project,
        isInView,
        drag,
        zoomAt,
        slide,
        turn,
        lookAt,
        bringIntoView,
        step,
        shake,
        stepShake,
        stopGlide: () => (glide.on = false),
    };
};
