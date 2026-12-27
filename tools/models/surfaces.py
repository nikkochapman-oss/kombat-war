"""The building materials of the village: walls, roofs, floors, metal, wood. Each function returns a finished Surface.

Down in the picture is down the wall or down the roof. Wood grain runs up and down.
Surfaces that can be tinted are drawn in white paint, with `tint` marking where the paint still holds.
"""
import numpy as np

from texkit import Surface, blur, cells, cracks, grid, noise, ramp, rgb, run_down, specks, step, warp

WAVE = .15                      # metres from crest to crest of a corrugated sheet; the roof models use it too
COURSE = .078                   # height of a course of bricks with its joint
BRICK = .26                     # length of a brick with its joint


def _dirt(s, seed, amount=.10, colour=(1, 1.15, 1.4)):
    """The large, soft unevenness that everything outdoors has: grey-brown where it is dark."""
    s.tone(noise(s.size, seed, 3, .8), amount * .45, colour)
    s.tone(noise(s.size, seed + 1, 11, .8), amount * .4, colour)
    s.tone(noise(s.size, seed + 2, 140, .4), amount * .3)


def _rain(s, seed, strength, colour='#6f675a', metres=.5, waves=30):
    """Dirt that rain has washed down in streaks."""
    starts = step(noise(s.size, seed, waves, .6, (1, .5)), 1.3, 2.6)
    streak = blur(run_down(starts, metres, s.tile), 1.2)
    s.lay(np.clip(streak * strength, 0, 1), colour)


# ── Plaster ──

def plaster(size=2048):
    """Limewashed clay plaster: brushed on every spring, a little of last year's coat showing."""
    s = Surface(size, 4.0, ramp(noise(size, 1, 3, .9), (-2, '#cfc8b8'), (0, '#dedacd'), (2, '#e9e6dc')), .92)
    s.tint = np.ones((size, size), np.float32)
    s.height += noise(size, 2, 5, 1.3) * .0022 + noise(size, 3, 60, 1) * .00022
    across, upright = noise(size, 4, 60, .7, (.12, 1)), noise(size, 5, 60, .7, (1, .12))
    brush = np.where(noise(size, 6, 5, 1.2) > 0, across, upright)
    s.tone(brush, .016); s.height += brush * .00012
    coat = noise(size, 7, 7, .55)
    old = step(coat, 2.05, 2.11)                                # flakes a coat thick, sharp at the edge
    s.lay(old, '#c3b79c', height=-.0012, tint=.75)
    bare = step(coat + .25 * noise(size, 8, 40, .5), 2.75, 2.82)
    clay = ramp(noise(size, 9, 40, .5), (-2, '#8b7455'), (2, '#b29a75'))
    s.lay(bare, clay, height=-.004, rough=1, tint=0)
    lines = cracks(size, 10, 90, 2.2) * step(noise(size, 11, 3, 1), -.1, .9)
    s.lay(lines * .75, '#6a5f4d', height=-.0012, tint=.3)
    _rain(s, 12, .28, '#8d8474', .7)
    s.lay(step(noise(size, 13, 22, .5), 1.7, 3) * .22, '#8a8371')
    _dirt(s, 14, .055)
    return s


def plaster_flaked(size=2048):
    """The same wall after years without an owner: the lime has come off in sheets, down to grey cement and clay."""
    s = plaster(size)
    s.brighten(.95)
    loose = noise(size, 21, 4, .62) + .25 * noise(size, 22, 30, .5)
    off = step(loose, .28, .32)
    cement = ramp(noise(size, 23, 14, .5), (-2, '#7d756a'), (0, '#9a9183'), (2, '#b1a897'))
    s.lay(off, cement, height=-.003, rough=.98, tint=0)
    s.height += off * noise(size, 24, 200, .5) * .0005
    rim = step(loose, .10, .28) * (1 - off)                     # the edge curls up and lets light under it
    s.height += rim * .0015; s.tone(rim, .05)
    deep = step(loose + .3 * noise(size, 25, 12, .6), 1.35, 1.42)
    clay = ramp(noise(size, 26, 60, .4), (-2, '#7a6040'), (2, '#a98d62'))
    s.lay(deep, clay, height=-.009, rough=1, tint=0)
    s.lay(cracks(size, 27, 160, 2.6) * .8, '#57503f', height=-.002, tint=.2)
    _rain(s, 28, .5, '#6b6355', .9)
    return s


