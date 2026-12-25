// Kombat-War 3D test — units and their real weapons. Distances are metres on the map.
// Weapon types follow the real vehicle. Ranges, damage and blast rings are game values, squeezed to fit a 1 x 1.4 km map.
// Weapon fits checked against the US Army's ODIN Worldwide Equipment Guide where it lists them (T-90M, T-64, BTR-82, 2S22, RPG-7).
// drones: { k, n } a team that brings n drones of kind k. post: metres short of the bridge where the computer stations it. radar: how far it finds drones. high: only anti-air weapons reach it,
// and artillery falls closer to what it watches. antiAir: made to hit drones. setup: metres of movement that firing takes.
// quiet: firing does not give the crew away. still: cannot fire after moving.
// slot: main = your action, bonus = your bonus action. pen beats armour; blast = [lethal, severe, light] radius.
// sense: how quickly the unit finds things, the base of its place in the turn order. dart: kinetic, wrecks less inside thin armour.
// need: 'los' must see the target itself, 'spot' anyone on your side can see it.
const COAX = (n = 'PKT 7.62 mm coaxial') => ({ id: 'coax', n, icon: 'mg', slot: 'bonus', range: 350, acc: .5, shots: 5, dmg: 6, pen: 3, need: 'los', tip: 'Best against soldiers. Useless against armour.' });
const FIFTY = n => ({ id: 'hmg', n, icon: 'mg', slot: 'bonus', range: 420, acc: .45, shots: 3, dmg: 14, pen: 11, need: 'los', ammo: 6, tip: 'Good against soldiers and light vehicles.' });
const TUCHA = n => ({ id: 'smoke', n, icon: 'smoke', slot: 'bonus', range: 60, throwTo: 45, clouds: 3, cloudR: 16, ammo: 2, need: 'any', area: 1, tip: 'Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.' });
// Two people on foot who fly `count` drones of a kind, one after another. See core/pilots.js.
const PILOTS_OF = (side, drone, count) => ({ side, inf: 1, men: 2, team: 'pilot', drones: { k: drone, n: count }, hp: 200, armour: [0, 0, 0, 0], move: 110, drive: 'foot', sight: 330, sense: 3, senseNote: 'Sees through the drone while it flies', eye: 1.7, size: 4, post: 420, weapons: [
    { id: 'rifle', n: side === 'UA' ? 'AK-74 rifles' : 'AK-12 rifles', short: 'Rifles', icon: 'mg', slot: 'bonus', range: 250, acc: .45, perMan: 1, dmg: 1, pen: 2, need: 'los', tip: 'For self-defence. Every soldier fires.' }] });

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
    bradley: { card: 'M2 Bradley', side: 'UA', hp: 85, armour: [32, 20, 9, 6], move: 340, drive: 'track', seats: 6, sight: 440, sense: 4, senseNote: 'Thermal sight for gunner and commander', eye: 3, size: 4.6, weapons: [
        { id: 'ap', n: '25 mm M919 armour-piercing dart', short: '25 mm AP', icon: 'ap', slot: 'main', range: 600, acc: .72, shots: 4, dmg: 13, pen: 28, need: 'los', tip: 'Shreds light vehicles. Can hurt a tank from the side.' },
        { id: 'he', n: '25 mm M792 high-explosive', short: '25 mm HE', icon: 'he', slot: 'main', range: 600, acc: .74, shots: 4, dmg: 8, pen: 7, blast: [1.5, 3, 6], area: 1, need: 'los', tip: 'A four-round burst with small blasts.' },
        { id: 'tow', n: 'BGM-71 TOW missile', short: 'TOW missile', icon: 'missile', slot: 'main', range: 1050, min: 65, acc: .86, flat: 1, still: 1, shots: 1, dmg: 74, pen: 86, blast: [3, 6, 10], need: 'los', ammo: 2, tip: 'Kills tanks at long range, but the vehicle must stand still to fire it.' },
        COAX('M240C 7.62 mm coaxial'), TUCHA('M257 smoke launchers')] },
    bmd4: { card: 'BMD-4', side: 'RU', hp: 60, armour: [12, 7, 6, 4], move: 380, drive: 'track', swims: 1, seats: 6, sight: 430, sense: 4, senseNote: 'Thermal sights for gunner and commander', eye: 2.5, size: 4.4, weapons: [
        { id: 'he100', n: '2A70 100 mm high-explosive', short: '100 mm HE', icon: 'he', slot: 'main', range: 700, acc: .8, shots: 1, dmg: 38, pen: 20, blast: [9, 18, 30], area: 1, need: 'los', tip: 'For soldiers and light vehicles. Can be aimed at the ground.' },
        { id: 'ap', n: '2A72 30 mm armour-piercing', short: '30 mm AP', icon: 'ap', slot: 'main', range: 550, acc: .7, shots: 3, dmg: 18, pen: 26, need: 'los', tip: 'Shreds light vehicles. Can hurt a tank from behind.' },
        { id: 'arkan', n: '9M117M1 Arkan missile', short: 'Arkan missile', icon: 'missile', slot: 'main', range: 1050, min: 100, acc: .83, flat: 1, shots: 1, dmg: 70, pen: 78, blast: [3, 6, 10], need: 'los', ammo: 2, tip: 'Fired through the 100 mm gun. Stays accurate at any range.' },
        COAX(), TUCHA('902V Tucha smoke')] },
    gepard: { card: 'Flakpanzer Gepard', side: 'UA', hp: 75, armour: [14, 10, 8, 4], move: 310, drive: 'track', sight: 360, radar: 750, sense: 5, senseNote: 'Search radar finds drones 750 m away', eye: 3.2, size: 4.8, post: 170, weapons: [
        { id: 'flak', n: 'Twin 35 mm Oerlikon, high-explosive', short: 'Twin 35 mm', icon: 'he', slot: 'main', range: 650, acc: .8, shots: 5, dmg: 9, pen: 9, antiAir: 1, need: 'los', tip: 'Tears drones apart. Also good against soldiers and trucks.' },
        { id: 'ap', n: '35 mm armour-piercing', short: '35 mm AP', icon: 'ap', slot: 'main', range: 600, acc: .72, shots: 3, dmg: 17, pen: 30, need: 'los', ammo: 1, tip: 'A small emergency load against light armour.' },
        TUCHA('76 mm smoke launchers')] },
    msta: { card: '2S19M2 Msta-SM2', side: 'RU', hp: 72, armour: [10, 8, 6, 4], move: 240, drive: 'track', sight: 260, sense: 1, senseNote: 'Relies on others to find targets', eye: 3, size: 5.6, weapons: [
        { id: 'he152', n: '152 mm high-explosive', short: '152 mm HE', icon: 'he', slot: 'main', range: 1500, min: 200, acc: .45, scatter: 28, shots: 1, dmg: 72, pen: 46, blast: [14, 29, 48], area: 1, arc: 1, still: 1, ammo: 3, need: 'spot', tip: 'Big blast, but lands up to 28 m off. Any friendly unit can spot for it.' },
        { id: 'krasnopol', n: 'Krasnopol guided shell', short: 'Krasnopol', icon: 'missile', slot: 'main', range: 1500, min: 200, acc: .9, flat: 1, scatter: 5, shots: 1, dmg: 78, pen: 52, blast: [13, 27, 45], area: 1, arc: 1, still: 1, ammo: 1, need: 'spot', tip: 'Lands within a few metres of the aim point.' },
        FIFTY('NSVT 12.7 mm roof gun'), TUCHA('902B Tucha smoke')] },
    leleka: { card: 'Leleka-100M2R', side: 'UA', air: 1, high: 1, hp: 10, armour: [0, 0, 0, 0], move: 600, drive: 'air', sight: 520, sense: 5, senseNote: '25x zoom camera with target tracking', eye: 70, size: 2.6, post: 60, weapons: [] },
    zala: { card: 'ZALA 421-16E2', side: 'RU', air: 1, high: 1, hp: 10, armour: [0, 0, 0, 0], move: 640, drive: 'air', sight: 500, sense: 5, senseNote: 'Stabilised zoom camera', eye: 70, size: 2.6, post: 60, weapons: [] },
    stugna: { card: 'Stugna-P', side: 'UA', inf: 1, men: 3, team: 'stugna', hp: 300, armour: [0, 0, 0, 0], move: 110, drive: 'foot', sight: 420, sense: 3, senseNote: 'Thermal sight on the launcher', eye: 1.7, size: 4, post: 260, weapons: [
        { id: 'stugna', n: 'Stugna-P RK-2S missile', short: 'Stugna-P', icon: 'missile', slot: 'main', range: 1100, min: 100, acc: .87, flat: 1, setup: 40, quiet: 1, shots: 1, dmg: 74, pen: 90, blast: [3, 6, 10], need: 'los', ammo: 3, tip: 'The crew fires by remote control from cover, so a shot does not give it away. Setting up takes 40 m of movement.' },
        { id: 'stugnaHe', n: 'Stugna-P RK-2OF high-explosive', short: 'Stugna HE', icon: 'he', slot: 'main', range: 1100, min: 100, acc: .87, flat: 1, setup: 40, quiet: 1, shots: 1, dmg: 34, pen: 14, blast: [7, 14, 24], area: 1, need: 'los', ammo: 1, tip: 'For soldiers and light vehicles. Setting up takes 40 m of movement.' },
        { id: 'rifle', n: 'AK-74 rifles', short: 'Rifles', icon: 'mg', slot: 'bonus', range: 250, acc: .45, perMan: 1, dmg: 1, pen: 2, need: 'los', tip: 'For self-defence. Every soldier fires.' }] },
    kornet: { card: '9M133 Kornet', side: 'RU', inf: 1, men: 3, team: 'kornet', hp: 300, armour: [0, 0, 0, 0], move: 110, drive: 'foot', sight: 420, sense: 3, senseNote: '1PN79 thermal sight', eye: 1.7, size: 4, post: 260, weapons: [
        { id: 'kornet', n: '9M133 Kornet missile', short: 'Kornet', icon: 'missile', slot: 'main', range: 1150, min: 100, acc: .88, flat: 1, setup: 40, shots: 1, dmg: 78, pen: 98, blast: [3, 6, 10], need: 'los', ammo: 3, tip: 'Goes through any tank’s front. Setting up takes 40 m of movement.' },
        { id: 'kornetTb', n: 'Kornet thermobaric missile', short: 'Thermobaric', icon: 'he', slot: 'main', range: 1150, min: 100, acc: .88, flat: 1, setup: 40, shots: 1, dmg: 36, pen: 14, blast: [8, 16, 26], area: 1, need: 'los', ammo: 1, tip: 'For soldiers and light vehicles. Setting up takes 40 m of movement.' },
        { id: 'rifle', n: 'AK-12 rifles', short: 'Rifles', icon: 'mg', slot: 'bonus', range: 250, acc: .45, perMan: 1, dmg: 1, pen: 2, need: 'los', tip: 'For self-defence. Every soldier fires.' }] },
    verba: { card: '9K333 Verba', side: 'RU', inf: 1, men: 2, team: 'verba', hp: 200, armour: [0, 0, 0, 0], move: 120, drive: 'foot', sight: 330, radar: 550, sense: 3, senseNote: 'Infrared sight finds drones 550 m away', eye: 1.7, size: 4, post: 170, weapons: [
        { id: 'verba', n: '9K333 Verba missile', short: 'Verba', icon: 'missile', slot: 'main', range: 650, acc: .65, flat: 1, shots: 1, dmg: 60, pen: 10, antiAir: 1, airOnly: 1, need: 'los', ammo: 2, tip: 'Hits drones only, even the high ones that spot for artillery.' },
        { id: 'rifle', n: 'AK-12 rifles', short: 'Rifles', icon: 'mg', slot: 'bonus', range: 250, acc: .45, perMan: 1, dmg: 1, pen: 2, need: 'los', tip: 'For self-defence. Every soldier fires.' }] },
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
    fpvTeam: PILOTS_OF('UA', 'fpv', 4),
    ghoulTeam: PILOTS_OF('RU', 'ghoul', 4),
    lancetTeam: PILOTS_OF('RU', 'lancet', 2),
    lelekaTeam: PILOTS_OF('UA', 'leleka', 2),
    zalaTeam: PILOTS_OF('RU', 'zala', 2),
};
const SQUAD_CARDS = {
    uaSquad: { name: 'Ukrainian rifle squad', country: 'UA', type: 'Infantry', description: 'Six soldiers on foot. They move slowly but can cross woods and trenches easily, hide well, and carry the NLAW, which attacks a tank from above.' },
    ruSquad: { name: 'Russian motor rifle squad', country: 'RU', type: 'Infantry', description: 'Six soldiers on foot. They hide well in woods and trenches, and their RPG-7V2 is dangerous to armour from the side at close range.' },
    fpvTeam: { name: 'FPV drone team', country: 'UA', type: 'Drone pilots', description: 'A pilot and an assistant with four fiber-optic attack drones. They fly one at a time from well behind the front. While one is up they can do nothing else, so keep them out of sight.' },
    ghoulTeam: { name: 'Ghoul drone team', country: 'RU', type: 'Drone pilots', description: 'A pilot and an assistant with four Ghoul attack drones, flown one at a time. Find the two of them and the drones stop coming.' },
    lancetTeam: { name: 'Lancet drone team', country: 'RU', type: 'Drone pilots', description: 'Two operators with a launch rail and two Lancet-3 loitering munitions. They look for tanks and howitzers.' },
    lelekaTeam: { name: 'Leleka drone team', country: 'UA', type: 'Drone pilots', description: 'Two operators with two Leleka-100 reconnaissance drones. The drone finds targets for everyone and makes artillery land closer.' },
    zalaTeam: { name: 'ZALA drone team', country: 'RU', type: 'Drone pilots', description: 'Two operators with two ZALA reconnaissance drones, which find targets for the howitzers and the Lancets.' },
};
for (const k in KINDS) { KINDS[k].id = k; KINDS[k].info = SQUAD_CARDS[k] || MILITARY_ASSETS.find(c => c.name === KINDS[k].card); }
// A skirmish is fought with FORCES alone; a full battle adds the REINFORCEMENTS. deploy.js gives them their places.
const FORCES = {
    UA: ['t64', 'mtlb', 'uaSquad', 'uaSquad', 'bohdana', 'fpvTeam', 'fpvTeam'],
    RU: ['t90', 'btr', 'ruSquad', 'ruSquad', 'ruSquad', 'ghoulTeam', 'lancetTeam'],
};
const REINFORCEMENTS = {
    UA: ['uaSquad', 'bradley', 'stugna', 'gepard', 'lelekaTeam'],
    RU: ['bmd4', 'kornet', 'verba', 'zalaTeam', 'msta'],
};
const BATTLE_SIZES = ['skirmish', 'full'];
