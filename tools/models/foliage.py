"""Leaf cards and crops: pictures with holes. Each function returns (Surface, opacity), both square.

Leaves are drawn one by one at three times the final size, back to front, so that lower ones lie in shade.
What each part of a sheet holds is written beside it as (left, top, right, bottom) shares of the picture; the plants
in plants.py cut their cards out along these lines.
"""
import cv2
import numpy as np

from texkit import Surface, blur, noise, rgb, step

DULL = .30                      # share of the colour that the country has lost: everything that grows stays in one dull range
OVER = 3                        # drawn this much larger, then shrunk

# where to find what on the sheets
TWIGS = (0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1)
SUN_HEAD, SUN_LEAF, SUN_BACK, SUN_STEM = (0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.75, .5, .85, 1)
WHEAT, GRASSES = (0, 0, .5, .5), ((.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1))
NETTLES, DRY_STALKS, BURDOCK, SUCKERS = TWIGS                   # on the sheet of weeds; of burdock a single leaf, see plants.rosette
FALLEN, SCATTERED = (TWIGS[0], TWIGS[1]), (TWIGS[2], TWIGS[3])  # on the sheet of litter: lying thick, and a few only


class Sheet:
    """A picture being drawn: colour, opacity, and which way each leaf faces."""

    def __init__(self, size, seed):
        self.size, self.big, self.rng = size, size * OVER, np.random.default_rng(seed)
        self.colour = np.zeros((self.big, self.big, 3), np.float32)
        self.opacity, self.height = (np.zeros((self.big, self.big), np.float32) for _ in range(2))
        self.level = 0

    def shape(self, outline, colour, lift=1.0, shade=None):
        """Fills an outline given in shares of the picture. `shade` is called with (picture x, picture y) for its tone."""
        points = np.asarray(outline, np.float32) * self.big
        x0, y0 = np.maximum(points.min(0).astype(int) - 2, 0)
        x1, y1 = np.minimum(points.max(0).astype(int) + 3, self.big)
        if x1 <= x0 or y1 <= y0: return
        mask = np.zeros((y1 - y0, x1 - x0), np.uint8)
        cv2.fillPoly(mask, [np.round((points - (x0, y0)) * 16).astype(np.int32)], 255, cv2.LINE_AA, 4)
        m = mask.astype(np.float32) / 255
        tone = np.full(m.shape, 1, np.float32)
        if shade:
            y, x = np.mgrid[y0:y1, x0:x1].astype(np.float32) / self.big
            tone = shade(x, y)
        here = np.s_[y0:y1, x0:x1]
        self.colour[here] += (rgb(colour) * tone[..., None] - self.colour[here]) * m[..., None]
        self.opacity[here] = np.maximum(self.opacity[here], m)
        self.level += .00002
        self.height[here] = self.height[here] * (1 - m) + (self.level + lift * .004 * tone) * m

    def leaf(self, root, angle, length, width, colours, profile, veins=6, fold=.28):
        """A leaf that grows from `root` towards `angle` (0 = up). `profile` gives its half width along its length."""
        rng = self.rng
        t = np.linspace(0, 1, 14)
        half, bend = profile(t) * width / 2, rng.normal(0, .12) * length * t ** 2
        along, right = np.array([np.sin(angle), -np.cos(angle)]), np.array([np.cos(angle), np.sin(angle)])
        line = np.asarray(root) + np.outer(t * length, along) + np.outer(bend, right)
        outline = np.vstack([line + np.outer(half, right), (line - np.outer(half, right))[::-1]])
        colour = rgb(colours[rng.integers(len(colours))]) * rng.uniform(.75, 1.15)
        side = rng.choice((-1, 1))

        def shade(x, y):
            u, v = (x - root[0]) * along[0] + (y - root[1]) * along[1], (x - root[0]) * right[0] + (y - root[1]) * right[1]
            s = np.clip(u / length, 0, 1)
            across = (v - np.interp(s, t, bend)) / (width / 2)
            rib = np.exp(-(across / .07) ** 2)
            branch = np.abs(((s - np.abs(across) * .35) * veins) % 1 - .5) < .07
            return 1 + side * fold * np.sign(across) * .5 + .30 * rib + .10 * branch - .12 * s
        self.shape(outline, colour, 1, shade)

    def stalk(self, points, width, colour):
        points = np.asarray(points, float)
        run = np.gradient(points, axis=0)
        run /= np.linalg.norm(run, axis=1)[:, None] + 1e-9
        side = np.column_stack([-run[:, 1], run[:, 0]]) * (width * np.linspace(.5, .25, len(points)))[:, None]
        self.shape(np.vstack([points + side, (points - side)[::-1]]), colour, .5)

    def finished(self, tile, rough=.75, faded=0):
        """Shrinks the picture and lets colour bleed past the edges, so that small sizes show no dark rims. `faded` takes colour out."""
        shrink = lambda p: cv2.resize(p, (self.size, self.size), interpolation=cv2.INTER_AREA)
        cover, colour, height = shrink(self.opacity), shrink(self.colour), shrink(self.height)
        total, weight = colour.copy(), cover.copy()
        for radius in (2, 6, 20, 80):
            spread, near = blur(colour, radius), blur(cover, radius)
            missing = weight < .02
            total[missing] += (spread / np.maximum(near, 1e-6)[..., None] * (near > 1e-4)[..., None])[missing]
            weight[missing] = (near[missing] > 1e-4)
            if (weight > 0).all(): break
        solid = cover[..., None]
        s = Surface(self.size, tile, np.where(solid > .02, colour / np.maximum(solid, .02), total), rough)
        s.height, s.gloom = height * step(cover, .1, .6), .5
        s.tone(noise(self.size, 7, 40, .5), .04)
        s.fade(faded)
        return s, step(cover, .25, .75)


