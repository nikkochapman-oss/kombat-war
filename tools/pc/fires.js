// Mortars and guns that are called, not aimed, see Fires.h. One is carried by the group, the others stand far behind the edge of the map.
// Sources, read on 27 December 2026:
//   60 mm   en.wikipedia.org/wiki/LMP-2017: 6.6 kg, one or two people, 100 to 1,300 m, high-explosive bomb 2 kg, ten aimed rounds a minute
//           inetres.com/gp/military/infantry/mortar/60mm.html: smoke bomb M722, 1.68 kg
//   82 mm   en.wikipedia.org/wiki/2B14_Podnos: bomb 3.14 kg, 80 to 4,270 m
//   155 mm  the shell of the 2S22 in bf/data.js, checked with ODIN
// Ranges are squeezed like those of a rifle: 1,300 m become 600. Blast rings lie between those of a hand grenade (180 g of explosive,
// deadly to 5 m) and of a 155 mm shell. How many rounds fall, how close together and how soon is ours.
const SHELL = { slot: 'main', arc: 1, area: 1, need: 'spot', shots: 1, acc: 1, called: 1 };
const HE = (id, n, short, blast, dmg, pen, more = {}) => ({ ...SHELL, id, n, short, icon: 'he', blast, dmg, pen, tip: 'Falls from above. Whoever lies in a scrape or a trench has a much better chance.', ...more });
const SMOKE = (id, n, short, cloudR, more = {}) => ({ ...SHELL, id, n, short, icon: 'smoke', clouds: 1, cloudR, tip: 'A cloud where it falls. Nothing sees or aims through it for 2 rounds.', ...more });

const BATTERIES = {
    mortar60: { n: '60 mm mortar', tip: 'One fires, the other brings the rounds. Alone it goes at half the pace.', min: 45, range: 600, rounds: 1, salvos: 1, delay: 0, spread: 9,
        he: HE('mortar60', '60 mm mortar, high-explosive', '60 mm mortar', [5, 11, 18], 14, 8, { kg: 6.6, kgEach: 2, ammo: 4 }),
        smoke: SMOKE('mortar60Smoke', '60 mm mortar, smoke', '60 mm smoke', 12, { kgEach: 1.68, ammo: 2 }) },
    mortars82: { n: '82 mm mortar platoon', tip: 'Quick to answer. Three times three bombs.', rounds: 3, salvos: 3, delay: 1, spread: 13,
        he: HE('mortars82', '82 mm mortar bomb', '82 mm', [7, 14, 24], 22, 14), smoke: SMOKE('mortars82Smoke', '82 mm smoke bomb', '82 mm smoke', 15) },
    howitzers155: { n: '155 mm howitzer battery', tip: 'Takes longer, and two salvos are enough for most things.', rounds: 3, salvos: 2, delay: 2, spread: 18,
        he: HE('howitzers155', '155 mm high-explosive shell', '155 mm', [15, 30, 50], 75, 48), smoke: SMOKE('howitzers155Smoke', '155 mm smoke shell from the battery', '155 mm smoke', 34) },
};
/** What a soldier needs with him for the one that the group carries. */
const CARRIED = { mortar60: BATTERIES.mortar60.he, mortar60Smoke: BATTERIES.mortar60.smoke };

module.exports = { BATTERIES, CARRIED };
