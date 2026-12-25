// Kombat-War core — the battlefields, as data. map.js turns them into heights and ground.
//
// All of them are 1000 x 1400 m with north (the top side) at z = 0. Shapes are listed for one half and repeated turned
// halfway round. What a map holds:
//   id, n, text   text says what it should look like, for the player and for whoever builds the detailed version
//   mood          colours and light, see terrain.js and stage.js
//   goal          { x, z, r, n }: where a single battle is decided
//   flank         { x, z, r, n }: covered ground on the wing where a few of side 0's units may start, or missing. See deploy.js
//   river(x), road(z)   middle line of the river and of the paved main road, or missing
//   eastOf(z), southOf(x)   lines that split the farmland into four parts with their own field pattern
//   shapes:
//     BRIDGES  [{ x, z }], the first one carries the main road
//     ROADS    lines of [x, z] points; the main road first if there is one, then streets, then dirt roads
//     streets  how many of ROADS after the main road are paved
//     WOODS, MUD [x, z, radius across, radius down]   HILLS [x, z, radius, height]   HEAPS the same, for slag heaps
//     LINES (tree lines), TRENCHES   lines of points
//     HOUSES   [x, z, half width, half length, turn, storeys, style]   style: house, barn, block, hall, church, school, tower, stack, silo
//     PROPS    [{ k, x, z, turn }], see PROP_KINDS
//     YARDS    [x, z, half width, half length, turn, surface]   concrete, gravel or slag: only a look
//     RAILS    lines of points: only a look, both sides have the same open ground there

const EMPTY = { BRIDGES: [], ROADS: [], streets: 0, WOODS: [], MUD: [], HILLS: [], HEAPS: [], LINES: [], TRENCHES: [], HOUSES: [], PROPS: [], YARDS: [], RAILS: [] };

/** A house of `style` whose counterpart on the other side has the style `twin`. */
const pair = (house, style, twin = style) => [[...house, style], [...flip(house), twin]];

/** [kind, x, z, turn] on both sides. */
const scattered = list => list.flatMap(([k, x, z, turn = 0]) => [{ k, x, z, turn }, { k, x: MW - x, z: MH - z, turn }]);

/** Houses along a street, on the side of growing z: one every `step` metres between x = from and to, `aside` metres from its middle. */
function terrace(street, from, to, step, aside) {
    const houses = [];
    for (let x = from, i = 0; x <= to; x += step, i++) {
        const at = street.findIndex(([sx]) => sx > x), [ax, az] = street[at - 1], [bx, bz] = street[at];
        const turn = Math.atan2(bz - az, bx - ax), z = az + (bz - az) * (x - ax) / (bx - ax);
        const wide = 9 + i * 7 % 4, long = 8 + i * 5 % 4;
        houses.push([x - Math.sin(turn) * aside, z + Math.cos(turn) * aside, wide, long, turn + (i % 3 - 1) * .06, 1 + (i % 4 === 2 ? 1 : 0), 'house']);
    }
    return houses;
}

const sampled = road => Array.from({ length: MH / 20 + 1 }, (_, i) => [road(i * 20), i * 20]);

const MAPS = {};
const addMap = map => { MAPS[map.id] = { ...map, shapes: { ...EMPTY, ...map.shapes } }; };

// ── The river ──

