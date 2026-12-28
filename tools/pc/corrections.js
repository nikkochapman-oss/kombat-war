// Where the PC version tells the truth about a weapon and the phone game keeps its own number. The phone game stays as it is, so
// what is corrected here is never changed in bf/data.js. Read by tools/export-rules.js and pc/words/check.py.
//
// Ranges are squeezed to fit the maps, so what counts is the order and the proportion. Sources for each line are listed in
// pc/words/sources.json and on the cards in pc/words/equipment.json, read on 26 December 2026.

const CORRECTIONS = {
    // Up to 60 km/h on a fibre (RFE/RL) and up to 180 km/h by radio (Army Recognition): the order is certain, the factor is not.
    // 60 to 80 of 100 never reach their target, with everything that jams them and fires at them (RUSI, February 2025). arrives is
    // what is left to chance with none of that in the way. camera says how good the picture is, from 0 to 1: a cheap one for these.
    fpv: { link: 'fibre', arrives: .8, camera: .2, move: 320, weapons: { dive: { acc: .85, range: 400 } } },
    // Army Recognition names the PG-7VL for this drone.
    ghoul: { link: 'radio', arrives: .7, camera: .2, weapons: { dive: { n: 'PG-7VL shaped charge', dmg: 62, pen: 64 } } },
    // 110 km/h. It finds the last stretch by itself (ODIN).
    lancet: { move: 300, arrives: .85, camera: .6 },
    leleka: { camera: 1, kg: 12 }, // ODIN
    zala: { name: '421-16E2', camera: 1, kg: 7.5 }, // ODIN
    zalaTeam: { name: '421-16E2 drone team', description: 'Two operators with two 421-16E2 reconnaissance drones, which find targets for the howitzers and the Lancets.' },

    // Excalibur steers by satellite and Krasnopol by a laser that somebody holds on the target (Carnegie, UK Ministry of Defence).
    // Nothing nearer than 780 m, much further than the 100 m of an anti-tank missile (ODIN). Two loaders (ODIN).
    bohdana: { jobs: ['Gun chief', 'Gunner', 'Loader', 'Loader', 'Driver'], weapons: { he155: { min: 400 }, excal: { min: 400, homing: 'satellite' }, smoke155: { min: 400 } } },
    msta: { weapons: { krasnopol: { homing: 'laser' } } },

    // Two people (ODIN).
    kornet: { men: 2, hp: 200, jobs: ['Missile gunner', 'Loader'] },

    // On the road a Bradley does 68 km/h and an MT-LB 61.5 (ODIN). M919 has a uranium core, and nobody says that Ukraine has it.
    bradley: { move: 360, weapons: { ap: { n: '25 mm M791 armour-piercing' } } },
    mtlb: { move: 330 },

    // Eight smoke tubes instead of six (ODIN, Army Recognition). Each cloud stands for two. The phone game's card names the bureau that designed the tank: no makers' names here.
    t64: {
        description: "Ukraine's most numerous main battle tank — a 1970s Soviet-designed machine continuously upgraded with explosive reactive armor, still fighting on the front lines against Russia's more modern T-72 and T-80 variants. Main battle tank of the Ukrainian Ground Forces fitted with Kontakt-1 ERA and a 125mm smoothbore gun.",
        weapons: { smoke: { clouds: 4 } },
    },

    gepard: { weapons: { flak: { n: 'Twin 35 mm KDA, high-explosive' } } },

    // Deadly to 4 m and dangerous to 10 (Wikipedia, RGN).
    ruSquad: { weapons: { frag: { blast: [4, 7, 10] } } },
};

/** The phone game's kinds of unit with the corrections in them. */
function corrected(kinds) {
    return Object.fromEntries(Object.entries(kinds).map(([id, kind]) => {
        const { weapons = {}, name = kind.info.name, description = kind.info.description, ...rest } = CORRECTIONS[id] || {};
        return [id, { ...kind, ...rest, info: { ...kind.info, name, description }, weapons: kind.weapons.map(weapon => ({ ...weapon, ...weapons[weapon.id] })) }];
    }));
}

module.exports = { CORRECTIONS, corrected };