def inside_plaster(size=1024):
    """A room wall: whitewash above an old, faded, block-printed pattern that shows through."""
    s = Surface(size, 2.0, ramp(noise(size, 31, 3, .8), (-2, '#b3ab92'), (2, '#cdc7b1')), .9)
    s.tint = np.ones((size, size), np.float32)
    x, y = grid(size, 10, 10)
    x = x + .5 * (np.floor(y) % 2)
    u, v = (x % 1 - .5) * 2, (y % 1 - .5) * 2
    far, turn = np.hypot(u, v), np.arctan2(v, u)
    flower = step(far - .34 - .16 * np.cos(5 * turn), .05, -.05)
    stem = step(np.abs(u + .12 * np.sin(v * 3)), .08, .02) * step(np.abs(v), 1, .5)
    left = step(noise(size, 32, 4, .6), -.4, .6)
    s.lay(np.maximum(flower, stem * .6) * left * .42, '#8a7f5a')
    s.height += noise(size, 33, 6, 1) * .001
    s.lay(step(noise(size, 34, 5, .5), 1.5, 1.56), '#958a74', height=-.003, tint=0)
    s.lay(cracks(size, 35, 40, 1.6) * .7, '#5d5645', height=-.001)
    _dirt(s, 36, .10)
    return s


# ── Brick ──

def _brickwork(size, seed, tones, mortar, spread, chips):
    """Running bond, every brick with its own colour, worn corners and pits."""
    across, down = 12, 40
    tile = across * BRICK
    s = Surface(size, tile, ramp(noise(size, seed, 160, .3), (-2, mortar[0]), (2, mortar[1])), .97)
    x, y = grid(size, across, down)
    bend = size / tile * .0022
    x = x + noise(size, seed + 1, 40, 1.2) * bend * across / size
    y = y + noise(size, seed + 2, 40, 1.2) * bend * down / size
    row = np.floor(y)
    x = x + .5 * (row % 2)
    col = np.floor(x) % across
    number = (row % down * across + col).astype(int)
    rng = np.random.default_rng(seed)
    pick = lambda: rng.random(across * down).astype(np.float32)[number]
    edge = np.minimum((.5 - np.abs(x % 1 - .5)) * BRICK, (.5 - np.abs(y % 1 - .5)) * COURSE)      # metres from the brick's edge
    ragged = edge - .0048 - .0015 * np.maximum(noise(size, seed + 3, 70, .9), -1) - .004 * step(noise(size, seed + 4, 34, .5), 1.6 - chips,
            2.6 - chips)
    brick = step(ragged, -.0006, .0012)
    face = ramp(pick() * .75 + .25 * step(noise(size, seed + 5, 25, .6), -2, 2), *tones)
    face *= (1 + spread * (pick() - .5))[..., None]
    s.lay(brick, face, height=.0038, rough=.9)
    s.height += brick * ((pick() - .5) * .003 + noise(size, seed + 6, 220, .4) * .0004)
    pits = step(noise(size, seed + 7, 120, .3), 1.9, 2.3) * brick
    s.lay(pits * .6, '#4a3a30', height=-.0015)
    return s, brick, pick


def red_brick(size=2048):
    s, brick, pick = _brickwork(size, 41, ((0, '#6d3a2d'), (.35, '#8a4a37'), (.7, '#9f5c45'), (1, '#b37a5d')), ('#a0988a', '#bdb5a7'), .30, .35)
    s.lay(brick * step(pick(), .93, .95) * .6, '#4a2a24')                                        # a few burnt too hard
    s.lay(step(noise(size, 48, 6, .5), .9, 2.4) * .38, '#c9bfb0')                                # white salt drawn out by damp
    s.lay(step(noise(size, 49, 5, .6), 1, 2.6) * .4, '#453c33')
    _rain(s, 50, .25, '#4e443b', .8)
    _dirt(s, 51, .13)
    return s


def silicate_brick(size=2048):
    """White sand-lime brick, the standard of village houses since the 1960s: grey-cream, sharp-edged, dirty at the joints."""
    s, brick, pick = _brickwork(size, 61, ((0, '#a9a498'), (.5, '#bdb8ab'), (1, '#cfcabd')), ('#97917f', '#b0aa9b'), .12, 0)
    s.lay(brick * step(pick(), .88, .9) * .5, '#a89a86')
    s.lay(step(noise(size, 68, 7, .55), .8, 2.6) * .42, '#6e685c')
    _rain(s, 69, .38, '#6a6459', .9)
    _dirt(s, 70, .10)
    return s