(() => {
    const river = x => 700 + (x - 500) * .42 + 55 * Math.sin((x - 500) / 135), road = z => 500 + 80 * Math.sin((z - 700) / 175);
    const west = [[190, 575], [185, 640], [200, 740], [235, 850], [300, 960], [380, 1040], [road(1080), 1080]];
    const lane = [[road(1080), 1080], [640, 1050], [760, 1040], [880, 1080], [1000, 1090]];
    const track = [[190, 575], [180, 480], [130, 380], [60, 300], [0, 280]];
    addMap({
        id: 'river', n: 'The river', text: 'Rolling farmland in high summer, cut in two by a slow river. A stone road bridge stands in a village with tiled roofs, and two wooden bridges lie far out on the wings.',
        goal: { x: 500, z: river(500), r: 75, n: 'the bridge' }, mood: {}, river, road, eastOf: road, southOf: river,
        shapes: {
            BRIDGES: [500, 190, 810].map(x => ({ x, z: river(x) })),
            ROADS: [sampled(road), ...withTurned([west, lane, track])],
            WOODS: both([
                [250, 1130, 95, 60], [130, 980, 70, 95], [820, 1190, 110, 65], [330, 830, 60, 45], [690, 860, 62, 48],
                [900, 930, 60, 50], [90, 760, 55, 60], [470, 960, 34, 26], [560, 1290, 45, 26],
            ]),
            MUD: both([[440, 790, 55, 30], [280, 700, 50, 34], [740, 1110, 48, 34], [620, 800, 36, 24], [380, 1000, 40, 26]]),
            HILLS: both([[180, 1090, 130, 14], [860, 1090, 150, 17], [600, 1160, 120, 7], [400, 900, 110, 8], [760, 880, 90, 11], [60, 880, 110, 12]]),
            LINES: withTurned([[[420, 1160], [700, 1175]], [[60, 1240], [330, 1265]], [[700, 960], [840, 985]], [[575, 850], [640, 940]]]),
            TRENCHES: withTurned([[[360, 905], [400, 890], [430, 900], [470, 885]], [[590, 1000], [625, 985], [660, 1000]]]),
            HOUSES: both([
                [455, 745, 13, 9, .3, 1], [503, 769, 10, 15, .2, 1], [432, 778, 9, 13, .1, 1], [569, 801, 14, 10, -.2, 2],
                [440, 710, 10, 12, .5, 1], [521, 803, 11, 9, 0, 1], [608, 744, 9, 12, .4, 1], [585, 718, 10, 10, .1, 2],
                [338, 969, 14, 10, .6, 1], [340, 1028, 9, 9, .6, 1], [800, 1020, 18, 11, .1, 1], [835, 1010, 9, 12, .1, 1], [650, 1025, 12, 9, -.1, 1],
            ]),
        },
    });
})();

// ── The village ──

