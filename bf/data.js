// Kombat-War 3D test — units and their real weapons. Distances are metres on the map.
// Weapon types follow the real vehicle. Ranges, damage and blast rings are game values, squeezed to fit a 1 x 1.4 km map.
// Weapon fits checked against the US Army's ODIN Worldwide Equipment Guide where it lists them (T-90M, T-64, BTR-82, 2S22, RPG-7).
// slot: main = your action, bonus = your bonus action. pen beats armour; blast = [lethal, severe, light] radius.
// sense: how quickly the unit finds things, the base of its place in the turn order. dart: kinetic, wrecks less inside thin armour.
// need: 'los' must see the target itself, 'spot' anyone on your side can see it.
const COAX = (n = 'PKT 7.62 mm coaxial') => ({ id: 'coax', n, icon: 'mg', slot: 'bonus', range: 350, acc: .5, shots: 5, dmg: 6, pen: 3, need: 'los', tip: 'Best against soldiers. Useless against armour.' });
const FIFTY = n => ({ id: 'hmg', n, icon: 'mg', slot: 'bonus', range: 420, acc: .45, shots: 3, dmg: 14, pen: 11, need: 'los', ammo: 6, tip: 'Good against soldiers and light vehicles.' });
const TUCHA = n => ({ id: 'smoke', n, icon: 'smoke', slot: 'bonus', range: 60, throwTo: 45, clouds: 3, cloudR: 16, ammo: 2, need: 'any', area: 1, tip: 'Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.' });