def _twig(sheet, area, colours, profile, leaves, length, width, spread, bark='#5d5140'):
    """A twig with its leaves, growing up from the middle of the lower edge of its area."""
    rng, (x0, y0, x1, y1) = sheet.rng, area
    wide, high = x1 - x0, y1 - y0
    t = np.linspace(0, 1, 12)
    sway = rng.normal(0, .05) * np.sin(t * 3)
    stem = np.column_stack([x0 + wide * (.5 + sway), y1 - high * (.01 + .80 * t)])
    twigs = [(stem, 0)]
    for k in range(5):
        at, side = rng.uniform(.15, .75), 1 if k % 2 else -1
        root = np.array([np.interp(at, t, stem[:, 0]), np.interp(at, t, stem[:, 1])])
        reach, lean = wide * rng.uniform(.22, .34) * (1.1 - .5 * at), side * rng.uniform(.6, 1.1)
        twigs.append((root + np.outer(t, [np.sin(lean) * reach, -np.cos(lean) * reach]), lean))
    for line, _ in twigs: sheet.stalk(line, wide * .012, bark)
    for dark in (True, False):                                  # a layer in the shade first
        for n in range(leaves):
            line, lean = twigs[rng.integers(len(twigs))]
            at = rng.uniform(.12, 1)
            root = np.array([np.interp(at, t, line[:, k]) for k in (0, 1)])
            angle = lean + rng.normal(0, spread)
            size = rng.uniform(.75, 1.15)
            tip = root + size * length * wide * np.array([np.sin(angle), -np.cos(angle)])
            if not (x0 + .012 < tip[0] < x1 - .012 and y0 + .012 < tip[1] < y1 - .004): continue
            sheet.leaf(root, angle, size * length * wide, size * width * wide, [rgb(c) * (.62 if dark else 1) for c in colours], profile)
    return sheet


def poplar_leaves(size=1024):
    sheet = Sheet(size, 601)
    heart = lambda t: np.sin(np.pi * np.clip(t, 0, 1) ** .55) ** .8 * (t < 1)
    for area in TWIGS: _twig(sheet, area, ('#6d7f3a', '#7f8f44', '#8f9a4c', '#617531', '#a09c54'), heart, 170, .092, .084, 1.1)
    return sheet.finished(1.0, faded=DULL)


def apple_leaves(size=1024):
    sheet = Sheet(size, 621)
    oval = lambda t: np.sin(np.pi * np.clip(t, 0, 1) ** .8) ** .75
    for area in TWIGS: _twig(sheet, area, ('#5d7433', '#6c813c', '#7c8c46', '#54692d', '#8d8f4a'), oval, 150, .120, .072, .95)
    return sheet.finished(1.0, .7, DULL)


