"""The ground of a village in late summer. Each function returns a finished Surface, seen from straight above.

Grass, stubble and stones are laid down one by one, thousands of them, at twice the final size.
"""
import numpy as np

from surfaces import _dirt, _pieces
from texkit import Surface, blur, cells, cracks, grid, noise, ramp, rgb, step

DRY = '#b39a68', '#c7b07a', '#9a8455', '#d5c18f', '#8b784d', '#a89464'
GREEN = '#7a7c42', '#8b8b4e', '#686d38', '#98915a'
PEBBLES = '#8a7f6e', '#a39885', '#746a5b', '#b5ab97', '#6b5f50'
EARTH = (-2.4, '#4a3b2b'), (-.6, '#66533c'), (.8, '#80694d'), (2.4, '#9b8462')


def _earth(size, tile, seed, bumps=.02, stops=EARTH):
    """Bare dry earth: crumbs, clods and dust."""
    lumps = noise(size, seed, 9, .55)
    s = Surface(size, tile, ramp(.8 * noise(size, seed + 1, 7, .5) + .6 * lumps, *stops), .98)
    s.height += lumps * bumps * .5 + noise(size, seed + 2, 60, .5) * bumps * .16
    s.gloom = 1.1
    return s


def _where(rng, size, count, chance):
    """Random places, kept with the chance the picture gives there."""
    x, y = rng.random(count) * size, rng.random(count) * size
    kept = rng.random(count) < chance[y.astype(int), x.astype(int)]
    return x[kept], y[kept]


def _blades(s, rng, count, chance, colours, length, width, high, curl=.9, lean=None, taper=1):
    """Lays blades of grass or straw where `chance` says. Lengths, widths and heights in metres, as (least, most)."""
    x, y = _where(rng, s.size, count, chance)
    n, metre = len(x), s.size / s.tile
    pick = lambda pair: rng.uniform(*pair, n)
    shades = np.array([rgb(c) for c in colours])[rng.integers(0, len(colours), n)] * rng.uniform(.72, 1.15, (n, 1))
    if s.bed is None: s.bed = s.height.copy()
    ground = s.bed[y.astype(int), x.astype(int)]
    angle = rng.random(n) * 6.3 if lean is None else rng.normal(lean, .5, n)
    top = pick(high)
    s.scatter('blades', np.column_stack([x, y, angle, pick(length) * metre, pick(width) * metre, rng.normal(0, curl, n), ground + top * .2, ground
                                         + top, shades]), taper=taper, round=.25)


def _stones(s, rng, count, small, large, colours, flat=.6, rough=.12):
    metre = s.size / s.tile
    s.scatter('stones', _pieces(rng, s.size, count, small * metre, large * metre, colours, flat / metre), rough=rough)


def dry_grass(size=4096):
    """Steppe grass at the end of August: straw-coloured tufts, some green at the root, earth between."""
    s = _earth(size, 4.0, 401)
    rng = np.random.default_rng(40)
    thick = step(noise(size, 404, 5, .6) + .35 * noise(size, 405, 24, .6), -1.0, 1.0)
    green = step(noise(size, 406, 3, .8), -.4, 1.4) * thick
    _stones(s, rng, 2600, .003, .018, PEBBLES)
    # last year's, trodden flat
    _blades(s, rng, 60000, .25 + .5 * thick, DRY[:3] + ('#6b5d3c',), (.03, .10), (.003, .006), (.002, .014), 1.4)
    _blades(s, rng, 120000, thick * .9, DRY, (.05, .15), (.003, .007), (.015, .06))
    _blades(s, rng, 80000, green * .85, GREEN + DRY[:2], (.05, .14), (.003, .007), (.015, .065))
    _blades(s, rng, 26000, thick * .7, ('#d8c892', '#c8b47a', '#e0d2a4'), (.06, .17), (.002, .004), (.03, .07))
    s.relief = .22
    s.brighten(1.18, (1, 1, 1.08))
    s.tone(noise(size, 407, 3, 1), .07, (1.1, 1, .7))
    return s.half()