(() => {
    const road = z => 500 + 45 * Math.sin((z - 700) / 210);
    const street = [[0, 602], [120, 640], [300, 672], [500, 700], [700, 728], [880, 760], [1000, 798]];
    const backLane = [[120, 640], [142, 762], [330, 802], [522, 818], [700, 836], [880, 760]], fieldTrack = [[330, 802], [318, 930], [232, 1090], [205, 1400]];
    addMap({
        id: 'village', n: 'The village', text: 'One long street of low houses with painted fences, vegetable gardens and fruit trees, between blooming sunflower fields. A white church with a golden dome looks over the crossroads. Sandbags and tank traps close the road into the village.',
        goal: { x: 500, z: 700, r: 75, n: 'the village square' }, flank: { x: 135, z: 985, r: 60, n: 'by the western wood' }, road, eastOf: road, southOf: x => 700 + (x - 500) * .16,
        mood: { crops: { sun: 9, wheat: 3, green: 2, plough: 1, stubble: 1, grass: 1.5 }, sky: 0xc9d6d4, sun: 0xffe6b0, sunPower: 2.8, fill: 0xe6eef2 },
        shapes: {
            ROADS: [sampled(road), street, ...withTurned([backLane, fieldTrack])], streets: 1,
            WOODS: both([[118, 1010, 70, 46], [868, 1060, 88, 52], [628, 1012, 46, 28], [930, 930, 44, 50], [390, 1290, 60, 30]]),
            MUD: both([[430, 960, 44, 26], [760, 960, 40, 24], [560, 875, 30, 16]]),
            HILLS: both([[250, 1010, 150, 9], [800, 1000, 130, 12], [520, 1180, 140, 6], [60, 800, 110, 8]]),
            LINES: withTurned([[[52, 905], [290, 935]], [[720, 905], [905, 868]], [[395, 1090], [640, 1108]], [[770, 1210], [960, 1180]]]),
            TRENCHES: withTurned([[[388, 908], [418, 896], [446, 908], [478, 896]], [[592, 928], [628, 914], [662, 928]]]),
            HOUSES: [
                ...both(terrace(street, 160, 400, 44, 27)), ...both(terrace(street, 592, 770, 44, 27)),
                ...both(terrace(backLane, 210, 300, 66, 27)), ...both(terrace(backLane, 372, 480, 66, 27)), ...both(terrace(backLane, 580, 690, 66, 27)),
                ...pair([452, 737, 8, 15, .14, 3], 'church', 'school'),
                ...pair([548, 752, 12, 9, .14, 2], 'house'),
                ...pair([246, 905, 19, 9, .3, 1], 'barn'), ...pair([780, 1012, 17, 9, -.2, 1], 'barn'), ...pair([816, 990, 5, 5, 0, 3], 'silo'),
            ],
            PROPS: scattered([
                ['sandbags', 521, 862], ['sandbags', 548, 866, .2], ['hedgehog', 519, 874], ['hedgehog', 547, 878], ['blocks', 508, 848, .3],
                ['bus', 583, 707, 1.7], ['car', 466, 707, 1.2], ['car', 343, 668, 1.5], ['car', 727, 743, 1.8], ['car', 517, 771, .2],
                ['well', 487, 742], ['tractor', 283, 906, .9], ['bales', 268, 921, .3], ['bales', 756, 1031, -.2], ['logs', 411, 822, .1],
                ['crates', 566, 779, .3], ['barrels', 432, 768, .2], ['logs', 626, 861, .2], ['crater', 402, 876], ['crater', 563, 902], ['crater', 677, 893], ['crater', 508, 936],
                ['bales', 473, 1019, .4], ['bales', 702, 987, 1], ['rubble', 583, 763, .4],
            ]),
        },
    });
})();

// ── Tree lines ──