def broken_plaster(size=2048):
    """White plaster shot and shaken off a brick wall: a hand's breadth of ragged edge, bricks bare beneath."""
    s = red_brick(size)
    s.colour = s.colour * .82 + rgb('#b9ae9f') * .18                                              # dust of the plaster on the bricks
    shape = noise(size, 81, 3, .75) + .12 * noise(size, 82, 45, .5)
    holds = step(shape, -.55, -.50)
    over = plaster(size)
    thick = .016 + .004 * step(shape, -.53, 0)
    s.lay(holds, over.colour, rough=.92)
    s.height = s.height * (1 - holds) + (thick + over.height) * holds
    s.tint = over.tint * holds
    skim = step(shape, -.75, -.70) * (1 - holds) * step(noise(size, 83, 25, .5), -.4, .1)         # the first coat still sticks here and there
    s.lay(skim, ramp(noise(size, 84, 60, .4), (-2, '#8e8372'), (2, '#ada18d')), height=.006, tint=0)
    s.lay(step(shape, -.50, -.45) * step(shape, -.40, -.45), '#a79c88', tint=.4)                  # the fresh break is paler and greyer
    s.lay(cracks(size, 85, 70, 2.8, 1.5) * holds * .8, '#5c5344', height=-.004)
    return s


def burnt_wall(size=2048):
    """A wall after a fire: soot over plaster, scorched pale where it burnt hottest, brick bare where the plaster sprang off."""
    s = broken_plaster(size)
    heat = noise(size, 91, 2, .8, (1, .6)) + .18 * noise(size, 92, 24, .6)
    soot = step(heat, 1.3, -.7)
    s.colour = s.colour * (1 - .45 * step(heat, 1.6, .2)[..., None] * rgb('#dfe6ee'))
    s.lay(np.maximum(soot * .86, .35), ramp(noise(size, 93, 30, .5), (-2, '#1c1815'), (2, '#3d3731')), rough=.98)
    s.lay(step(noise(size, 94, 12, .5), 1.4, 2.6) * .5, '#97908a')                                # ash
    _rain(s, 95, .5, '#0f0d0c', .9, 24)
    s.tint = None
    s.gloom = .7
    return s


# ── Wood ──

PLANKS = 12                     # planks across one picture of wood; planks modelled one by one take a strip each

def _planks(size, seed, tile, tones, wear=1.0):
    """Boards side by side: rings, fibres, knots and splits, each board from another tree."""
    x, y = grid(size, PLANKS, 1)
    number = np.floor(x).astype(int) % PLANKS
    rng = np.random.default_rng(seed)
    pick = lambda low=0, high=1: rng.uniform(low, high, PLANKS).astype(np.float32)[number]
    inside, v = x % 1, y
    knots, swirl = np.zeros((size, size), np.float32), np.zeros((size, size), np.float32)
    for plank in range(PLANKS):
        for _ in range(rng.integers(0, 4)):
            kx, ky, r = rng.uniform(.2, .8), rng.random(), rng.uniform(.05, .11)
            here = number == plank
            dy = ((v - ky + .5) % 1 - .5) * PLANKS / 2.2
            far = np.hypot(inside - kx, dy)
            knots = np.where(here, np.maximum(knots, step(far, r, r * .55)), knots)
            swirl = np.where(here, swirl + .22 * np.sign(inside - kx) * np.exp(-(far / (r * 2.6)) ** 2), swirl)
    drift = noise(size, seed + 1, 4, 1.5, (1, 5)) * .13
    ring = (inside + swirl * .5 + drift) * pick(3.5, 8) + pick(0, 9)
    ring = ring + .22 * noise(size, seed + 2, 14, 1, (1, 7))
    grain = (ring % 1) ** 2.2                                     # slow, then sharply dark: summer and winter wood
    fibre = noise(size, seed + 3, 30, .5, (1, 18))
    s = Surface(size, tile, ramp(.5 - .34 * grain + .10 * fibre + pick(-.16, .16), *tones), .88)
    s.tone(pick(-1, 1), .13, (1, 1.1, 1.2))
    s.lay(knots * .8, tones[0][1]); s.lay(knots * step(noise(size, seed + 4, 60, .5), .3, 1), '#1e1712')
    split = step(noise(size, seed + 5, 22, .45, (1, 26)), 2.05, 2.5) * wear
    s.lay(split * .85, '#1c1713', height=-.004)
    s.height += -grain * .0009 * wear + fibre * .0004 * wear + knots * .0008 + pick(-.0015, .0015)
    gap = step(np.minimum(inside, 1 - inside) * tile / PLANKS, .0042, .0018)
    s.lay(gap, '#100d0b', height=-.014, rough=1)
    return s, inside, v, pick


NAILS = (.12, .62)              # how far down the picture the rows of nails are

