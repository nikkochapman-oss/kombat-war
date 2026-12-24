// Small pictures of the real models, drawn once per kind of unit for the turn order strip and the cards.
/* global Client, THREE, KINDS, Infantry, Vehicles */
Client.createThumbnails = ({ renderer }) => {
    const WIDTH = 192;
    const HEIGHT = 120;
    const VEHICLE_DISTANCE = 14;
    const DISTANCE = { squad: 7, crew: 5, bohdana: 19, msta: 17, gepard: 15.5, air: 5.5, spotter: 6.5 };
    const pictures = {};

    function makeModel(kind) {
        const { inf, side, team } = KINDS[kind];
        // Real size here, unlike on the battlefield.
        const model = inf ? Infantry.makeSquad(side, team) : Vehicles.make(kind, side);
        if (inf) {
            model.userData.men.forEach((soldier, i) => {
                soldier.position.set(((i % 3) - 1) * 1.5, 0, Math.floor(i / 3) * 1.4);
            });
            if (team) model.userData.men.forEach((soldier, i) => soldier.position.set(i * 1.1 - 0.4, 0, 0.7 - i * 0.2));
            model.userData.launcher?.position.set(-1, 0, -0.5);
        }
        model.rotation.y = -0.9;
        return model;
    }

    function aimAt(model, kind) {
        const { inf, air, high, team } = KINDS[kind];
        const infantry = team ? DISTANCE.crew : DISTANCE.squad;
        const aircraft = high ? DISTANCE.spotter : DISTANCE.air;
        const distance = inf ? infantry : air ? aircraft : DISTANCE[kind] || VEHICLE_DISTANCE;
        const box = new THREE.Box3().setFromObject(model);
        const middle = box.getCenter(new THREE.Vector3());
        if (air) middle.y = box.max.y - 0.6; // the box also holds the shadow far below
        const lens = new THREE.PerspectiveCamera(28, WIDTH / HEIGHT, 0.1, 200);
        lens.position.set(middle.x, middle.y + distance * 0.62, middle.z + distance * 0.8);
        lens.lookAt(middle);
        return lens;
    }

    function litScene(model) {
        const scene = new THREE.Scene();
        const lamp = new THREE.DirectionalLight(0xffffff, 2.6);
        lamp.position.set(-4, 8, 3);
        scene.add(new THREE.HemisphereLight(0xffffff, 0xb8b090, 3.2), lamp, model);
        return scene;
    }

    /** Draws off screen on a see-through background and returns the raw pixels, bottom row first. */
    function readPixels(scene, lens) {
        const target = new THREE.WebGLRenderTarget(WIDTH, HEIGHT, { samples: 4 });
        const pixels = new Uint8Array(WIDTH * HEIGHT * 4);
        const alpha = renderer.getClearAlpha();
        target.texture.colorSpace = THREE.SRGBColorSpace;
        renderer.setRenderTarget(target);
        renderer.setClearColor(0, 0);
        renderer.clear();
        renderer.render(scene, lens);
        renderer.readRenderTargetPixels(target, 0, 0, WIDTH, HEIGHT, pixels);
        renderer.setRenderTarget(null);
        renderer.setClearAlpha(alpha);
        target.dispose();
        return pixels;
    }

    function toImageUrl(pixels) {
        const canvas = Client.element('canvas', { width: WIDTH, height: HEIGHT });
        const context = canvas.getContext('2d');
        const image = context.createImageData(WIDTH, HEIGHT);
        const rowSize = WIDTH * 4;
        for (let y = 0; y < HEIGHT; y++) {
            const from = (HEIGHT - 1 - y) * rowSize;
            image.data.set(pixels.subarray(from, from + rowSize), y * rowSize);
        }
        context.putImageData(image, 0, 0);
        return canvas.toDataURL();
    }

    function draw(kind) {
        const model = makeModel(kind);
        const url = toImageUrl(readPixels(litScene(model), aimAt(model, kind)));
        Client.models.dispose(model);
        return url;
    }

    return kind => (pictures[kind] ||= draw(kind));
};
