// Single soldiers, which only the PC version has. The same form as KINDS in bf/data.js, and read by tools/export-rules.js.
// The PC battles are fought on small maps, so weapons reach less far than on the phone and lose more of their aim on the way:
// falloff is the share of its aim that a weapon has lost at its full range, instead of the usual .45.
// points is what one use costs, see ActionPoints.h.
// Names are military designations, never those of a company.
//
// Weight. kg is the empty weapon, kgEach one magazine, grenade or rocket. Every number stands in one of these, read on 26 December 2026:
//   ODIN, odin.t2com.army.mil: AK-74 3.1 kg, AK-12 3.3 kg, AKS-74U 2.7 kg, PKP 8.2 kg, RPG-7V2 6.3 kg
//   en.wikipedia.org/wiki/AK-74: 30 rounds in a magazine 551 g, practical rate of fire 100 rounds a minute
//   weaponsystems.net/system/608-AA06%20-%20PK: PKM 7.5 kg, 100 rounds in a belt and light box 3.4 kg, practical rate 250 a minute
//   en.wikipedia.org/wiki/NLAW 12.5 kg, /M72_LAW 3.6 kg, /RPG-7: PG-7VL 2.6 kg, /M67_grenade 400 g, /RGN_hand_grenade 310 g, /RDG-2 500 g
// Reach and aim follow the same sources in order and proportion: the AKS-74U has half the barrel of an AK-74, the AK-12 reaches 600 m
// instead of 500, the PKP is steadier than the PKM, the NLAW reaches 800 m and an RPG-7 330. Whoever fires an RPG-7 or an M72 in a
// closed place burns everybody behind him (backblast). The NLAW is made for that. The M18 burns in a colour and marks a place, so
// the screen is laid with the white RDG-2 of both armies.
// Rounds. A burst stands for the fire of about six seconds at the practical rate: ten rounds from a rifle, 25 from a machine gun.
// `shots` are those of them that are aimed well enough to count. How many magazines somebody brings is ours.
// One NLAW is all that a man can fight with: two make 44 kg, by ATP 3-21.18 a load for a march. Somebody else brings the second.
const FOOT = { gear: ['helmet', 'vest', 'plates', 'radio'], inf: 1, men: 1, hp: 100, armour: [0, 0, 0, 0], move: 48, drive: 'foot', sight: 240, sense: 2, senseNote: 'Eyes, ears and binoculars', eye: 1.6, size: 1.5 };

const AK = (n, kg, range = 230, tip = 'The closer, the better.') => ({ kg, kgEach: .551, magazine: 30, spares: 6, spends: 10, reload: 2, id: 'ak', points: 5, n, short: n, icon: 'mg', slot: 'main', range, acc: .46, shots: 3, dmg: 1, pen: 2, need: 'los', falloff: .8, tip });
const PK = (n, kg, acc = .27) => ({ kg, kgEach: 3.4, magazine: 100, spares: 2, spends: 25, reload: 4, id: 'pk', points: 6, n, short: n, icon: 'mg', slot: 'main', range: 280, acc, shots: 7, dmg: 6, pen: 3, need: 'los', falloff: .65, tip: 'Seven rounds. Keeps heads down over a whole patch of ground, and can lay a final protective line.' });
const FRAG = (n, kgEach, blast) => ({ kgEach, id: 'frag', points: 4, n, short: 'Grenade', icon: 'he', slot: 'bonus', range: 32, acc: .8, scatter: 3, shots: 1, dmg: 4, pen: 3, blast, area: 1, arc: 1, need: 'los', ammo: 2, tip: 'Thrown over walls. Check who stands near.' });
const SMOKE = n => ({ kgEach: .5, id: 'smokeg', points: 3, n, short: 'Smoke', icon: 'smoke', slot: 'bonus', range: 32, clouds: 1, cloudR: 11, area: 1, arc: 1, need: 'any', ammo: 2, tip: 'Nothing sees or aims through it for 2 rounds.' });
const NLAW = { kgEach: 12.5, id: 'nlaw', points: 7, n: 'NLAW anti-tank missile', short: 'NLAW', icon: 'missile', slot: 'main', range: 400, min: 20, acc: .85, shots: 1, dmg: 66, pen: 68, blast: [3, 6, 9], need: 'los', ammo: 1, top: 1, tip: 'Flies over the tank and strikes its thin roof.' };
const LAW = { backblast: 1, kgEach: 3.6, id: 'law', points: 6, n: 'M72 light anti-tank weapon', short: 'M72', icon: 'heat', slot: 'main', range: 130, min: 10, acc: .72, shots: 1, dmg: 50, pen: 54, blast: [3, 5, 8], need: 'los', ammo: 1, area: 1, tip: 'Light and short-ranged. Good against light vehicles, and against a tank only from the side or behind.' };
const RPG = { backblast: 1, kg: 6.3, kgEach: 2.6, id: 'rpg', points: 7, n: 'RPG-7V2 with PG-7VL rocket', short: 'RPG-7V2', icon: 'heat', slot: 'main', range: 160, min: 12, acc: .66, shots: 1, dmg: 56, pen: 64, blast: [3, 6, 9], need: 'los', ammo: 2, area: 1, tip: 'Hits hard from the side. Weak against the front of a tank.' };