def _nails(s, inside, v, pick, stain):
    size, aspect = s.size, PLANKS
    heads = np.zeros((size, size), np.float32)
    for level in NAILS:
        for side in (.24, .76):
            far = np.hypot((inside - side + pick(-.05, .05)) / aspect, v - level + pick(-.004, .004)) * s.tile
            heads = np.maximum(heads, step(far, .0052, .0036))
    s.lay(np.clip(blur(run_down(heads, .10, s.tile), 1.6) * stain, 0, 1), '#3b241a')
    s.lay(heads, '#4b372c', height=.0015, metal=.4, rough=.7)


def grey_planks(size=2048):
    """Bare boards that rain and sun have turned silver."""
    s, inside, v, pick = _planks(size, 101, 1.8, ((0, '#453e36'), (.3, '#7a7267'), (.7, '#a29b8f'), (1, '#b9b3a7')))
    s.lay(step(noise(size, 107, 5, .7), .7, 2.5) * .5, '#6f5a42')                                  # brown where it is sheltered
    s.lay(step(noise(size, 108, 9, .5), 1.4, 2.6) * .35, '#5d6242')                                # green where it stays wet
    _nails(s, inside, v, pick, .4)
    _dirt(s, 109, .12)
    return s


def painted_planks(size=2048, sound=0):
    """Oil paint on boards, split along the grain and gone where the weather gets at it. `sound` from 0 to 1 is how much of it has kept."""
    s, inside, v, pick = _planks(size, 121, 1.8, ((0, '#40372e'), (.35, '#6b6054'), (.7, '#8d8375'), (1, '#a59b8c')))
    hold = noise(size, 127, 7, .5, (1, 5)) + .5 * noise(size, 128, 3, 1) - 1.1 * step(np.minimum(inside, 1 - inside), .09, 0) + pick(-.4, .4) + 1.5 * sound
    paint = step(hold, -1.22, -1.10)
    coat = ramp(noise(size, 129, 6, .7), (-2, '#cbc9c2'), (2, '#e6e4de'))
    grooves = np.clip(s.height * 260, -.4, .1)
    s.lay(paint, coat * (1 + .45 * grooves)[..., None], rough=.62, tint=1)
    s.height += paint * .0009
    hair = step(noise(size, 130, 60, .35, (1, 14)), 1.75, 2.3) * paint
    s.lay(hair * .7 * (1 - .8 * sound), '#574b3e', height=-.0009, tint=.25)
    s.lay(step(hold, -.95, -1.10) * paint * .35, '#9c9488')                                        # thin, chalky paint round the bare spots
    _nails(s, inside, v, pick, .22)
    _dirt(s, 131, .10)
    return s


def sound_paint(size=1024):
    """The same paint indoors, on doors and cupboards of houses that were lived in until lately: worn, but not peeling."""
    return painted_planks(size, 1)


def floor_boards(size=1024):
    """Oil paint on the boards of a village floor, worn through where people walk. White here: the slot gives it one of the usual colours."""
    s, inside, v, pick = _planks(size, 141, 1.8, ((0, '#3a2f25'), (.5, '#746451'), (1, '#96866d')), .6)
    worn = noise(size, 147, 4, .7) + .3 * noise(size, 148, 30, .5, (1, 6))
    s.lay(step(worn, -.75, -.35), ramp(noise(size, 149, 5, .6), (-2, '#b7b1a6'), (2, '#d6d1c6')), rough=.5, tint=1)
    s.lay(step(worn, .1, -.6) * .35, '#7d7263', rough=.8, tint=.4)                                  # thin round the bare places
    s.lay(step(noise(size, 150, 30, .4), 1.5, 2.6) * .5, '#a69c8a', rough=.95)                      # dust and crumbs of plaster
    _nails(s, inside, v, pick, 0)
    _dirt(s, 151, .12)
    return s


def linoleum(size=1024):
    """Linoleum from the seventies: squares in two tones laid like tiles, scuffed, with holes down to the grey backing."""
    s = Surface(size, 2.0, '#bdb6a6', .55)
    x, y = grid(size, 8, 8)
    odd = (np.floor(x) + np.floor(y)) % 2
    s.tone(odd - .5, .20)
    s.tone(noise(size, 341, 14, .5, (1, 3)) * (odd * 2 - 1), .06)
    s.lay(step(np.minimum(np.minimum(x % 1, 1 - x % 1), np.minimum(y % 1, 1 - y % 1)), .03, .012) * .5, '#6f685c')
    s.tint = np.ones((size, size), np.float32)
    scuffed = step(noise(size, 342, 4, .6) + .3 * noise(size, 343, 40, .4), .4, 2.0)
    s.lay(scuffed * .55, '#8f887b', rough=.85, tint=.4)
    gone = step(noise(size, 344, 3, .6) + .2 * noise(size, 345, 30, .5), 1.75, 1.80)
    s.lay(gone, ramp(noise(size, 346, 60, .4), (-2, '#4f4a42'), (2, '#7b7467')), height=-.003, rough=1, tint=0)
    s.lay(cracks(size, 347, 12, 2.2) * .7, '#453f37', height=-.001, tint=.3)
    _dirt(s, 348, .12)
    return s