def dirt_road(size=4096):
    """A field road seen along its length, which runs up the picture: two ruts, a strip of grass between, five metres wide."""
    tile = 5.0
    s = _earth(size, tile, 421, .014, ((-2.4, '#5f4e3a'), (-.6, '#7d6a50'), (.8, '#988366'), (2.4, '#b19c7c')))
    rng = np.random.default_rng(42)
    x, y = grid(size, tile, tile)
    drift = noise(size, 424, 2, 2, (3, 1)) * .06
    rut = lambda at, wide: np.exp(-((x + drift - at) / wide) ** 2)
    ruts = rut(1.75, .30) + rut(3.35, .30)
    s.height += -.065 * ruts + .022 * (rut(1.25, .2) + rut(2.25, .2) + rut(2.85, .2) + rut(3.85, .2))
    pressed = step(ruts, .2, .8)
    s.colour = s.colour * (1 - .55 * pressed[..., None]) + ramp(noise(size, 425, 12, .8), (-2, '#8f7b60'),
                                                                (2, '#b3a184')) * (.55 * pressed[..., None])
    s.rough -= .10 * pressed
    lug = step(np.abs(((y * 7.0 + np.abs((x + drift - 2.55)) * 5) % 1) - .5), .20, .28)                                      # tractor tyres
    print_ = pressed * step(noise(size, 426, 5, .8), -.6, .5) * lug
    s.height -= print_ * .010; s.tone(print_, -.10)
    s.lay(cracks(size, 427, 700, 4) * pressed * step(noise(size, 428, 4, 1), .2, 1), '#54442f', height=-.004)
    _stones(s, rng, 9000, .003, .024, PEBBLES + ('#94826a',))
    side = step(np.abs(x - 2.5), 1.75, 2.35)
    middle = rut(2.55, .26)
    grass = np.clip(side * .95 + middle * .5, 0, 1) * step(noise(size, 429, 8, .6), -1.6, .5)
    _blades(s, rng, 110000, grass, DRY + GREEN[:3], (.04, .13), (.003, .007), (.01, .045))
    s.relief = .4
    _dirt(s, 430, .08)
    return s.half()


def asphalt(size=2048):
    """An old village street: gravel polished out of the tar, mended cracks, patches, dust at the edges."""
    s = Surface(size, 5.0, ramp(noise(size, 441, 4, .7), (-2, '#5c5853'), (0, '#74706a'), (2, '#8b867e')), .9)
    gravel, tone = cells(size, 442, 90000)
    s.colour *= (.80 + .42 * blur(tone, 1.1))[..., None]
    s.height += np.minimum(gravel, 4) * .0006 + noise(size, 443, 6, 1) * .003
    patch = step(noise(size, 444, 2, 1.8), 1.9, 1.92)
    s.lay(patch * .6, '#3f3e3c', height=.006, rough=.85)
    crazed = step(noise(size, 445, 4, .9), .5, 1.4)
    s.lay(cracks(size, 446, 900, 4) * crazed, '#28251f', height=-.010)
    lines = cracks(size, 447, 14, 5, .8)
    s.lay(lines, '#2a261f', height=-.014)
    # potholes down to the gravel
    gone = step(noise(size, 448, 5, .6), 1.95, 2.02)
    s.lay(gone, ramp(noise(size, 449, 50, .4), (-2, '#6e6250'), (2, '#a29478')), height=-.03, rough=1)
    s.scatter('stones', _pieces(np.random.default_rng(44), size, 5000, 1, 6, PEBBLES, 5.0 / size * .6))
    dust = step(noise(size, 450, 3, .7) + .3 * noise(size, 451, 50, .4), -.2, 2)
    s.lay(dust * .72, '#a29376', rough=.98)
    _dirt(s, 452, .08)
    return s


def ploughed(size=4096):
    """Black earth turned by the plough. The furrows run up the picture, eight to the tile."""
    tile, rows = 4.0, 8
    s = Surface(size, tile, '#4a3d30', .97)
    x, _ = grid(size, rows, 1)
    wave = x + noise(size, 461, 4, 1.4, (2, 1)) * .10
    ridge = .5 + .5 * np.cos((wave % 1) * 2 * np.pi) + .22 * np.sin((wave % 1) * 4 * np.pi)
    lumps = noise(size, 462, 26, .55)
    s.height += ridge * .10 + lumps * .016
    s.colour = ramp(ridge * 1.3 + lumps * .45, (-1, '#30261d'), (.4, '#463829'), (1.3, '#66543f'), (2.4, '#87735a'))
    rng = np.random.default_rng(46)
    _stones(s, rng, 9000, .008, .055, ('#4c3e30', '#5d4c3a', '#6f5c46', '#3f3327'), .85, .16)
    _stones(s, rng, 30000, .003, .012, ('#54452f', '#6a5740', '#7b6850'), .8, .16)
    _blades(s, rng, 5000, np.full((size, size), 1, np.float32), DRY, (.05, .16), (.003, .006), (.01, .03), .5, taper=.2)
    s.relief = .55
    s.brighten(1.25)
    _dirt(s, 467, .10)
    return s.half()