// What else somebody wears and carries. Sources, read on 26 December 2026:
//   helmet  en.wikipedia.org/wiki/Kaska-1M, size M
//   vest, plates  rarog.ua/en/blog/skilky-maie-vazhyty-bronezhylet: a class 4 vest with metal plates 9.5 to 11.5 kg, each plate 3 to 4 kg
//   jammer  flasharmy.com.ua, a backpack against FPV drones: up to 15 kg, from 150 m on, two hours. Squeezed like all ranges
//   radio   e-catalog.co.uk, a DMR handheld radio of the kind both armies use, 323 g
const ITEMS = {
    helmet: { n: 'Helmet', kg: 1.3, tip: 'Stops splinters, not rifle bullets.' },
    vest: { n: 'Vest', kg: 3, tip: 'Keeps splinters out of the chest and the neck.' },
    plates: { n: 'Two plates', kg: 7, tip: 'Stop a rifle bullet once or twice. They are most of the weight.' },
    jammer: { n: 'Portable jammer', kg: 15, tip: 'Cuts off radio drones near him while it runs, and the radio of everybody around him. A drone on a fibre does not notice.' },
    radio: { n: 'Radio', kg: .323, tip: 'Without one, nobody hears him from far away.' },
};

// Weapons that anybody can take along instead of or besides his own, see Kit.h. drill: share of his aim that is left to somebody who
// has not learned it by trade. airAim: share of its aim that a weapon keeps against something as small as a drone.
// Shotgun, read on 26 December 2026:
//   hatsan.com.tr/urun/escort-bts12: the one that Ukraine bought 4,000 of (united24media.com): 3.7 kg, ten shells in a magazine
//   militarnyi.com, on how special forces rate them against drones: 40 to 45 g of 3.5 mm shot, 50 to 75 m at the very most
//   kgEach is ten times the shot alone. No source gives the weight of a whole shell, so a magazine is a little heavier than this.
const ARMS = {
    shotgun: { id: 'shotgun', kg: 3.7, kgEach: .45, magazine: 10, spares: 2, spends: 2, reload: 2, points: 3, n: '12-gauge semi-automatic shotgun', short: 'Shotgun', icon: 'mg', slot: 'main', range: 50, acc: .5, shots: 2, dmg: 0, pen: 0,
        need: 'los', falloff: .8, drill: 1, airAim: .8, tip: 'The last chance against a drone, when it is so close that you can see its battery. Of little use for anything else.' },
};

const card = (name, type, description) => ({ name, type, description });
const UA = { side: 'UA', ...FOOT }, RU = { side: 'RU', ...FOOT };