# ── Roofs ──

def cement_sheet(size=2048):
    """Shifer: corrugated asbestos cement, grey, with moss and lichen. The waves themselves are in the models; here is
    only what lies on them, in step with them: dirt in the valleys, nails on the crests, the joints between sheets."""
    waves, sheets, rows = 30, 5, 3
    tile = waves * WAVE
    s = Surface(size, tile, ramp(noise(size, 161, 4, .75), (-2, '#928e85'), (0, '#aaa69c'), (2, '#bdb9ae')), .96)
    x, y = grid(size, waves, rows)
    valley = .5 - .5 * np.cos(x * 2 * np.pi)                                                        # 0 on the crest, 1 in the valley
    row = np.floor(y).astype(int) % rows
    shift = np.array([0, 3, 0])[row]
    sheet = np.floor((x + shift) / 6).astype(int) % sheets
    rng = np.random.default_rng(5)
    pick = rng.uniform(-1, 1, (rows, sheets)).astype(np.float32)[row, sheet]
    s.tone(pick, .10, (1, 1.05, 1.15))
    s.tone(noise(size, 162, 240, .3), .05); s.height += noise(size, 163, 150, .5) * .0004
    fibres = step(noise(size, 164, 90, .4, (1, 3)), 1.2, 2.6)
    s.lay(fibres * .25, '#c5c2b8')
    wet = .7 * noise(size, 165, 7, .35) + .45 * noise(size, 166, 60, .4) + 1.0 * valley + .5 * step(y % 1, .55, 1)
    s.lay(step(wet, .75, 2.6) * .62, '#57544a')                                                     # black algae, mostly where water runs
    moss = step(wet + .8 * noise(size, 167, 30, .35) - .55, 1.9, 2.5)
    s.lay(moss * .85, ramp(noise(size, 168, 90, .3), (-2, '#47472e'), (2, '#7d7a50')), height=.005, rough=1)
    for seed, colour, how_many in ((169, '#b9b79e', 420), (170, '#a88a3e', 130)):                   # lichen: pale and orange crusts
        spots = specks(size, seed, how_many, 3, 34)
        spots = warp(spots, noise(size, seed + 20, 60, .5) * 5, noise(size, seed + 21, 60, .5) * 5)
        crust = spots * step(noise(size, seed + 22, 100, .4), -.8, .3) * step(noise(size, seed + 23, 4, 1), -.2, .8)
        s.lay(crust * .75, colour, height=.001)
    _rain(s, 175, .42, '#55524a', 1.0, 40)
    joint = np.abs((x + shift) % 6 - .5) * WAVE
    s.lay(step(joint, .010, .003), '#2c2a25', height=-.004)
    s.lay(step(y % 1, .012, .003) + step(y % 1, .985, .998), '#2a2822')
    nails, crest = np.zeros((size, size), np.float32), np.minimum(x % 1, 1 - x % 1) * WAVE
    for level in (.10, .55):
        on = (np.floor(x + .5).astype(int) % 6 == 2) | (np.floor(x + .5).astype(int) % 6 == 5)
        nails = np.maximum(nails, step(np.hypot(crest, (y % 1 - level) * tile / rows), .013, .008) * on)
    s.lay(np.clip(blur(run_down(nails, .16, tile), 2) * .55, 0, 1), '#6e452b')
    s.lay(nails, '#4a3024', height=.003, metal=.5, rough=.7)
    _dirt(s, 176, .10)
    return s


def rusty_sheet(size=2048):
    """Galvanised sheet a long way into rust: zinc grey between brown fields, streaks below every seam."""
    s = Surface(size, 6.0, ramp(noise(size, 181, 9, .8), (-2, '#686765'), (0, '#7f7d79'), (2, '#95918a')), .60)
    s.metal += .85
    spangle = cells(size, 182, 16000)[1]
    s.tone(spangle - .5, .10)
    x, y = grid(size, 6, 4)
    seam = np.minimum(np.minimum(x % 1, 1 - x % 1), np.minimum(y % 1, 1 - y % 1) * 1.5)
    eaten = .8 * noise(size, 183, 9, .4) + .45 * noise(size, 184, 40, .4) + .5 * step(seam, .12, 0)
    seeds = step(eaten, 1.0, 1.7)
    streak = blur(run_down(seeds * step(noise(size, 185, 90, .5, (1, .3)), -.3, 1.2), .5, s.tile), 1)
    s.lay(np.clip(step(eaten, -.9, 1.2) * .82 + streak * .6, 0, 1), ramp(noise(size, 186, 40, .5), (-2, '#684634'), (2, '#96694b')), rough=.85,
          metal=.15)
    core = step(eaten, .75, 1.7)
    s.lay(core, ramp(noise(size, 187, 60, .4), (-2, '#40291f'), (0, '#5d3a2a'), (2, '#7f4e35')), rough=.95, metal=0)
    s.height += core * noise(size, 188, 130, .5) * .0006 + noise(size, 189, 7, 1.4) * .0012
    s.lay(step(np.minimum(x % 1, 1 - x % 1), .010, .006) * .8 + step(np.minimum(y % 1, 1 - y % 1), .007, .004) * .8, '#2a1d16', height=-.002,
          metal=0, rough=.9)
    _dirt(s, 190, .10)
    return s


