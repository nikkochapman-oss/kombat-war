// Builds and frees the 3D models. vehicles.js and infantry.js share geometry and paint between all models of a kind,
// so only what belongs to one single model may be freed here.
/* global Client, KINDS, Vehicles, Infantry */
Client.models = {
    // Units are drawn larger than life, or they would be specks on a phone.
    VEHICLE_SCALE: 2,
    AIRCRAFT_SCALE: 3.4,
    SOLDIER_SCALE: 1.9,

    make(kind, faction) {
        const { inf, air, team } = KINDS[kind];
        if (inf) {
            const squad = Infantry.makeSquad(faction, team);
            const { men, launcher } = squad.userData;
            for (const part of [...men, launcher]) part?.scale.setScalar(Client.models.SOLDIER_SCALE);
            return squad;
        }
        const vehicle = Vehicles.make(kind, faction);
        vehicle.scale.setScalar(air ? Client.models.AIRCRAFT_SCALE : Client.models.VEHICLE_SCALE);
        return vehicle;
    },

    makeWreck(kind) {
        const wreck = Vehicles.wreck(kind);
        wreck.scale.setScalar(Client.models.VEHICLE_SCALE);
        return wreck;
    },

    /** Frees what one model has to itself: each soldier's bone texture and a vehicle's scrolling track. */
    dispose(model) {
        const track = model.userData.track;
        model.traverse(part => {
            if (part.isSkinnedMesh) part.skeleton.dispose();
            if (track && part.material?.map === track) part.material.dispose();
        });
        track?.dispose();
    },
};