const KINDS = {
    uaLeader: { ...UA, sense: 3, weapons: [AK('AK-74', 3.1), FRAG('M67 fragmentation grenade', .4, [5, 10, 15]), SMOKE('RDG-2 smoke grenade')], worth: 3, price: 2, job: 'Squad leader',
        info: card('Squad leader', 'Soldier', 'Leads the group, carries the radio and an AK-74 with a rifle sight. Ukrainian squad leaders are often sergeants who decide for themselves, since orders from above may come too late.') },
    uaRifle: { ...UA, weapons: [AK('AK-74', 3.1), LAW, FRAG('M67 fragmentation grenade', .4, [5, 10, 15]), SMOKE('RDG-2 smoke grenade')], worth: 2, price: 1, job: 'Rifleman',
        info: card('Rifleman', 'Soldier', 'An AK-74 in 5.45 mm and one M72, a throwaway rocket that weighs less than four kilograms. Its warhead goes through about 300 mm of steel: plenty for a troop carrier, but a tank must be hit from the side or behind.') },
    uaGunner: { ...UA, weapons: [PK('PKM', 7.5), FRAG('M67 fragmentation grenade', .4, [5, 10, 15])], worth: 3, price: 2, job: 'Machine gunner',
        info: card('Machine gunner', 'Soldier', 'Carries a PKM in 7.62 x 54 mm. A machine gunner is given a left and a right limit, his sector of fire, and covers it so that the others can move.') },
    uaRocket: { ...UA, weapons: [AK('AKS-74U', 2.7, 180, 'Short and light, for a man who carries something heavier.'), NLAW, FRAG('M67 fragmentation grenade', .4, [5, 10, 15])], worth: 3, price: 2, job: 'NLAW gunner',
        info: card('NLAW gunner', 'Soldier', 'The NLAW is aimed by following the target for a few seconds. The missile then flies about a metre over the tank and fires its charge down into the roof.') },
    uaMedic: { ...UA, weapons: [AK('AKS-74U', 2.7, 180, 'Short and light, for somebody with other work to do.'), SMOKE('RDG-2 smoke grenade')], worth: 2.5, price: 2, job: 'Medic',
        info: card('Medic', 'Soldier', 'Stops bleeding with tourniquets and packed gauze, then gets the casualty out. Drones have made that journey the most dangerous part of a medic’s work.') },
    uaPilot: { ...UA, sense: 3, team: 'pilot', drones: { k: 'fpv', n: 3 }, weapons: [AK('AKS-74U', 2.7, 180, 'For self-defence.')], worth: 3, price: 2, job: 'Drone pilot',
        info: card('Drone pilot', 'Soldier', 'Flies FPV drones with goggles on, so somebody else has to watch the door. The fibre-optic kind trails a thin glass cable and cannot be jammed.') },
    ruRifle: { ...RU, weapons: [AK('AK-12', 3.3, 245), FRAG('RGN fragmentation grenade', .31, [4, 7, 10]), SMOKE('RDG-2 smoke grenade')], worth: 2, price: 1, job: 'Rifleman',
        info: card('Rifleman', 'Soldier', 'An AK-12 in 5.45 mm. Many are sent forward after very little training, to find mines and to draw fire, so that others can see who is shooting.') },
    ruGunner: { ...RU, weapons: [PK('PKP Pecheneg', 8.2, .29)], worth: 3, price: 2, job: 'Machine gunner',
        info: card('Machine gunner', 'Soldier', 'The PKP is a PKM with a heavy barrel that is cooled by air, so it can go on firing for longer without a change.') },
    ruRocket: { ...RU, weapons: [AK('AK-12', 3.3, 245), RPG], worth: 3, price: 2, job: 'RPG gunner',
        info: card('RPG gunner', 'Soldier', 'The PG-7VL rocket goes through about 500 mm of steel. The launcher throws a cloud of dust behind the man, which gives him away at once.') },
};
for (const [id, kind] of Object.entries(KINDS)) kind.id = id;

module.exports = { KINDS, ITEMS, ARMS };
