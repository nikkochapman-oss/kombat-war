// Small drones that only the PC version has, in the same form as KINDS in bf/data.js. Named by size, frame and control.
// link, arrives and camera: see tools/pc/corrections.js, which has them for the drones of the phone game. kg: ready to fly.
// Metres in a turn are in proportion to the 180 km/h of the fastest radio drone, which are 480.
// Sources, read on 27 December 2026:
//   quadcopter  dji.com/mavic-3-pro/specs, for the size of drone that both armies use most: 958 g, 21 m/s, 43 minutes, 28x zoom
//   radio FPV   pravda.com.ua/eng/news/2025/08/5/7524833, a 10-inch drone taken into service: 149 km/h, 2.5 kg over 15 km.
//               No source for its own weight, so it adds nothing to what a pilot carries.
const DRONE = { air: 1, armour: [0, 0, 0, 0], drive: 'air', eye: 45, link: 'radio' };
const card = (name, type, description) => ({ name, type, description });

const QUAD = { side: 'UA', ...DRONE, hp: 5, move: 200, sight: 560, sense: 4, senseNote: 'Zoom camera on a gimbal', size: 1.5, arrives: 1, camera: .7, kg: .958, weapons: [], worth: 2, price: .5,
    info: card('Small quadcopter with zoom', 'Reconnaissance drone', 'Fits into a rucksack and hovers for more than half an hour. Its picture is good enough to find people and to correct a mortar. Both sides fly thousands of them, and a jammer brings them down.') };

const KINDS = {
    quad: QUAD, // both sides fly the same ones
    uaRadioFpv: { side: 'UA', ...DRONE, hp: 10, move: 400, sight: 460, sense: 3, senseNote: 'Cheap camera in the nose', size: 2, arrives: .7, camera: .2, worth: 2.5, price: .5, weapons: [
        { id: 'dive', n: 'PG-7VL shaped charge', short: 'Dive attack', icon: 'heat', slot: 'main', suicide: 1, range: 480, acc: .8, flat: 1, shots: 1, dmg: 62, pen: 64, top: 1, blast: [5, 10, 15], area: 1, need: 'spot', tip: 'Fast and cheap. A jammer near the target cuts it off.' }],
        info: card('10-inch FPV quadcopter, radio', 'Attack drone', 'Faster than one on a fibre, and nothing trails behind it that could catch in a tree. But it hangs on its radio, and jammers are everywhere.') },
};
for (const [id, kind] of Object.entries(KINDS)) kind.id = id;

module.exports = { KINDS };