const KINDS = {
    t64: { card: 'T-64BV', side: 'UA', hp: 100, armour: [70, 38, 22, 20], move: 300, drive: 'track', sight: 430, sense: 2, senseNote: 'Older day and night sights', eye: 2.4, size: 4.5, weapons: [
        { id: 'ap', n: '3BM42 armour-piercing dart', short: 'AP dart', icon: 'ap', slot: 'main', range: 700, acc: .92, shots: 1, dmg: 70, pen: 82, dart: 1, need: 'los', tip: 'Best against tanks. Passes straight through thin armour, so use HEAT on light vehicles.' },
        { id: 'heat', n: '3BK18M shaped charge', short: 'HEAT', icon: 'heat', slot: 'main', range: 600, acc: .85, shots: 1, dmg: 62, pen: 72, blast: [3, 6, 10], need: 'los', tip: 'Punches armour and has a small blast.' },
        { id: 'he', n: '3OF26 high-explosive', short: 'High explosive', icon: 'he', slot: 'main', range: 700, acc: .85, shots: 1, dmg: 45, pen: 24, blast: [10, 20, 34], area: 1, need: 'los', tip: 'For soldiers and light vehicles. Can be aimed at the ground.' },
        { id: 'atgm', n: '9M112 Kobra missile', short: 'Kobra missile', icon: 'missile', slot: 'main', range: 1000, min: 100, acc: .8, flat: 1, shots: 1, dmg: 75, pen: 80, blast: [3, 6, 10], need: 'los', ammo: 2, tip: 'Fired through the gun. Stays accurate at any range.' },
        COAX(), FIFTY('NSVT 12.7 mm roof gun'), TUCHA('902B Tucha smoke')] },
    t90: { card: "T-90M 'Proryv'", side: 'RU', hp: 100, armour: [84, 52, 28, 36], move: 300, drive: 'track', sight: 450, sense: 4, senseNote: 'Thermal sights and digital fire control', eye: 2.4, size: 4.8, weapons: [
        { id: 'ap', n: '3BM60 armour-piercing dart', short: 'AP dart', icon: 'ap', slot: 'main', range: 750, acc: .94, shots: 1, dmg: 70, pen: 95, dart: 1, need: 'los', tip: 'Best against tanks. Passes straight through thin armour, so use HEAT on light vehicles.' },
        { id: 'heat', n: '3BK31 shaped charge', short: 'HEAT', icon: 'heat', slot: 'main', range: 600, acc: .87, shots: 1, dmg: 62, pen: 78, blast: [3, 6, 10], need: 'los', tip: 'Punches armour and has a small blast.' },
        { id: 'he', n: '3OF82 programmable airburst', short: 'Airburst HE', icon: 'he', slot: 'main', range: 700, acc: .87, shots: 1, dmg: 40, pen: 20, blast: [10, 22, 38], airburst: 1, area: 1, need: 'los', tip: 'Bursts overhead, so trenches give half their usual protection.' },
        { id: 'atgm', n: '9M119M1 Refleks missile', short: 'Refleks missile', icon: 'missile', slot: 'main', range: 1100, min: 100, acc: .88, flat: 1, shots: 1, dmg: 78, pen: 92, blast: [3, 6, 10], need: 'los', ammo: 2, tip: 'Fired through the gun. Stays accurate at any range.' },
        COAX('PKTM 7.62 mm coaxial'), FIFTY('12.7 mm remote gun'), TUCHA('Smoke grenade launchers')] },
    btr: { card: 'BTR-82A', side: 'RU', hp: 70, armour: [16, 8, 6, 5], move: 380, drive: 'wheel', swims: 1, seats: 7, sight: 400, sense: 3, senseNote: 'Thermal gunner’s sight', eye: 2.8, size: 4.6, weapons: [
        { id: 'ap', n: '2A72 30 mm armour-piercing', short: '30 mm AP', icon: 'ap', slot: 'main', range: 550, acc: .7, shots: 3, dmg: 18, pen: 26, need: 'los', tip: 'Shreds light vehicles. Can hurt a tank from behind.' },
        { id: 'he', n: '2A72 30 mm high-explosive', short: '30 mm HE', icon: 'he', slot: 'main', range: 600, acc: .72, shots: 3, dmg: 10, pen: 9, blast: [2, 4, 7], area: 1, need: 'los', tip: 'A three-round burst with small blasts.' },
        COAX('PKTM 7.62 mm coaxial'), TUCHA('902V Tucha smoke')] },
    mtlb: { card: 'MT-LB', side: 'UA', hp: 65, armour: [10, 7, 6, 4], move: 360, drive: 'track', swims: 1, seats: 11, sight: 360, sense: 1, senseNote: 'Basic periscopes only', eye: 2, size: 4.2, weapons: [
        { ...COAX('PKT 7.62 mm turret gun'), id: 'pkt', slot: 'main', shots: 7, tip: 'Its only weapon. Good against soldiers.' }] },
    bohdana: { card: '2S22 Bohdana', side: 'UA', hp: 55, armour: [6, 4, 4, 3], move: 260, drive: 'wheel', sight: 260, sense: 1, senseNote: 'Relies on others to find targets', eye: 3, size: 6, weapons: [
        { id: 'he155', n: '155 mm high-explosive', short: '155 mm HE', icon: 'he', slot: 'main', range: 1500, min: 200, acc: .45, scatter: 28, shots: 1, dmg: 75, pen: 48, blast: [15, 30, 50], area: 1, arc: 1, still: 1, ammo: 4, need: 'spot', tip: 'Big blast, but lands up to 28 m off. Any friendly unit can spot for it.' },
        { id: 'excal', n: 'M982 Excalibur guided shell', short: 'Excalibur', icon: 'missile', slot: 'main', range: 1500, min: 200, acc: .93, flat: 1, scatter: 4, shots: 1, dmg: 80, pen: 52, blast: [15, 30, 50], area: 1, arc: 1, still: 1, ammo: 1, need: 'spot', tip: 'Lands within a few metres of the aim point. Newer Bohdanas can fire it.' },
        { id: 'smoke155', n: '155 mm smoke shell', short: '155 mm smoke', icon: 'smoke', slot: 'main', range: 1500, min: 150, clouds: 1, cloudR: 34, area: 1, arc: 1, still: 1, ammo: 2, need: 'any', tip: 'Drops a large smoke screen anywhere on the map.' }] },
    fpv: { card: 'FPV Fiber-Optic Drone', side: 'UA', air: 1, hp: 10, armour: [0, 0, 0, 0], move: 520, drive: 'air', sight: 330, sense: 3, senseNote: 'Live camera', eye: 30, size: 2, weapons: [
        { id: 'dive', n: 'PG-7VL shaped charge', short: 'Dive attack', icon: 'heat', slot: 'main', suicide: 1, acc: .88, flat: 1, shots: 1, dmg: 55, pen: 64, top: 1, blast: [5, 10, 15], area: 1, need: 'spot', tip: 'Flies into the target using the flight distance it has left. Hits thin top or side armour.' }] },
    ghoul: { card: 'FPV Ghoul (Upyr)', side: 'RU', air: 1, hp: 10, armour: [0, 0, 0, 0], move: 480, drive: 'air', sight: 330, sense: 3, senseNote: 'Live camera', eye: 30, size: 2, weapons: [
        { id: 'dive', n: 'PG-7VS rocket grenade', short: 'Dive attack', icon: 'heat', slot: 'main', suicide: 1, acc: .85, flat: 1, shots: 1, dmg: 50, pen: 60, top: 1, blast: [5, 10, 15], area: 1, need: 'spot', tip: 'Flies into the target using the flight distance it has left. Hits thin top or side armour.' }] },
    lancet: { card: 'Lancet-3', side: 'RU', air: 1, hp: 12, armour: [0, 0, 0, 0], move: 750, drive: 'air', sight: 380, sense: 4, senseNote: 'Stabilised camera with target tracking', eye: 45, size: 2.4, weapons: [
        { id: 'dive', n: '3 kg warhead', short: 'Dive attack', icon: 'heat', slot: 'main', suicide: 1, acc: .9, flat: 1, shots: 1, dmg: 68, pen: 72, top: 1, blast: [8, 16, 25], area: 1, need: 'spot', tip: 'Dives on the target using the flight distance it has left. Hits thin top armour.' }] },
    uaSquad: { side: 'UA', inf: 1, men: 6, hp: 600, armour: [0, 0, 0, 0], move: 120, drive: 'foot', sight: 330, sense: 2, senseNote: 'Eyes, ears and binoculars', eye: 1.7, size: 5, weapons: [
        { id: 'rifle', n: 'AK-74 rifles and PKM', short: 'Rifles and PKM', icon: 'mg', slot: 'main', range: 280, acc: .5, perMan: 1.2, dmg: 1, pen: 2, need: 'los', tip: 'Every soldier fires, so a smaller squad hits less.' },
        { id: 'nlaw', n: 'NLAW anti-tank missile', short: 'NLAW', icon: 'missile', slot: 'main', range: 400, min: 20, acc: .85, shots: 1, dmg: 66, pen: 68, top: 1, blast: [3, 6, 9], need: 'los', ammo: 1, tip: 'Flies over the tank and strikes its thin roof.' },
        { id: 'frag', n: 'M67 fragmentation grenade', short: 'M67 grenade', icon: 'he', slot: 'bonus', range: 35, acc: .8, scatter: 4, shots: 1, dmg: 4, pen: 3, blast: [5, 10, 15], area: 1, arc: 1, need: 'los', ammo: 3, tip: 'Lethal to 5 m and still dangerous at 15 m. Check your own soldiers.' },
        { id: 'smokeg', n: 'M18 smoke grenade', short: 'M18 smoke', icon: 'smoke', slot: 'bonus', range: 35, clouds: 1, cloudR: 13, area: 1, arc: 1, need: 'any', ammo: 2, tip: 'Hides a crossing for 2 rounds.' }] },
    ruSquad: { side: 'RU', inf: 1, men: 6, hp: 600, armour: [0, 0, 0, 0], move: 120, drive: 'foot', sight: 330, sense: 2, senseNote: 'Eyes, ears and binoculars', eye: 1.7, size: 5, weapons: [
        { id: 'rifle', n: 'AK-12 rifles and PKP', short: 'Rifles and PKP', icon: 'mg', slot: 'main', range: 280, acc: .5, perMan: 1.2, dmg: 1, pen: 2, need: 'los', tip: 'Every soldier fires, so a smaller squad hits less.' },
        { id: 'rpg', n: 'RPG-7V2 with PG-7VR tandem rocket', short: 'RPG-7V2', icon: 'heat', slot: 'main', range: 260, min: 15, acc: .72, shots: 1, dmg: 58, pen: 74, blast: [3, 6, 9], area: 1, need: 'los', ammo: 2, tip: 'Hits hard from the side. Weak against a tank’s front.' },
        { id: 'frag', n: 'RGN fragmentation grenade', short: 'RGN grenade', icon: 'he', slot: 'bonus', range: 35, acc: .8, scatter: 4, shots: 1, dmg: 4, pen: 3, blast: [4, 9, 14], area: 1, arc: 1, need: 'los', ammo: 3, tip: 'Goes off on impact. Check your own soldiers.' },
        { id: 'smokeg', n: 'RDG-2 smoke grenade', short: 'RDG-2 smoke', icon: 'smoke', slot: 'bonus', range: 35, clouds: 1, cloudR: 13, area: 1, arc: 1, need: 'any', ammo: 2, tip: 'Hides a crossing for 2 rounds.' }] },
};
const SQUAD_CARDS = {
    uaSquad: { name: 'Ukrainian rifle squad', country: 'UA', type: 'Infantry', description: 'Six soldiers on foot. They move slowly but can cross woods and trenches easily, hide well, and carry the NLAW, which attacks a tank from above.' },
    ruSquad: { name: 'Russian motor rifle squad', country: 'RU', type: 'Infantry', description: 'Six soldiers on foot. They hide well in woods and trenches, and their RPG-7V2 is dangerous to armour from the side at close range.' },
};
for (const k in KINDS) { KINDS[k].id = k; KINDS[k].info = SQUAD_CARDS[k] || MILITARY_ASSETS.find(c => c.name === KINDS[k].card); }
// Starting places on cell centres, for the side at the bottom. The top side gets them turned halfway round.
const FORCES = {
    UA: [['t64', 472.5, 1212.5], ['mtlb', 612.5, 1237.5], ['uaSquad', 402.5, 1112.5], ['uaSquad', 647.5, 1212.5], ['bohdana', 522.5, 1347.5], ['fpv', 352.5, 1302.5], ['fpv', 702.5, 1302.5]],
    RU: [['t90', 472.5, 1212.5], ['btr', 612.5, 1237.5], ['ruSquad', 402.5, 1112.5], ['ruSquad', 647.5, 1212.5], ['ruSquad', 522.5, 1152.5], ['ghoul', 352.5, 1302.5], ['lancet', 702.5, 1302.5]],
};