def painted_metal(size=2048):
    """Sheet steel under oil paint: faded, chipped to primer and rust. For roofs, gates, cars and tractors."""
    s = Surface(size, 3.0, ramp(noise(size, 201, 4, .8), (-2, '#c6c4bf'), (2, '#e8e6e2')), .66)
    s.tint = np.ones((size, size), np.float32)
    s.tone(noise(size, 202, 50, .5, (1, .3)), .03)
    s.height += noise(size, 203, 6, 1.5) * .0016
    fade = step(noise(size, 204, 3, .7) + .3 * noise(size, 205, 40, .5), .3, 1.9)
    s.lay(fade * .30, '#ece7dc', rough=.8, tint=.8)
    chip = noise(size, 206, 5, .55) + .35 * noise(size, 207, 45, .5)
    s.lay(step(chip, 1.72, 1.76), '#7d4a3a', height=-.0002, rough=.8, tint=0)                        # red primer
    s.lay(step(chip, 1.82, 1.92), ramp(noise(size, 208, 50, .4), (-2, '#3e251b'), (0, '#64391f'), (2, '#8f5631')), height=.0004, rough=.95, tint=0)
    source = step(chip, 1.55, 1.9) * step(noise(size, 209, 100, .5, (1, .4)), 0, 1.4)
    s.lay(np.clip(blur(run_down(source, .35, 3.0), 1.3) * .5, 0, 1), '#74472b', rough=.85, tint=.15)
    scratch = step(noise(size, 210, 25, .35, (7, .5)), 2.6, 3.1)
    s.lay(scratch * .6, '#8f8a84', tint=.4)
    _rain(s, 211, .30, '#6d675d', .8)
    _dirt(s, 212, .08)
    return s


def clay_tiles(size=2048):
    """Pressed clay tiles, laid from the eave up, each course over the last, mossy in the shade of its edge."""
    across, down = 10, 8
    s = Surface(size, 2.4, '#8a4a30', .93)
    x, y = grid(size, across, down)
    row = np.floor(y)
    x = x + .5 * (row % 2) + noise(size, 221, 9, 2.2) * .014
    y = y + noise(size, 222, 9, 2) * .014
    u, v = x % 1, y % 1
    rng = np.random.default_rng(22)
    number = ((np.floor(y) % down) * across + np.floor(x) % across).astype(int)
    pick = lambda low=0, high=1: rng.uniform(low, high, across * down).astype(np.float32)[number]
    s.colour = ramp(pick() + .10 * noise(size, 223, 20, .6), (-.1, '#6b3423'), (.3, '#8c462e'), (.7, '#a65a3b'), (1.1, '#bd7a55'))
    # the rib over the joint and the hump in the middle
    roll = np.exp(-((u - .12) / .085) ** 2) * .020 + np.exp(-((u - .62) / .16) ** 2) * .011
    # lowest under the next course, highest at its own lower edge
    s.height = roll + v * .022 + pick(-.002, .002) + noise(size, 224, 160, .5) * .0004
    s.lay(step(u, .022, .006) * .8, '#2b1812', height=-.006)
    s.lay(step(v, .06, .0) * .75, '#24150f')
    damp = noise(size, 226, 3, .7) + .5 * noise(size, 227, 45, .4) + 1.1 * step(v, .35, 0)
    s.lay(step(damp, .9, 2.4) * .6, '#4b3a2b')
    s.lay(step(damp + .3 * noise(size, 228, 80, .3), 2.0, 2.5) * .85, ramp(noise(size, 229, 90, .3), (-2, '#44451f'), (2, '#7f7a3e')), height=.004,
          rough=1)
    s.lay(specks(size, 230, 260, 3, 17) * step(noise(size, 231, 90, .4), -.6, .4) * .6, '#b5ad95')
    _dirt(s, 232, .12)
    return s