def sunflower(size=1024):
    """Ripe, at the end of a dry summer: a head from the front with its last petals, a leaf, the green back of the head, and a strip of stem."""
    sheet = Sheet(size, 641)
    rng = sheet.rng
    petal = lambda t: np.sin(np.pi * np.clip(t, 0, 1) ** .7) ** .7
    x0, y0, x1, y1 = SUN_HEAD
    middle, reach = np.array([(x0 + x1) / 2, (y0 + y1) / 2]), (x1 - x0) / 2
    for ring, count, long in ((0, 14, .90), (1, 13, .82)):
        for k in range(count):
            a = (k + rng.uniform(-.3, .3) + ring * .5) / count * 2 * np.pi
            root = middle + reach * .42 * np.array([np.sin(a), -np.cos(a)])
            sheet.leaf(root, a + rng.normal(0, .10), reach * (long - .42) * rng.uniform(.85, 1), reach * .17,
                       [rgb(c) * (.72 + .14 * ring) for c in ('#a88a45', '#b5964c', '#97793a', '#8c7040')], petal, 3, .12)
    angles = np.linspace(0, 2 * np.pi, 40)[:-1]
    disc = lambda r: middle + reach * r * np.column_stack([np.cos(angles), np.sin(angles)])
    sheet.shape(disc(.50), '#4a3216', 1.6); sheet.shape(disc(.42), '#2f2012', 2)
    for k in range(900):                                        # the spirals of the seeds
        r, a = .47 * np.sqrt(k / 900), k * 2.39996
        spot = middle + reach * r * np.array([np.cos(a), np.sin(a)])
        ripe = ('#6b4a1e', '#a9792a', '#8a5f22')[k % 3] if r > .33 else ('#3a2816', '#4c361c', '#2c1f13')[k % 3]
        sheet.shape(spot + reach * .013 * np.column_stack([np.cos(angles[::5]), np.sin(angles[::5])]), ripe, 2.2)
    x0, y0, x1, y1 = SUN_LEAF
    broad = lambda t: np.sin(np.pi * np.clip(t, 0, 1) ** .52) ** .9 * (1 - .05 * np.sin(t * 60))
    sheet.stalk([((x0 + x1) / 2, y1 - .004), ((x0 + x1) / 2, y1 - .08)], .012, '#827b50')
    sheet.leaf(((x0 + x1) / 2, y1 - .06), 0, .41, .37, ('#6b6947',), broad, 9, .16)
    x0, y0, x1, y1 = SUN_BACK
    middle = np.array([(x0 + x1) / 2, (y0 + y1) / 2])
    for k in range(26):
        a = k / 26 * 2 * np.pi
        sheet.leaf(middle + reach * .4 * np.array([np.sin(a), -np.cos(a)]), a, reach * .5, reach * .17, [rgb('#93783c')], petal, 3, .1)
    for k in range(20):
        a = (k + .5) / 20 * 2 * np.pi
        sheet.leaf(middle + reach * .30 * np.array([np.sin(a), -np.cos(a)]), a, reach * .40, reach * .20, ('#706c44', '#625f3e'), petal, 3, .2)
    sheet.shape(disc(.42), '#857f50', 1.5)
    x0, y0, x1, y1 = SUN_STEM
    sheet.shape([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], '#7d7750', 1, lambda x, y: 1 - 1.1 * np.abs((x - x0) / (x1 - x0) - .45)
                + .12 * np.sin(x * 900))
    return sheet.finished(.7)


def _grass(sheet, area, count, colours, tall, width, seeds=0):
    """A tuft that spreads from the middle of the lower edge."""
    rng, (x0, y0, x1, y1) = sheet.rng, area
    wide, high = x1 - x0, y1 - y0
    t = np.linspace(0, 1, 10)
    for n in range(count):
        root, lean = .5 + rng.normal(0, .13), rng.normal(0, .20)
        reach = rng.uniform(*tall)
        droop = lean * 1.1 + np.sign(lean) * rng.uniform(0, .18)
        x = np.clip(root + lean * t * reach * .5 + droop * t ** 2.4 * reach * .5, .02, .98)
        y = 1 - .002 - reach * (t - .12 * t ** 3) * .97
        line = np.column_stack([x0 + x * wide, y0 + y * high])
        colour = rgb(colours[rng.integers(len(colours))]) * rng.uniform(.7, 1.12) * (.65 + .35 * n / count)
        sheet.stalk(line, width * wide, colour)
        if n >= count - seeds: _seed_head(sheet, line, wide, colour)


