// The district as a staff map: places, roads, the front, our teams, and what is known about the other side.
/* global Client */
window.createMap = ({ teller, onChoose }) => {
    const { byId } = Client;
    const { say, placeName } = teller;
    const WIDTH = 400;
    const HEIGHT = 470;
    // Where the places lie, from the west, where our own depot is, to the east.
    const SPOTS = {
        honcharnaSloboda: [36, 236], lypovaHreblia: [76, 104], tryDorohy: [106, 262], kolisnyiDvir: [70, 392], medovaBalka: [140, 46], vilkhovaStantsiia: [148, 396], sovynyiHai: [184, 134], rachyiBrid: [194, 246],
        dovhiSady: [216, 350], sokolynaMohyla: [252, 66], hirkaKrynytsia: [270, 212], chornyiTerykon: [290, 386], mokriKuty: [322, 126], horilyiMlyn: [334, 258], kozachyiZymnyk: [362, 338], duboviKolodiazi: [366, 188],
    };
    const PLACES = Object.keys(SPOTS);
    const STEPS = { weak: 1, held: 2, strong: 3, massed: 4 };

    function shape(tag, attributes, ...children) {
        const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
        for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
        node.append(...children);
        return node;
    }

    // ── Whose ground ──

    /**
     * The ground that is nearer to this place than to any other: the sheet, cut in half once for every other place.
     * Each corner remembers which place lies behind the edge that starts there.
     */
    function groundOf(place) {
        const [x, y] = SPOTS[place];
        let corners = [[0, 0], [WIDTH, 0], [WIDTH, HEIGHT], [0, HEIGHT]].map(at => ({ at, behind: null }));
        for (const other of PLACES) {
            if (other === place) continue;
            const [otherX, otherY] = SPOTS[other];
            const beyond = ([atX, atY]) => (atX - (x + otherX) / 2) * (otherX - x) + (atY - (y + otherY) / 2) * (otherY - y);
            const kept = [];
            corners.forEach((corner, i) => {
                const next = corners[(i + 1) % corners.length];
                const [here, there] = [beyond(corner.at), beyond(next.at)];
                const crossing = () => corner.at.map((value, axis) => value + ((next.at[axis] - value) * here) / (here - there));
                if (here <= 0) kept.push(corner);
                if (here <= 0 && there > 0) kept.push({ at: crossing(), behind: other });
                if (here > 0 && there <= 0) kept.push({ at: crossing(), behind: corner.behind });
            });
            corners = kept;
        }
        return corners;
    }
    const GROUND = Object.fromEntries(PLACES.map(place => [place, groundOf(place)]));
    const pathOf = points => points.map(([x, y], i) => `${i ? 'L' : 'M'}${x.toFixed(1)} ${y.toFixed(1)}`).join('');

    function drawGround(picture) {
        const holder = place => picture.places[place].holder;
        const fields = PLACES.map(place => shape('path', { class: `ground ${holder(place)}`, d: `${pathOf(GROUND[place].map(({ at }) => at))}Z` }));
        const front = [];
        for (const place of PLACES) {
            if (holder(place) !== 'us') continue;
            GROUND[place].forEach(({ at, behind }, i) => {
                if (behind && holder(behind) === 'them') front.push(pathOf([at, GROUND[place][(i + 1) % GROUND[place].length].at]));
            });
        }
        return [...fields, shape('path', { class: 'front', d: front.join('') })];
    }

    function drawRoads() {
        const roads = [];
        for (const place of PLACES) for (const next of teller.book.places[place].roads) if (place < next) roads.push(pathOf([SPOTS[place], SPOTS[next]]));
        return shape('path', { class: 'road', d: roads.join('') });
    }

    // ── The places ──

    const markOf = holder => (holder === 'us' ? shape('circle', { class: 'mark', r: 8 }) : shape('path', { class: 'mark', d: 'M0 -10L10 0L0 10L-10 0Z' }));

    /** Ticks over a place of his: how strong it seems. Dashed when nobody can be sure. */
    function strengthMark(report) {
        if (!report) return shape('text', { class: 'unsure', y: -13 }, '?');
        const steps = STEPS[report.strength];
        const ticks = Array.from({ length: steps }, (_, i) => shape('path', { d: `M${(i - (steps - 1) / 2) * 6} -21v7` }));
        return shape('g', { class: `strength ${report.age === 'old' ? 'old' : ''}` }, ...ticks);
    }

    function drawPlace(place, picture, chosen) {
        const [x, y] = SPOTS[place];
        const { holder } = picture.places[place];
        const isOurs = holder === 'us';
        const report = teller.newestReport(place);
        const teams = picture.teams.flatMap((team, i) => (team.leader && team.at === place ? [i + 1] : []));
        const isThreatened = picture.warnings.some(warning => warning.target === place) || picture.operations.some(({ kind, target }) => kind === 'hold' && target === place);
        const hasChance = picture.operations.some(({ target }) => target === place);
        const isGuess = !isOurs && (!report || report.age === 'old');
        const group = shape('g', { class: `place ${holder} ${isGuess ? 'guess' : ''} ${chosen === place ? 'chosen' : ''}`, transform: `translate(${x} ${y})`, role: 'button', tabindex: 0, 'aria-label': placeName(place) });
        group.append(shape('circle', { class: 'touch', r: 26 }));
        if (hasChance) group.append(shape('circle', { class: 'chance', r: 13.5 }));
        if (isThreatened) group.append(shape('circle', { class: 'threat', r: 17 }));
        group.append(markOf(holder));
        if (picture.headquarters === place) group.append(shape('path', { class: 'flag', d: 'M0 -7V-27H15V-17H0' }));
        if (!isOurs) group.append(strengthMark(report));
        const besideFlag = picture.headquarters === place ? 10 : 0;
        teams.forEach((team, i) => group.append(shape('g', { class: 'team', transform: `translate(${14 + besideFlag + i * 17} -13)` }, shape('rect', { x: -7.5, y: -8, width: 15, height: 15, rx: 2 }), shape('text', { y: 4 }, String(team)))));
        placeName(place).split(' ').forEach((word, i) => group.append(shape('text', { class: 'name', y: 23 + i * 12 }, word)));
        group.addEventListener('click', () => onChoose(place));
        group.addEventListener('keydown', event => (event.key === 'Enter' || event.key === ' ') && onChoose(place));
        return group;
    }

    // ── The key ──

    function drawKey() {
        const entry = (what, text) => Client.element('span', {}, what, text);
        const small = (...parts) => {
            const svg = shape('svg', { viewBox: '-14 -14 28 28', width: 22, height: 22, 'aria-hidden': 'true' });
            svg.append(...parts);
            return svg;
        };
        const mark = (holder, extra = '') => shape('g', { class: `place ${holder} ${extra}` }, markOf(holder));
        byId('key').replaceChildren(
            entry(small(mark('us')), say('ourSide')),
            entry(small(mark('them')), say('theirSide')),
            entry(small(mark('them', 'guess')), say('guessed')),
            entry(small(shape('g', { class: 'strength' }, shape('path', { d: 'M-6 -4v8' }), shape('path', { d: 'M0 -4v8' }), shape('path', { d: 'M6 -4v8' }))), say('howStrong')),
            entry(small(shape('g', { class: 'team' }, shape('rect', { x: -8, y: -8, width: 16, height: 16, rx: 2 }))), say('ourTeam')),
            entry(small(shape('path', { class: 'front', d: 'M-13 5L13 -5' })), say('frontLine')),
            entry(small(shape('circle', { class: 'chance', r: 11 })), say('chance')),
            entry(small(shape('circle', { class: 'threat', r: 11 })), say('threatened')),
            entry(small(shape('path', { class: 'flag', d: 'M-6 12V-10H9V0H-6' })), say('headquarters'))
        );
    }
    drawKey();

    return {
        show(picture, chosen) {
            const map = byId('map');
            map.setAttribute('viewBox', `0 0 ${WIDTH} ${HEIGHT}`);
            map.replaceChildren(...drawGround(picture), drawRoads(), ...PLACES.map(place => drawPlace(place, picture, chosen)));
        },
    };
};