# ── Stone, metal, glass, small stuff ──

def concrete(size=2048):
    """Cast concrete: board marks, blow-holes, rust from the bars, dark where water stands."""
    s = Surface(size, 4.0, ramp(noise(size, 241, 3, .75), (-2, '#7c786f'), (0, '#96928a'), (2, '#aaa69c')), .94)
    x, y = grid(size, 1, 16)
    board = np.random.default_rng(24).uniform(-1, 1, 16).astype(np.float32)[np.floor(y).astype(int) % 16]
    s.tone(board, .03); s.height += board * .0006
    s.lay(step(np.minimum(y % 1, 1 - y % 1), .02, .004) * .35, '#5f5b53', height=.0010)
    s.tone(noise(size, 242, 200, .35), .05); s.height += noise(size, 243, 12, .9) * .0009
    holes = specks(size, 244, 1500, 1, 8)
    s.lay(holes * .8, '#4d4941', height=-.005)
    worn = step(noise(size, 245, 5, .6) + .2 * noise(size, 246, 60, .4), 1.25, 1.45)                 # skin gone, gravel showing
    gravel, tone = cells(size, 247, 26000)
    s.lay(worn, ramp(tone, (0, '#6b655b'), (.5, '#8c8577'), (1, '#b0a690')), height=-.004)
    s.height += worn * np.minimum(gravel, 6) * .0005
    s.lay(cracks(size, 248, 26, 3) * .85, '#3f3b34', height=-.005)
    s.lay(step(noise(size, 249, 6, .6), .9, 2.4) * .45, '#5c574c')
    _rain(s, 250, .35, '#57524a', 1.1)
    _dirt(s, 251, .09)
    return s


def glass(size=512):
    """Old window glass, dusty in the corners. Dark, because a room is darker than the day outside."""
    s = Surface(size, 1.0, ramp(noise(size, 261, 2, 1), (-2, '#141a1d'), (2, '#28333a')), .10)
    s.height += noise(size, 262, 2, 2) * .0012
    dust = step(noise(size, 263, 3, .6), .2, 2.4)
    s.lay(dust * .45, '#7d7a70', rough=.55)
    s.lay(run_down(specks(size, 264, 60, 1, 3), .12, 1.0) * .25, '#8b877b', rough=.5)
    return s


def gilding(size=512):
    """Gold leaf on the domes, plate by plate."""
    s = Surface(size, 2.0, ramp(noise(size, 271, 3, .7), (-2, '#c18f3a'), (0, '#dcae52'), (2, '#efcd7c')), .26)
    s.metal += 1
    x, y = (part + .5 for part in grid(size, 5, 4))                  # no joint on the edge of the picture
    plate = np.random.default_rng(27).uniform(-1, 1, 20).astype(np.float32)[(np.floor(y).astype(int) % 4) * 5 + np.floor(x).astype(int) % 5]
    s.tone(plate, .05); s.rough += plate * .04
    s.lay(step(np.minimum(np.minimum(x % 1, 1 - x % 1), np.minimum(y % 1, 1 - y % 1)), .02, .004) * .6, '#7c5726', height=-.0008)
    s.lay(step(noise(size, 272, 10, .5), 1.2, 2.8) * .5, '#75603a', rough=.7)
    s.height += noise(size, 273, 5, 1.6) * .001
    return s


def burlap(size=1024):
    """Sandbag cloth: a coarse weave, sun-bleached."""
    s = Surface(size, 1.0, ramp(noise(size, 281, 4, .7), (-2, '#7c6b4c'), (0, '#99875f'), (2, '#b2a27a')), 1)
    x, y = grid(size, 150, 150)
    x, y = x + noise(size, 282, 9, 1) * .6, y + noise(size, 283, 9, 1) * .6
    over = (np.floor(x) + np.floor(y)) % 2
    thread = np.where(over > 0, np.abs(np.sin(x * np.pi)) * np.abs(np.sin(y * np.pi)) ** .3,
                      np.abs(np.sin(y * np.pi)) * np.abs(np.sin(x * np.pi)) ** .3)
    s.tone(thread - .55, .40); s.height += thread * .0012 + noise(size, 284, 5, 1.2) * .003
    s.tone(noise(size, 285, 60, .4, (1, 12)) + noise(size, 286, 60, .4, (12, 1)), .06)
    s.lay(step(noise(size, 287, 4, .6), .6, 2.4) * .5, '#5b4b35')
    _dirt(s, 288, .10)
    return s