def _seed_head(sheet, line, wide, colour):
    """The brush at the end of a stalk of steppe grass."""
    tip, before = line[-1], line[-3]
    run = (tip - before) / np.linalg.norm(tip - before)
    for k in range(16):
        root = before + (tip - before) * k / 12
        side = (-1) ** k * sheet.rng.uniform(.2, .5)
        end = root + wide * .045 * np.array([run[0] - side * run[1], run[1] + side * run[0]])
        sheet.stalk([root, (root + end) / 2, end], wide * .012, colour * 1.15)


def _ear(sheet, line, wide, colour):
    """An ear of wheat: grains in two rows, each with its bristle."""
    tip, run = line[-1], line[-1] - line[-2]
    run = run / np.linalg.norm(run)
    turned = np.array([-run[1], run[0]])
    grain = lambda t: np.sin(np.pi * t) ** .7
    for k in range(11):
        for side in (-1, 1):
            root = tip + run * wide * (.012 * k - .02) + turned * side * wide * .006
            angle = np.arctan2(run[0], -run[1]) + side * .32
            end = root + wide * .15 * np.array([np.sin(angle * .7 + .3 * np.arctan2(run[0], -run[1])),
                                                -np.cos(angle * .7 + .3 * np.arctan2(run[0], -run[1]))])
            sheet.stalk([root, (root + end) / 2, end], wide * .0035, colour * 1.1)
            sheet.leaf(root, angle, wide * .036, wide * .020, [colour * 1.08], grain, 2, .3)


def grasses(size=1024):
    """A tuft of wheat with ears, and three tufts of steppe grass: dry, half green, and tall with seed heads."""
    sheet = Sheet(size, 661)
    rng, (x0, _, x1, y1) = sheet.rng, WHEAT
    wide, t = x1 - x0, np.linspace(0, 1, 9)
    for n in range(46):
        root, lean, reach = .5 + rng.uniform(-.38, .38), rng.normal(0, .10), rng.uniform(.58, .78)
        line = np.column_stack([x0 + wide * np.clip(root + lean * (t + t ** 3) * .5, .05, .95), y1 - .002 - reach * t * wide])
        colour = rgb(('#a8946a', '#b5a277', '#97835a', '#ab9a70')[rng.integers(4)]) * rng.uniform(.75, 1.08) * (.62 + .38 * n / 46)
        sheet.stalk(line, wide * .011, colour)
        if n % 3 == 0:
            at = line[rng.integers(2, 5)]
            sheet.stalk(np.column_stack([at[0] + rng.choice((-1, 1)) * wide * .13 * t, at[1] - wide * (.16 * t - .20 * t ** 2.5)]), wide * .016,
                        colour * .95)
        _ear(sheet, line, wide, colour)
    dry, green = ('#948a6a', '#a39a7a', '#837857', '#aba284'), ('#626b3e', '#6f7547', '#535c33', '#7f7c55')
    _grass(sheet, GRASSES[0], 90, dry, (.45, .97), .020)
    _grass(sheet, GRASSES[1], 90, green + dry[:2], (.35, .90), .024)
    _grass(sheet, GRASSES[2], 70, dry + green[:1], (.40, .97), .017, 22)
    surface, opacity = sheet.finished(.8, .85)
    return surface, opacity


def dull_grasses(size=1024):
    """Autumn grass, grey-green and thin: low, half dry, green, and tall with seed heads."""
    sheet = Sheet(size, 665)
    green, dry = ('#626d48', '#6c7650', '#57623f', '#757b57'), ('#857c5b', '#8f8464', '#766c4d')
    _grass(sheet, WHEAT, 170, green + dry[:1], (.25, .62), .010)
    _grass(sheet, GRASSES[0], 190, dry + green[:2], (.35, .85), .010)
    _grass(sheet, GRASSES[1], 200, green + dry[2:], (.30, .85), .011)
    _grass(sheet, GRASSES[2], 150, green + dry[2:], (.35, .97), .010, 34)
    surface, opacity = sheet.finished(.8, .9)
    return surface.brighten(1.2), opacity


# ── What grows on and against old walls ──

