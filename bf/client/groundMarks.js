// Flat shapes that lie on the ground: rings around units, movement paths, blast zones.
/* global Client, THREE, surface */
Client.createGroundMarks = ({ scene, requestFrame }) => {
    const LIFT = 0.7; // metres above the ground, so the shape does not sink into a slope
    const RING_STEPS = 72;
    const UNIT_RING_STEPS = 48;
    const MAN_RING_STEPS = 14;
    const DASH = 5; // metres
    const DASH_GAP = 4;
    const RIBBON_STEP = 6; // metres between the points of a ribbon, to follow the ground

    const paint = (color, opacity) =>
        new THREE.MeshBasicMaterial({
            color,
            opacity,
            transparent: true,
            depthWrite: false,
            depthTest: false,
            side: THREE.DoubleSide,
        });

    const PAINT = {
        path: paint(0xffffff, 0.9),
        range: paint(0xff6a4a, 0.7),
        aim: paint(0xffd45c, 0.85),
        blocked: paint(0x8a8a80, 0.8),
        lethal: paint(0xff3a22, 0.42),
        severe: paint(0xff8a2a, 0.3),
        light: paint(0xffd45c, 0.2),
        covered: paint(0x7dff8a, 0.95),
        uncovered: paint(0xffffff, 0.9),
        smoke: paint(0xffffff, 0.35),
        area: paint(0xffd45c, 0.2),
        areaEdge: paint(0xffd45c, 0.85),
        danger: paint(0xff6a4a, 0.18),
        dangerEdge: paint(0xff6a4a, 0.75),
        selected: paint(0xffffff, 0.95),
        UA: paint(Client.FACTIONS.UA.color, 0.75),
        RU: paint(Client.FACTIONS.RU.color, 0.75),
    };

    const marks = [];

    function makeMesh(positions, triangles, material, order) {
        const geometry = new THREE.BufferGeometry();
        geometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
        geometry.setIndex(triangles);
        const mesh = new THREE.Mesh(geometry, material);
        mesh.renderOrder = order;
        mesh.frustumCulled = false; // the points move, so stored bounds would go stale
        return mesh;
    }

    function addMark(mesh) {
        scene.add(mesh);
        marks.push(mesh);
        requestFrame();
    }

    function writeRing(positions, x, z, inner, outer, steps) {
        let at = 0;
        for (let i = 0; i <= steps; i++) {
            const angle = (i / steps) * Math.PI * 2;
            for (let edge = 0; edge < 2; edge++) {
                const radius = edge ? outer : inner;
                const px = x + Math.sin(angle) * radius;
                const pz = z + Math.cos(angle) * radius;
                positions[at++] = px;
                positions[at++] = surface(px, pz) + LIFT;
                positions[at++] = pz;
            }
        }
    }

    function ringTriangles(steps) {
        const triangles = [];
        for (let i = 0; i < steps; i++) {
            const a = i * 2;
            triangles.push(a, a + 1, a + 2, a + 1, a + 3, a + 2);
        }
        return triangles;
    }

    function makeRing(x, z, inner, outer, steps, material, order) {
        const positions = new Float32Array((steps + 1) * 6);
        writeRing(positions, x, z, inner, outer, steps);
        return makeMesh(positions, ringTriangles(steps), material, order);
    }

    /** A ring, or a disc when the inner radius is 0. */
    function ring(x, z, inner, outer, material, order = 5) {
        addMark(makeRing(x, z, inner, outer, RING_STEPS, material, order));
    }

    /** Adds a strip along a list of [x, z] points to a mesh in the making. */
    function appendRibbon({ positions, triangles }, points, halfWidth, lift) {
        for (let i = 1; i < points.length; i++) {
            const [ax, az] = points[i - 1];
            const [bx, bz] = points[i];
            const length = Math.hypot(bx - ax, bz - az);
            if (!length) continue;
            const steps = Math.ceil(length / RIBBON_STEP);
            const sideX = (-(bz - az) / length) * halfWidth;
            const sideZ = ((bx - ax) / length) * halfWidth;
            for (let k = 0; k <= steps; k++) {
                const x = ax + ((bx - ax) * k) / steps;
                const z = az + ((bz - az) * k) / steps;
                const y = surface(x, z) + lift;
                const next = positions.length / 3;
                positions.push(x + sideX, y, z + sideZ, x - sideX, y, z - sideZ);
                if (k) triangles.push(next - 2, next - 1, next, next - 1, next + 1, next);
            }
        }
    }

    const addShape = ({ positions, triangles }, material) =>
        addMark(makeMesh(new Float32Array(positions), triangles, material, 6));

    /** A line along a list of [x, z] points. */
    function ribbon(points, halfWidth, material, lift = LIFT) {
        const shape = { positions: [], triangles: [] };
        appendRibbon(shape, points, halfWidth, lift);
        addShape(shape, material);
    }

    /** A straight dashed line between two spots, as one mesh. */
    function dashes(from, to, halfWidth, material, lift = LIFT) {
        const shape = { positions: [], triangles: [] };
        const length = Math.hypot(to.x - from.x, to.z - from.z);
        const at = metres => [
            from.x + ((to.x - from.x) * metres) / length,
            from.z + ((to.z - from.z) * metres) / length,
        ];
        for (let start = 0; start < length; start += DASH + DASH_GAP) {
            appendRibbon(shape, [at(start), at(Math.min(length, start + DASH))], halfWidth, lift);
        }
        addShape(shape, material);
    }

    function clear() {
        for (const mesh of marks) {
            scene.remove(mesh);
            mesh.geometry.dispose();
        }
        marks.length = 0;
        requestFrame();
    }

    /** Small rings that show where each man of a squad will stand, green where he has cover. */
    function men(spots, isCovered) {
        for (const spot of spots) {
            const material = isCovered(spot) ? PAINT.covered : PAINT.uncovered;
            addMark(makeRing(spot.x, spot.z, 0.7, 1.7, MAN_RING_STEPS, material, 7));
        }
    }

    /**
     * The rings that follow one unit: one round a vehicle, one round each soldier of a squad. They keep their buffers
     * for life, since they are rewritten while the unit moves.
     */
    function makeUnitRings(material, count) {
        const meshes = Array.from({ length: count }, () =>
            makeRing(0, 0, 0, 0, count > 1 ? MAN_RING_STEPS : UNIT_RING_STEPS, material, 3)
        );
        const group = new THREE.Group();
        group.add(...meshes);
        scene.add(group);
        return group;
    }

    function moveUnitRing(mesh, x, z, inner, outer) {
        const { position } = mesh.geometry.attributes;
        writeRing(position.array, x, z, inner, outer, position.count / 2 - 1);
        position.needsUpdate = true;
    }

    function paintUnitRings(group, material) {
        for (const mesh of group.children) mesh.material = material;
    }

    function removeUnitRings(group) {
        scene.remove(group);
        for (const mesh of group.children) mesh.geometry.dispose();
    }

    return {
        PAINT,
        ring,
        ribbon,
        dashes,
        men,
        clear,
        makeUnitRings,
        moveUnitRing,
        paintUnitRings,
        removeUnitRings,
    };
};
