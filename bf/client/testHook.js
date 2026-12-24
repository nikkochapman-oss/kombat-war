// window.KW: a handle for tests and the browser console. No game code may use it.
//
//   S                  the battle as the rules see it (plain data)
//   busy               true while something plays and orders have to wait
//   cam, aimCamera()   the view as { x, z, d: distance, yaw }; call aimCamera() after changing it
//   onScreen(x, y, z)  where a point of the world is on the screen
//   tap(x, y)          a tap at a screen position
//   select(id)         picks one of the player's units
//   begin(battle)      starts the battle given, for example one put together by a test
//   act(events)        shows what aiStep(), doMove() or doFire() returned
//   next()             ends the player's group and plays the enemy's
//   looks              what is drawn for each unit
//   showAll()          lifts the fog of war and takes the reach off the ground, for pictures
//   info(), memory()   the renderer's counts: draw calls of the last frame; geometries and textures in use
/* global Client */
Client.createTestHook = ({ state, camera, views, orders, turns, battles, terrain, renderer }) => {
    const cam = {};
    for (const [name, field] of Object.entries({ x: 'x', z: 'z', d: 'distance', yaw: 'yaw' })) {
        Object.defineProperty(cam, name, {
            enumerable: true,
            get: () => camera.pose[field],
            set: value => (camera.pose[field] = value),
        });
    }

    return {
        get S() {
            return state.battle;
        },
        get busy() {
            return state.isBusy();
        },
        cam,
        aimCamera: camera.apply,
        onScreen: (x, y, z) => ({ ...camera.project(x, y, z) }),
        tap: orders.tapAt,
        select: orders.selectUnit,
        begin: battles.begin,
        act: turns.act,
        next: turns.endGroup,
        looks: views.all,
        showAll() {
            terrain.setFog(new Uint8Array(4).fill(255), 2, 2);
            terrain.setReach(null);
        },
        info: () => renderer.info.render,
        memory: () => ({ ...renderer.info.memory }),
    };
};