def _lobed(sheet, middle, angle, size, colour, lobes=5):
    """A vine leaf seen from its face: lobes with toothed edges, and a rib along each of them."""
    turn = np.linspace(-np.pi, np.pi, 66)
    reach = .60 + .26 * np.cos(turn * lobes) * (np.abs(turn) < 2.7) + .14 * np.cos(turn) + .035 * np.sign(np.sin(turn * 21))
    reach *= 1 - .75 * np.exp(-((np.abs(turn) - np.pi) / .22) ** 2)                 # the notch where the stalk joins
    reach *= sheet.rng.uniform(.92, 1.08, len(turn))
    squeeze = sheet.rng.uniform(.62, 1)                                             # seen a little from the side
    along, right = np.array([np.sin(angle), -np.cos(angle)]), np.array([np.cos(angle), np.sin(angle)])
    outline = middle + size / 2 * (np.outer(reach * np.cos(turn), along) + np.outer(reach * np.sin(turn) * squeeze, right))
    side = sheet.rng.choice((-1, 1))

    def shade(x, y):
        u = ((x - middle[0]) * along[0] + (y - middle[1]) * along[1]) / size * 2
        v = ((x - middle[0]) * right[0] + (y - middle[1]) * right[1]) / size * 2 / squeeze
        bearing = np.arctan2(v, u + .35)
        rib = np.exp(-(np.sin(bearing * lobes / 2) * np.hypot(u + .35, v) / .055) ** 2)
        return 1 + .26 * rib + side * .12 * np.sign(v) + .10 * u
    sheet.shape(outline, colour, 1, shade)


def vine_leaves(size=1024):
    """Wild vine, as it swallows sheds and houses: two sprays still green, one half turned, one thin with bare runners."""
    sheet = Sheet(size, 671)
    rng, t = sheet.rng, np.linspace(0, 1, 14)
    green, turning = ('#56673a', '#64753f', '#4b5a34', '#727d47'), ('#7d6a3c', '#8a4f36', '#6a733f', '#74402f', '#94803f')
    for (x0, y0, x1, y1), colours, leaves, large in zip(TWIGS, (green, green + turning[:1], green[:2] + turning, green + turning[:2]),
                                                       (58, 50, 52, 20), (.27, .25, .25, .22)):
        wide, runners = x1 - x0, []
        for k in range(4):
            lean = (k - 1.5) * .20 + rng.normal(0, .05)
            x = .5 + lean * t + .05 * np.sin(t * 7 + k)
            runners.append(np.column_stack([x0 + wide * np.clip(x, .05, .95), y1 - wide * (.01 + .92 * t * rng.uniform(.8, 1))]))
            sheet.stalk(runners[-1], wide * .013, '#5a4a38')
        for n in range(leaves):
            line, at, big = runners[n % 4], rng.uniform(.04, 1), large * wide * rng.uniform(.6, 1.1)
            spot = np.array([np.interp(at, t, line[:, i]) for i in (0, 1)]) + rng.normal(0, .07, 2) * wide
            spot = np.clip(spot, (x0 + big * .55, y0 + big * .55), (x1 - big * .55, y1 - big * .5))
            tone = .50 + .5 * n / leaves
            _lobed(sheet, spot, np.pi + rng.normal(0, .6), big, rgb(colours[rng.integers(len(colours))]) * tone * rng.uniform(.85, 1.12))
    return sheet.finished(1.0, .72, DULL)


