// The pictures of the panel: outlines in one weight of line, drawn for this game. Each is a list of paths in a box.
// `fill` marks the ground that something covers, in the colour of the line but pale.
(() => {
    const SVG = 'http://www.w3.org/2000/svg';
    const SQUARE = [24, 24];
    const GROUND = [40, 30]; // seen from above, he stands at the bottom
    const LONG = [72, 24];
    const dot = (x, y, r) => `M${x - r} ${y}a${r} ${r} 0 1 0 ${2 * r} 0a${r} ${r} 0 1 0 ${-2 * r} 0`;
    const MAN = dot(20, 26, 2);
    const CLOUD = 'M11 12h8a3 3 0 0 0 .5-6a4 4 0 0 0-7.5-1a3.5 3.5 0 0 0-1 7z';
    const SHELL = 'M9 11c0-4 1.5-6.5 3-8c1.5 1.5 3 4 3 8v3h-6zM9 14l-2 3h10l-2-3';

    const PICTURES = {
        // how somebody is
        stand: { lines: [dot(12, 4, 2.2), 'M12 6.5v8.5M12 9l-4 4.5M12 9l4 4.5M12 15l-3 7M12 15l3 7'] },
        crouch: { lines: [dot(11.5, 5.5, 2.2), 'M11 8v8M11 10l6 2.5M11 16l5.5-1v7h2M11 16l-1.5 6h-6'] },
        prone: { lines: [dot(19, 11.5, 2.2), 'M16.5 13.5l-6.5 4-8 .5M10 17.5l-7 3.5M15.5 14.5v5h5'] },
        // weapons in somebody's hands
        ak74: { box: LONG, lines: ['M2 8.5l14-1v6l-13 3z', 'M16 7h18v6.5h-18z', 'M21 13.5l-2 7h4l2-7', 'M28 13.5c0 3.5 1 6 3 8.5l4.5-2c-1.5-2-2.5-4-2.5-6.5', 'M34 7.5h13v5h-13', 'M47 10h20M60 10v-5M66 8.5v3M31 7v-2h4'] },
        aks74u: { box: LONG, lines: ['M4 7.5h12M4 7.5v9l12-4', 'M16 7h18v6.5h-18z', 'M21 13.5l-2 7h4l2-7', 'M28 13.5c0 3.5 1 6 3 8.5l4.5-2c-1.5-2-2.5-4-2.5-6.5', 'M34 7.5h9v5h-9', 'M43 10h5M48 8l6-1v6l-6-1z M41 7.5v-3M31 7v-2h4'] },
        pkm: { box: LONG, lines: ['M2 7.5h14v5l-6 1-1 4h-6z', 'M16 6.5h22v7h-22z', 'M19 13.5l-2 6.5h4l1.5-6.5', 'M25 13.5h12v7h-12z', 'M38 9.5h28M66 8v3h4v-3z', 'M55 10l-5 12M55 10l5 12M34 6.5l4-3.5h5'] },
        gun: { box: LONG, lines: ['M2 9l14-1v5l-13 3z', 'M16 7.5h20v5.5h-20z', 'M21 13l-2 7h4l1.5-7', 'M36 9h32M36 12h18v-3M28 13v5h5v-5'] },
        // fire on an area
        sector: { box: GROUND, fill: 'M20 23l-16-14a24 24 0 0 1 32 0z', lines: ['M20 23l-16-14a24 24 0 0 1 32 0z', MAN] },
        final: { box: GROUND, fill: 'M18.5 23l-2-21h7l-2 21z', lines: ['M18.5 23l-2-21M21.5 23l2-21', MAN] },
        suppress: { box: GROUND, fill: 'M6 9a14 7 0 1 0 28 0a14 7 0 1 0-28 0', lines: ['M6 9a14 7 0 1 0 28 0a14 7 0 1 0-28 0', 'M13 8v2M20 6v2M27 9v2M17 11v2M24 12v1.5', MAN] },
        // out of the pouch
        frag: { lines: [dot(11.5, 15, 6), 'M9.5 9.5v-3.5h5v3.5', 'M14.5 6h3l2.5 6', dot(6.5, 5.5, 1.8)] },
        smokeg: { lines: ['M4 9h7v13h-7zM4 13h7M6 9v-3h3v3', CLOUD, 'M14 15.5a2.5 2.5 0 1 0 4 0'] },
        nlaw: { lines: ['M2.5 17.5l14-14 4 4-14 14z', 'M5.5 14.5l4 4M13.5 6.5l4 4', 'M8.5 11.5l-3-3 3-3 3 3', 'M14 14l2.5 5'] },
        law: { lines: ['M3 18l9-9 3.5 3.5-9 9z', 'M12.5 8.5l6-6 3.5 3.5-6 6', 'M9.5 11.5v-3.5'] },
        rpg: { lines: ['M2 20.5l12-12M4 22l11.5-11.5M2 20.5l2 1.5', 'M14 8.5l3-5.5 4.5-1-1 4.5-5 4z', 'M8 16l3 4'] },
        shotgun: { lines: ['M2 18l4-5 3 2.5-4 5.5z', 'M6.5 13l15-10M9 15.5l5-3.5 1.5 2', 'M9.5 15l1.5 3.5'] },
        mortar60: { lines: ['M6 19l8-15 3.5 2-8 15z', 'M3 21.5h9M14.5 12l5 9.5'] },
        mortar60Smoke: { lines: ['M3 21l6-11 3 1.5-6 11z', 'M1.5 22.5h6', CLOUD] },
        fpv: { lines: ['M8 9.5h8v5h-8zM8 9.5l-3-3M16 9.5l3-3M8 14.5l-3 1M16 14.5l3 1', dot(4, 5.5, 2.5), dot(20, 5.5, 2.5), 'M10 14.5v4l2 3.5 2-3.5v-4'] },
        quad: { lines: ['M8 9.5h8v5h-8zM8 9.5l-3-3M16 9.5l3-3M8 14.5l-3 3M16 14.5l3 3', dot(4, 5.5, 2.5), dot(20, 5.5, 2.5), dot(4, 18.5, 2.5), dot(20, 18.5, 2.5), dot(12, 12, 1)] },
        jammer: { lines: ['M7 12h10v10h-10zM12 12v-6', 'M8.5 7a4.5 4.5 0 0 1 0-5M15.5 7a4.5 4.5 0 0 0 0-5M5.5 8.5a8 8 0 0 1 0-8M18.5 8.5a8 8 0 0 0 0-8', 'M10 16h4M10 19h4'] },
        dive: { lines: ['M3 4l10 9M13 7v6h-6', dot(17, 18, 4), 'M17 12.5v3M17 20.5v3M11.5 18h3M19.5 18h3'] },
        // over the radio
        guns: { lines: [SHELL, 'M3 21.5h18M6 19.5l-1.5-2M18 19.5l1.5-2'] },
        smokeGuns: { lines: ['M3.5 14c0-4 1.5-6.5 3-8c1.5 1.5 3 4 3 8v3h-6zM3.5 17l-1.5 3h9l-1.5-3', CLOUD] },
        cease: { lines: [SHELL, 'M3 3l18 18'] },
        hold: { lines: ['M8 19v-16l9 3.5-9 3.5', 'M2.5 19a5.5 2.5 0 1 0 11 0a5.5 2.5 0 1 0-11 0'] },
        push: { lines: ['M15 19v-15l7 3-7 3', 'M2 14.5h9M8 11l3.5 3.5-3.5 3.5'] },
        yes: { lines: ['M4 13l5.5 5.5 11-13'] },
        no: { lines: ['M5 5l14 14M19 5l-14 14'] },
        back: { lines: ['M20 12h-15M10.5 6l-6 6 6 6'] },
        unfold: { lines: ['M4 15.5l8-8 8 8'] },
        // only when it applies
        reload: { lines: ['M8 3h7c0 7 1 12 3 17l-6 2c-3-6-4-12-4-19z', 'M8.5 7h6.5M9 11h6.5'] },
        dig: { lines: ['M12 2.5v10M8.5 2.5h7M7.5 12.5h9v3c0 3-2 5-4.5 6.5c-2.5-1.5-4.5-3.5-4.5-6.5z'] },
        treat: { lines: ['M9 3h6v6h6v6h-6v6h-6v-6h-6v-6h6z'] },
        lift: { lines: ['M2 15h20M4 13v4M20 13v4', dot(6, 10.5, 1.8), 'M8.5 11.5h10', 'M12 7v-5M9.5 4.5l2.5-2.5 2.5 2.5'] },
        setdown: { lines: ['M2 20h20', dot(6, 16, 1.8), 'M8.5 17h10', 'M12 3v8M9 8l3 3 3-3'] },
        handover: { lines: ['M2.5 7h8v10h-8zM2.5 11h8', 'M13 12h8.5M18 8l4 4-4 4'] },
        callback: { lines: ['M20 19c0-7-4-10-14-10M10 4.5l-5 4.5 5 4.5'] },
        point: { lines: ['M5 22v-19h15v11h-15', 'M12.5 5.5v6M9.5 8.5h6'] },
        recall: { lines: [dot(12, 17, 5), 'M10 15v4M14 15v4M10 17h4M12 2v7M9 6l3 3 3-3'] },
    };

    /** A drawing by its name. It takes the colour of the text around it. */
    Client.picture = name => {
        const { box: [width, height] = SQUARE, fill, lines } = PICTURES[name];
        const svg = document.createElementNS(SVG, 'svg');
        svg.setAttribute('viewBox', `0 0 ${width} ${height}`);
        svg.setAttribute('aria-hidden', 'true');
        for (const [d, look] of [...(fill ? [[fill, 'ground']] : []), ...lines.map(line => [line, 'line'])]) {
            const path = document.createElementNS(SVG, 'path');
            path.setAttribute('d', d);
            path.setAttribute('class', look);
            svg.append(path);
        }
        return svg;
    };
    Client.hasPicture = name => name in PICTURES;
})();