(() => {
    const track = [[322, 1400], [338, 1240], [362, 1060], [352, 905], [286, 760], [268, 640], [300, 500], [350, 330], [330, 160], [345, 0]];
    addMap({
        id: 'treelines', n: 'Tree lines', text: 'Wide ploughed fields under a grey autumn sky, divided by planted windbreaks of thin poplars. Trenches run through the tree lines, the ground between is torn by shells, and burnt-out tanks mark how far earlier attacks got.',
        goal: { x: 500, z: 700, r: 75, n: 'the central trench' }, flank: { x: 125, z: 925, r: 60, n: 'between the western tree lines' }, eastOf: z => 500 + (z - 700) * .1, southOf: x => 700 + (x - 500) * .06,
        mood: {
            crops: { plough: 8, stubble: 5, grass: 3, green: 1.2 }, ground: '#8d8a58', sky: 0xb4bcc0, sun: 0xffe2c0, sunPower: 1.9, fill: 0xcfd9e2, fillPower: 1.75, fogFrom: 650, fogTo: 1900,
            leaves: [1.32, .98, .62], // red, green and blue of the leaves against summer
        },
        shapes: {
            ROADS: withTurned([track]),
            WOODS: both([[120, 1160, 80, 50], [880, 1190, 80, 46], [935, 730, 45, 60]]),
            MUD: both([[430, 880, 56, 30], [610, 790, 48, 26], [210, 1040, 50, 30], [800, 950, 56, 34], [560, 1010, 44, 24], [385, 742, 40, 24]]),
            HILLS: both([[250, 900, 170, 8], [760, 1050, 170, 10], [500, 1200, 150, 5], [880, 860, 120, 7]]),
            LINES: withTurned([
                [[62, 832], [250, 822]], [[402, 812], [556, 806]], [[600, 846], [930, 826]],
                [[90, 1002], [320, 1016]], [[410, 1022], [742, 1000]], [[800, 1062], [960, 1050]], [[182, 850], [196, 985]], [[740, 852], [752, 985]], [[420, 1180], [720, 1190]],
            ]),
            TRENCHES: [
                [[442, 713], [470, 695], [486, 708], [500, 700], [514, 692], [530, 705], [558, 687]],
                ...withTurned([[[404, 832], [430, 820], [456, 833], [484, 820], [512, 832], [540, 822]], [[640, 862], [668, 850], [696, 863], [722, 851]], [[106, 848], [136, 836], [166, 848]]]),
            ],
            HOUSES: [
                ...pair([828, 905, 18, 10, .2, 1], 'barn'), ...pair([866, 922, 10, 9, .2, 1], 'house'), ...pair([850, 880, 5, 5, 0, 3], 'silo'), ...pair([862, 890, 5, 5, 0, 3], 'silo'),
                ...pair([388, 1082, 11, 9, .1, 1], 'house'),
            ],
            PROPS: scattered([
                ['wreck', 452, 762, .7], ['wreck', 593, 743, 2.4], ['wreck', 348, 788, 1.9], ['wreck', 688, 778, -.5], ['car', 367, 962, .2],
                ['crater', 482, 748], ['crater', 527, 763], ['crater', 418, 726], ['crater', 403, 783], ['crater', 572, 774], ['crater', 636, 718], ['crater', 662, 816], ['crater', 322, 842],
                ['crater', 512, 872], ['crater', 588, 903], ['crater', 447, 942], ['crater', 702, 917], ['crater', 282, 943], ['crater', 477, 787], ['crater', 543, 733], ['crater', 762, 733],
                ['logs', 427, 853, .1], ['logs', 677, 882, -.2], ['sandbags', 497, 847, .1], ['sandbags', 563, 837, -.1], ['crates', 533, 852, .3], ['bales', 803, 932, .4], ['bales', 246, 1068, 1],
                ['bales', 634, 1062, .3], ['tractor', 838, 942, 1.2], ['hedgehog', 337, 877], ['hedgehog', 347, 873], ['hedgehog', 357, 869],
            ]),
        },
    });
})();

// ── The town ──

