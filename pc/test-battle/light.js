// How a battlefield looks at this hour and in this weather. It is only light, haze and wet ground: what people can see is up to
// the rules. The night is moonlight, so that the player can still read the map.
/* global Client, THREE */
Client.lightFor = ({ weather, isNight }) => {
    const DRY = 0xffffff;
    const WET = 0xa8a29a;
    const DAYS = {
        clear: { sky: 0xb9c9c4 },
        heat: { sky: 0xd3cfb8, sun: 0xffe2b0, sunPower: 2.9 },
        fog: { sky: 0xc3c8c8, sunPower: 0.5, fill: 0xe2e6e8, fillPower: 1.9, fogFrom: 60, fogTo: 700 },
        rainAndWind: { sky: 0x8d989b, sunPower: 0.6, fill: 0xb4c0c6, fillPower: 1.5, fogFrom: 250, fogTo: 1300, ground: WET },
        snow: { sky: 0xd5dbdf, sunPower: 1, fill: 0xeaf1f8, fillPower: 2, fogFrom: 200, fogTo: 1200 },
    };
    const day = DAYS[weather];
    if (!isNight) return { ground: DRY, ...day };
    const dimmed = new THREE.Color(day.sky).lerp(new THREE.Color(0x16202e), 0.85).getHex();
    return { ground: DRY, ...day, sky: dimmed, sun: 0x9db7e0, sunPower: weather === 'clear' || weather === 'heat' ? 0.9 : 0.35, fill: 0x7f9cc4, fillPower: 0.8 };
};