def stubble(size=4096):
    """A wheat field after the harvest: rows of cut stalks, chaff and straw left lying."""
    tile, rows = 4.0, 26
    s = _earth(size, tile, 481, .012, ((-2.4, '#5c4a35'), (-.6, '#776149'), (.8, '#8f7a5a'), (2.4, '#a8936c')))
    rng = np.random.default_rng(48)
    x, _ = grid(size, rows, 1)
    row = step(np.abs(((x + noise(size, 484, 3, 1.5) * .12) % 1) - .5), .28, .05)
    every = np.full((size, size), 1, np.float32)
    straws = '#c9b06c', '#dcc88b', '#b39a58', '#e6d6a0', '#a08749'
    _blades(s, rng, 90000, every * .55, straws, (.02, .09), (.003, .006), (.002, .010), .3, taper=.1)
    _blades(s, rng, 150000, row * .95, straws, (.010, .045), (.004, .008), (.05, .11), .2, taper=0)
    _blades(s, rng, 22000, step(noise(size, 485, 4, .8), -.8, 1.2), straws, (.10, .32), (.003, .006), (.02, .06), .5, taper=.1)
    _blades(s, rng, 9000, step(noise(size, 486, 6, .6), .8, 2), GREEN, (.03, .10), (.003, .006), (.02, .05))
    s.relief = .2
    s.brighten(1.18, (1, 1, 1.06))
    _dirt(s, 487, .08)
    return s.half()


def garden(size=4096):
    """Hoed garden soil: fine crumbs, footprints of weeds, bits of straw and leaf."""
    s = _earth(size, 3.0, 501, .030, ((-2.4, '#392d21'), (-.6, '#524230'), (.8, '#6c5841'), (2.4, '#89745a')))
    rng = np.random.default_rng(50)
    _stones(s, rng, 26000, .004, .026, ('#544431', '#66543e', '#7a664d', '#45382a'), .8, .16)
    _stones(s, rng, 900, .006, .022, PEBBLES)
    weeds = step(noise(size, 504, 6, .6), .9, 1.9)
    _blades(s, rng, 26000, weeds, GREEN, (.03, .10), (.005, .011), (.01, .05))
    _blades(s, rng, 5000, np.full((size, size), 1, np.float32), DRY, (.03, .12), (.003, .006), (.004, .02), .7, taper=.2)
    s.relief = .5
    s.brighten(1.25)
    _dirt(s, 505, .10)
    return s.half()


def mud(size=4096):
    """Autumn mud where boots and wheels have been: tyre tracks, prints, water standing in the low places."""
    tile = 5.0
    s = _earth(size, tile, 521, .030, ((-2.4, '#3b3026'), (-.6, '#514334'), (.8, '#665643'), (2.4, '#7e6d56')))
    rng = np.random.default_rng(52)
    x, y = grid(size, tile, tile)
    drift = noise(size, 524, 2, 2, (3, 1)) * .16
    for middle, deep in ((.95, .045), (2.35, .06), (4.1, .035)):
        track = step(np.abs(x + drift - middle), .19, .14)
        lug = step(np.abs(((y * 8 + np.abs(x + drift - middle) * 9) % 1) - .5), .18, .30) * step(noise(size, 526, 5, .8), -1.2, .2)
        s.height -= track * (deep - lug * .014); s.tone(track, -.10)
        s.height += deep * .55 * np.exp(-((np.abs(x + drift - middle) - .25) / .06) ** 2)
    _stones(s, rng, 9000, .003, .022, PEBBLES)
    _blades(s, rng, 9000, step(noise(size, 528, 5, .6), .2, 1.4), GREEN + DRY[:3], (.04, .13), (.003, .007), (.004, .03), .8)
    low = blur(s.height, size / tile * .03)
    water = step(low + noise(size, 529, 4, 1.2) * .012, -.040, -.050)
    level = s.height.copy(); level[:] = -.055
    s.height = s.height * (1 - water) + level * water
    s.lay(water * .85, '#3f3a33', rough=.06)
    s.lay(step(low, -.02, -.05) * (1 - water) * .5, '#33291f', rough=.45)
    s.relief = .55
    _dirt(s, 531, .08)
    return s.half()
