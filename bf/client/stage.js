// The renderer, the light and the size of the picture.
/* global Client, THREE, mid */
Client.createStage = ({ canvas }) => {
    const SKY = 0xb9c9c4;
    const PIXEL_RATIO_LIMITS = [2, 1.5, 1.1, 0.85]; // one for each level of detail, best first
    const COARSE_SHADOW_LEVEL = 2;

    // CSS pixels. `dock` is the height that the order panel covers at the bottom.
    const viewport = { width: 1, height: 1, dock: 0 };
    let detailLevel = 0;

    const renderer = new THREE.WebGLRenderer({
        canvas,
        antialias: true,
        powerPreference: 'high-performance',
    });
    renderer.shadowMap.enabled = true;
    renderer.shadowMap.type = THREE.PCFSoftShadowMap;

    const scene = new THREE.Scene();
    scene.background = new THREE.Color(SKY);
    scene.fog = new THREE.Fog(SKY, 900, 2300);
    scene.add(new THREE.HemisphereLight(0xdfeaf5, 0x8a8458, 1.5));

    const sun = new THREE.DirectionalLight(0xfff0d0, 2.5);
    sun.castShadow = true;
    sun.shadow.mapSize.set(2048, 2048);
    sun.shadow.bias = -0.0006;
    sun.shadow.normalBias = 0.6;
    sun.shadow.camera.near = 10;
    sun.shadow.camera.far = 1400;
    scene.add(sun, sun.target);

    /** Matches the picture to the canvas, whose size comes from the style sheet. Returns false if it fits already. */
    function resize() {
        const width = Math.max(1, canvas.clientWidth);
        const height = Math.max(1, canvas.clientHeight);
        const ratio = Math.min(window.devicePixelRatio || 1, PIXEL_RATIO_LIMITS[detailLevel]);
        if (width === viewport.width && height === viewport.height && ratio === renderer.getPixelRatio())
            return false;
        viewport.width = width;
        viewport.height = height;
        renderer.setPixelRatio(ratio);
        renderer.setSize(width, height, false);
        return true;
    }

    /** Shadows are only worked out around the spot that the camera looks at. */
    function lightAround(x, y, z, distance) {
        const reach = mid(distance * 0.75, 70, 420);
        const box = sun.shadow.camera;
        box.left = box.bottom = -reach;
        box.right = box.top = reach;
        box.updateProjectionMatrix();
        sun.position.set(x - 260, 520, z - 190);
        sun.target.position.set(x, y, z);
    }

    /** For phones that cannot keep up. Returns false when there is nothing left to give up. */
    function lowerDetail() {
        if (detailLevel >= PIXEL_RATIO_LIMITS.length - 1) return false;
        detailLevel++;
        if (detailLevel === COARSE_SHADOW_LEVEL) {
            sun.shadow.mapSize.set(1024, 1024);
            sun.shadow.map?.dispose();
            sun.shadow.map = null;
        }
        resize();
        return true;
    }

    return { renderer, scene, viewport, resize, lightAround, lowerDetail };
};