(() => {
    const road = () => 500, across = z => [[0, z], [500, z], [1000, z]], down = x => [[x, 0], [x, 700], [x, 1400]];
    addMap({
        id: 'town', n: 'Factory town', text: 'Grey five-storey apartment blocks with balconies and shell holes, wide straight streets, a brick factory with a saw-tooth roof and tall chimneys, garages and a railway siding. Cars, buses and rubble block the streets.',
        goal: { x: 500, z: 700, r: 70, n: 'the town square' }, road, eastOf: road, southOf: () => 700,
        mood: { crops: { grass: 9, stubble: 1, plough: 1 }, ground: '#8c9560', sky: 0xbfc6c6, sun: 0xfff0dc, sunPower: 2.2, fill: 0xd9e0e4, fillPower: 1.65, fogFrom: 700, fogTo: 2000, leaves: [1.12, .98, .8] },
        shapes: {
            ROADS: [sampled(road), across(700), across(520), across(880), down(240), down(760)], streets: 5,
            WOODS: both([[372, 1010, 58, 34], [640, 1012, 60, 30], [110, 1180, 70, 60], [900, 1200, 60, 60]]),
            MUD: both([[880, 1010, 44, 26], [120, 960, 40, 24]]),
            HILLS: both([[120, 1080, 140, 5], [880, 1100, 140, 6]]),
            LINES: withTurned([[[268, 1090], [472, 1090]], [[528, 1090], [732, 1090]]]),
            TRENCHES: withTurned([[[318, 947], [346, 935], [374, 947], [402, 936]], [[590, 948], [622, 936], [655, 948]]]),
            HOUSES: [
                // apartment blocks round two yards, and the factory on the other side of the square
                ...pair([300, 742, 32, 8, 0, 5], 'block'), ...pair([416, 742, 32, 8, 0, 5], 'block'), ...pair([276, 802, 8, 30, 0, 5], 'block'), ...pair([360, 840, 34, 8, 0, 5], 'block'), ...pair([452, 812, 8, 32, 0, 5], 'block'),
                ...pair([608, 770, 42, 26, 0, 3], 'hall'), ...pair([700, 760, 20, 14, 0, 2], 'hall'), ...pair([620, 838, 30, 12, 0, 2], 'hall'), ...pair([706, 822, 4, 4, 0, 11], 'chimney'), ...pair([724, 822, 4, 4, 0, 9], 'chimney'),
                // garages, workshops and small houses on the edge of town
                ...pair([60, 760, 26, 6, 0, 1], 'garages'), ...pair([60, 790, 26, 6, 0, 1], 'garages'), ...pair([150, 760, 12, 10, 0, 2], 'house'), ...pair([190, 800, 10, 11, .1, 1], 'house'), ...pair([148, 836, 11, 9, 0, 1], 'house'),
                ...pair([806, 760, 7, 13, 0, 2], 'stack'), ...pair([822, 806, 7, 13, .1, 1], 'stack'), ...pair([905, 780, 14, 30, 0, 2], 'hall'), ...pair([800, 846, 13, 7, 0, 1], 'stack'),
                ...pair([300, 930, 12, 9, .1, 2], 'house'), ...pair([690, 925, 13, 10, 0, 2], 'house'), ...pair([560, 928, 18, 8, 0, 3], 'school', 'school'),
            ],
            PROPS: scattered([
                ['bus', 488, 772, .12], ['car', 511, 748, .3], ['car', 512, 808, -.2], ['car', 488, 852, .1], ['car', 303, 713, 1.5], ['car', 377, 687, 1.7], ['car', 622, 712, 1.4], ['bus', 672, 688, 1.5],
                ['hedgehog', 487, 737], ['hedgehog', 513, 722], ['blocks', 473, 722, 0], ['blocks', 527, 737, 0], ['sandbags', 462, 762, 1.5], ['rubble', 348, 757, .3], ['rubble', 472, 792, 1.2], ['rubble', 588, 802, .4], ['rubble', 262, 772, 1],
                ['car', 332, 797, .5], ['car', 402, 802, 1.1], ['car', 388, 817, .2], ['barrels', 662, 802, .3], ['crates', 657, 787, .2], ['crates', 742, 787, 0], ['car', 247, 853, 0], ['car', 753, 787, .1], ['car', 233, 737, 3.1],
                ['blocks', 497, 893, .1], ['hedgehog', 508, 902], ['sandbags', 478, 903, .1], ['sandbags', 522, 907, -.1], ['crater', 447, 872], ['crater', 563, 872], ['crater', 337, 902], ['crater', 487, 962], ['crater', 527, 992],
                ['car', 283, 757, 1.6], ['car', 322, 757, 1.5], ['car', 432, 777, .1], ['car', 342, 822, 1.5], ['car', 427, 868, 1.6], ['bus', 612, 887, 1.5], ['car', 703, 872, 1.7], ['car', 552, 693, 1.4], ['crates', 582, 822, .4], ['barrels', 678, 782, .6], ['blocks', 253, 877, .1], ['blocks', 747, 893, 0],
                ['logs', 852, 902, .3], ['barrels', 838, 787, 0], ['car', 117, 787, 1.5], ['rubble', 438, 853, .2],
            ]),
            YARDS: [...both([[640, 795, 110, 78, 0, 'concrete'], [860, 790, 90, 74, 0, 'gravel'], [60, 776, 40, 34, 0, 'gravel']]), [500, 700, 62, 62, 0, 'concrete']],
            RAILS: [[[952, 0], [952, 1400]], [[962, 0], [962, 1400]]],
        },
    });
})();

// ── The mine ──