def weeds(size=1024):
    """What comes up along a wall that nobody weeds: nettles, dry stalks, burdock, and suckers of ash and maple."""
    sheet = Sheet(size, 691)
    rng, t = sheet.rng, np.linspace(0, 1, 12)
    pointed, broad = (lambda s: np.sin(np.pi * np.clip(s, 0, 1) ** .6) ** .9), (lambda s: np.sin(np.pi * np.clip(s, 0, 1) ** .5) ** .75)
    greens = '#5c6b38', '#6b7840', '#4f5d32', '#7d8148'

    def stem(area, root, lean, tall, colour, thick=.012):
        x0, _, x1, y1 = area
        wide = x1 - x0
        x = np.clip(root + lean * t ** 1.5, .06, .94)
        line = np.column_stack([x0 + wide * x, y1 - .002 - wide * tall * t])
        sheet.stalk(line, wide * thick, colour)
        return line, wide

    for n in range(6):                                                              # nettles: narrow leaves in pairs, hanging, air between
        line, wide = stem(NETTLES, .14 + n * .144 + rng.normal(0, .02), rng.normal(0, .06), rng.uniform(.55, .95), '#66683f', .009)
        for k in range(11):
            at = .22 + .78 * k / 11
            root, long = np.array([np.interp(at, t, line[:, i]) for i in (0, 1)]), wide * .115 * (1.15 - .65 * at)
            for side in (-1, 1):
                sheet.leaf(root, side * rng.uniform(1.5, 2.4), long, long * .46, [rgb(c) * (.72 + .28 * n / 6) for c in greens], pointed, 7, .3)
    for n in range(8):                                                              # dock and wild carrot, dead since summer
        line, wide = stem(DRY_STALKS, rng.uniform(.25, .75), rng.normal(0, .12), rng.uniform(.55, .82), '#776a50', .009)
        for k in range(80 if n % 2 else 17):
            root = np.array([np.interp(.55 + .45 * k / 80, t, line[:, i]) for i in (0, 1)]) if n % 2 else line[-1]
            lean = rng.normal(0, .9) if n % 2 else (k - 8) * .115
            reach = wide * (rng.uniform(.015, .04) if n % 2 else .13)
            tip = root + reach * np.array([np.sin(lean), -np.cos(lean)])
            sheet.stalk([root, (root + tip) / 2, tip], wide * (.012 if n % 2 else .0045), ('#665240', '#79664c')[k % 2])
            if not n % 2: sheet.leaf(tip, lean, wide * .024, wide * .024, ('#857656', '#6d5f47'), pointed, 2, .2)
    x0, _, x1, y1 = BURDOCK                                                         # a dock leaf with a wavy edge, some of it eaten
    root = np.array([(x0 + x1) / 2, y1 - .012])
    wavy = lambda s: broad(s) * (1 + .05 * np.sin(np.clip(s, 0, 1) * 34))
    sheet.stalk([root, root - (0, .03), root - (0, .06)], .012, '#8b8a58')
    sheet.leaf(root - (0, .05), 0, .40, .27, ('#66753f',), wavy, 9, .16)
    for n in range(6):                                                              # suckers: thin twigs with feathered leaves
        line, wide = stem(SUCKERS, .5 + (n - 2.5) * .11, (n - 2.5) * .06, rng.uniform(.6, .92), '#5d5040', .013)
        for k in range(10):
            at, side = .25 + .75 * k / 10, 1 if k % 2 else -1
            root = np.array([np.interp(at, t, line[:, i]) for i in (0, 1)])
            lean = side * rng.uniform(.7, 1.3)
            end = root + wide * .15 * np.array([np.sin(lean), -np.cos(lean)])
            sheet.stalk([root, (root + end) / 2, end], wide * .006, '#6d6a44')
            for j in range(5):
                sheet.leaf(root + (end - root) * (j + 1) / 5, lean + (1 if j % 2 else -1) * .8 * (j < 4), wide * .075, wide * .034,
                           greens + ('#8d8446',), pointed, 4, .3)
    return sheet.finished(1.0, .8, DULL)


def leaf_litter(size=1024):
    """Dead leaves and bits of twig, to lie flat on the ground, on roofs and in gutters: two patches lying thick, two with a few leaves."""
    sheet = Sheet(size, 711)
    rng = sheet.rng
    oval, heart = (lambda s: np.sin(np.pi * np.clip(s, 0, 1) ** .8) ** .8), (lambda s: np.sin(np.pi * np.clip(s, 0, 1) ** .55) ** .8)
    colours = '#7b5d3a', '#8d7146', '#66492f', '#97804f', '#5a4331', '#7f6b44', '#6e6a3f'
    for area, count, spread in zip((*FALLEN, *SCATTERED), (420, 380, 70, 46), (.17, .19, .24, .25)):
        middle, wide = np.array([(area[0] + area[2]) / 2, (area[1] + area[3]) / 2]), area[2] - area[0]
        for n in range(count):
            spot = middle + np.clip(rng.normal(0, spread, 2), -.43, .43) * wide
            turn = rng.uniform(0, 6.3)
            if n % 11 == 0:
                run = wide * rng.uniform(.05, .10) * np.array([np.sin(turn), np.cos(turn)])
                sheet.stalk([np.clip(spot + run * k, area[:2], area[2:]) for k in (-.5, .1, .5)], wide * .007, '#4b3d30')
                continue
            long, dark = wide * rng.uniform(.045, .085), .6 + .4 * n / count
            sheet.leaf(spot, turn, long, long * rng.uniform(.5, .85), [rgb(c) * dark for c in colours], oval if n % 2 else heart, 5, .35)
    return sheet.finished(1.2, .9, DULL)
