"""Leaf cards and crops: pictures with holes. Each function returns (Surface, opacity), both square.

Leaves are drawn one by one at three times the final size, back to front, so that lower ones lie in shade.
What each part of a sheet holds is written beside it as (left, top, right, bottom) shares of the picture; the plants
in plants.py cut their cards out along these lines.
"""
import cv2
import numpy as np

from texkit import Surface, blur, noise, rgb, step

OVER = 3                        # drawn this much larger, then shrunk

# where to find what on the sheets
TWIGS = (0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1)
SUN_HEAD, SUN_LEAF, SUN_BACK, SUN_STEM = (0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.75, .5, .85, 1)
WHEAT, GRASSES = (0, 0, .5, .5), ((.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1))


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

    def finished(self, tile, rough=.75):
        """Shrinks the picture and lets colour bleed past the edges, so that small sizes show no dark rims."""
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
    return sheet.finished(1.0)


def apple_leaves(size=1024):
    sheet = Sheet(size, 621)
    oval = lambda t: np.sin(np.pi * np.clip(t, 0, 1) ** .8) ** .75
    for area in TWIGS: _twig(sheet, area, ('#5d7433', '#6c813c', '#7c8c46', '#54692d', '#8d8f4a'), oval, 150, .120, .072, .95)
    return sheet.finished(1.0, .7)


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