def bark(size=1024):
    """Grey furrowed bark, for trunks, logs and poles."""
    s = Surface(size, 1.0, '#6a6156', .97)
    pull = noise(size, 291, 5, 1) * 22
    plate = noise(size, 293, 14, .8, (1, 5))
    ridge = 1 - np.abs(warp(plate, pull, 0)) / 1.6
    s.height += -.012 * step(ridge, .35, 1) + noise(size, 294, 50, .5, (1, 3)) * .0012
    s.colour = ramp(-step(ridge, .2, 1) + .25 * noise(size, 295, 40, .4, (1, 2)), (-1.3, '#2b241d'), (-.6, '#544a3e'), (0, '#80776a'),
                    (.6, '#9d9587'))
    s.lay(step(noise(size, 296, 6, .5), 1, 2.4) * .5, '#73774f')
    _dirt(s, 297, .12)
    return s


def _pieces(rng, size, count, small, large, colours, height):
    """Numbers for `Surface.scatter('stones')`: sizes in pixels, mostly small ones."""
    shades = np.array([rgb(c) for c in colours])[rng.integers(0, len(colours), count)] * rng.uniform(.8, 1.15, (count, 1))
    radius = small + (large - small) * rng.random(count) ** 3
    return np.column_stack([rng.random(count) * size, rng.random(count) * size, radius, rng.uniform(.55, 1, count),
                            rng.random(count) * 6.3, radius * height, shades])


def rubble(size=2048):
    """What lies under a broken wall: brick, plaster and mortar, ground to dust between."""
    s = Surface(size, 2.0, ramp(noise(size, 301, 6, .5), (-2, '#7d7163'), (2, '#a4988a')), 1)
    s.height += noise(size, 302, 5, .9) * .012
    rng, metre = np.random.default_rng(30), size / 2.0
    plastery, bricky = ('#b7ad9c', '#c9c0ae', '#a0968a', '#8d8478'), ('#8e4a35', '#a3593f', '#75392a', '#b07a5e')
    s.scatter('stones', _pieces(rng, size, 26000, 1.5, 9, plastery + bricky[:2], 1 / metre * .9), rough=.14)
    s.scatter('stones', _pieces(rng, size, 1100, .012 * metre, .05 * metre, bricky + plastery[:2], 1 / metre * .8), rough=.10)
    s.scatter('stones', _pieces(rng, size, 5000, 1.5, 8, plastery, 1 / metre * .7), rough=.14)
    _dirt(s, 303, .10)
    return s.half()


def debris(size=2048):
    """The skin of a heap of rubble: sharp-edged bits of brick, mortar and plaster pressed into grey dust."""
    s = Surface(size, 1.6, ramp(noise(size, 321, 6, .5), (-2, '#6f675c'), (0, '#8a8175'), (2, '#a29a8c')), 1)
    s.height += noise(size, 322, 5, .8) * .012
    for seed, count, gap, share in ((323, 900, 9, .30), (326, 5200, 4, .42), (329, 26000, 2, .5)):   # large pieces first, crumbs over them
        away, tone = cells(size, seed, count)
        away = warp(away, noise(size, seed + 1, 60, .5) * 3, noise(size, seed + 2, 60, .5) * 3)
        piece = step(away, gap, gap + 1.5) * (tone < share)
        colour = ramp(tone / share, (0, '#7c4536'), (.22, '#94604c'), (.30, '#8e867a'), (.62, '#a8a092'), (.80, '#beb6a6'), (1, '#6d655a'))
        s.lay(piece, colour, height=.03 * (40 / count) ** .5)
        s.height += piece * (tone / share - .5) * .10 * (40 / count) ** .5
    s.lay(step(noise(size, 333, 5, .6), .3, 2.2) * .35, '#90887b')                                  # dust that has settled
    _dirt(s, 334, .10)
    return s.half()


def straw(size=2048):
    """Pressed straw, for bales and stacks."""
    s = Surface(size, 1.2, '#6e5a30', 1)
    rng = np.random.default_rng(31)
    for layer in range(3):
        n = 16000
        shades = np.array([rgb(c) for c in ('#c0a058', '#d3b770', '#a9894a', '#e0cb8c', '#8e7440')])[rng.integers(0, 5, n)] * rng.uniform(.75, 1.1,
                (n, 1))
        z = rng.uniform(0, .012, n) + layer * .008
        s.scatter('blades', np.column_stack([rng.random(n) * size, rng.random(n) * size, rng.normal(0, .55, n) + rng.integers(0, 2, n) * np.pi,
                  rng.uniform(60, 330, n), rng.uniform(4, 8, n), rng.normal(0, .25, n), z, z + rng.uniform(-.004, .004, n), shades]), taper=.1,
                  round=.35)
    s.relief = .35
    _dirt(s, 311, .12)
    return s.half()