(() => {
    const road = z => 500 + 118 * Math.sin((z - 700) / 230);
    const mineRoad = [[road(860), 860], [660, 822], [760, 850], [900, 905], [1000, 925]], settlement = [[road(1010), 1010], [470, 1028], [300, 1036], [140, 1012], [0, 1022]];
    addMap({
        id: 'mine', n: 'Slag heaps', text: 'Two dark slag heaps, bare and steep, stand over a coal mine with a steel winding tower, conveyor sheds and rows of miners’ cottages. Dry grass, coal dust and warm low light.',
        goal: { x: 500, z: 700, r: 75, n: 'the mine yard' }, flank: { x: 135, z: 940, r: 60, n: 'behind the slag heap' }, road, eastOf: road, southOf: x => 700 - (x - 500) * .25,
        mood: { crops: { grass: 6, stubble: 5, wheat: 3, plough: 1 }, ground: '#a59a5c', sky: 0xd6cdb8, sun: 0xffd9a0, sunPower: 2.9, fill: 0xe3dccb, fogFrom: 700, fogTo: 2100, leaves: [1.15, .95, .7] },
        shapes: {
            ROADS: [sampled(road), ...withTurned([mineRoad, settlement])],
            WOODS: both([[122, 900, 60, 50], [420, 962, 44, 26], [905, 1040, 70, 46], [700, 1190, 70, 36], [250, 1180, 60, 36]]),
            MUD: both([[560, 905, 40, 22], [750, 790, 42, 26], [420, 860, 36, 20]]),
            HILLS: both([[820, 1010, 140, 9], [130, 1100, 130, 8], [520, 1200, 150, 5]]),
            HEAPS: both([[292, 802, 128, 46], [846, 742, 66, 22]]),
            LINES: withTurned([[[640, 940], [810, 962]], [[80, 1100], [380, 1118]], [[600, 1080], [780, 1070]]]),
            TRENCHES: withTurned([[[402, 902], [430, 890], [458, 902], [486, 890]], [[668, 902], [698, 890], [726, 902]]]),
            HOUSES: [
                ...pair([556, 742, 14, 11, .1, 3], 'hall'), ...pair([452, 745, 5, 5, .2, 7], 'tower'), ...pair([478, 772, 13, 7, .2, 2], 'hall'), ...pair([606, 776, 11, 18, .1, 2], 'hall'),
                ...pair([424, 716, 8, 7, .3, 2], 'hall'), ...pair([638, 716, 5, 5, 0, 4], 'silo'), ...pair([652, 724, 5, 5, 0, 4], 'silo'), ...pair([700, 800, 10, 9, .2, 1], 'house'),
                ...both(terrace(settlement.slice().reverse(), 160, 440, 46, 25)),
                ...pair([790, 938, 18, 8, .3, 1], 'garages'),
            ],
            PROPS: scattered([
                ['cart', 472, 727, .5], ['cart', 463, 731, .5], ['cart', 512, 757, 1.2], ['crates', 527, 768, .3], ['barrels', 572, 762, .2], ['logs', 503, 789, .2], ['logs', 588, 747, 1], ['blocks', 487, 702, .3],
                ['sandbags', 558, 827, .4], ['sandbags', 583, 838, .4], ['car', 622, 812, 1.2], ['car', 407, 1027, 1.5], ['car', 283, 1043, 1.6], ['wreck', 502, 852, .8], ['wreck', 612, 872, 2.2],
                ['crater', 447, 802], ['crater', 527, 882], ['crater', 652, 862], ['crater', 397, 932], ['crater', 577, 937], ['crater', 562, 803], ['rubble', 442, 768, .3], ['rubble', 577, 723, .7],
                ['barrels', 762, 937, .2], ['tractor', 337, 1078, .4], ['hedgehog', 573, 868], ['bales', 503, 1062, .3], ['bales', 737, 1012, 1],
            ]),
            YARDS: both([[520, 750, 120, 56, .1, 'slag'], [642, 730, 34, 26, 0, 'gravel']]),
            RAILS: [[[0, 640], [330, 672], [500, 700], [670, 728], [1000, 760]]],
        },
    });
})();

useMap('river');
