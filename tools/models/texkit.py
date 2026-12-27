"""Tools for making seamless photographic textures out of nothing but numbers.

Every picture here is a square whose edges meet, so whatever is built from these pieces tiles by itself: noise is made of
whole waves, blurs and warps wrap round, and splats that leave on one side come back on the other.
Colours are the values a screen shows (sRGB), 0 to 1. Heights are in metres.
"""
import ctypes
import subprocess
from functools import lru_cache
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).parent
WORK = HERE.parent.parent / 'build' / 'models'            # not kept in the repository
FLOATS = np.ctypeslib.ndpointer(np.float32, flags='C')


@lru_cache(None)
def _fast():
    """The compiled half of this kit, built again whenever its source has changed."""
    source, library = HERE / 'splat.c', WORK / 'splat.so'
    if not library.exists() or library.stat().st_mtime < source.stat().st_mtime:
        WORK.mkdir(parents=True, exist_ok=True)
        subprocess.run(['gcc', '-O3', '-ffast-math', '-shared', '-fPIC', str(source), '-o', str(library), '-lm'], check=True)
    c, integer, real = ctypes.CDLL(str(library)), ctypes.c_int, ctypes.c_float
    c.blades.argtypes = FLOATS, FLOATS, integer, integer, FLOATS, real, real
    c.stones.argtypes = FLOATS, FLOATS, FLOATS, integer, integer, FLOATS, real
    c.openness.argtypes = FLOATS, FLOATS, integer, real
    c.run_down.argtypes = FLOATS, integer, real
    return c


# ── Fields: one number per pixel ──

def noise(size, seed, waves, rough=1.0, stretch=(1, 1), top=None):
    """Fractal noise around 0 with spread 1. `waves` is how many of the largest blots fit across the picture, `rough` how
    much of the detail survives at small sizes (0.5 grainy, 2 smooth), `stretch` pulls blots out along x and y,
    `top` leaves out everything finer than that many waves."""
    rng = np.random.default_rng(seed)
    x = np.arange(size // 2 + 1, dtype=np.float32) * stretch[0]
    y = (np.fft.fftfreq(size, 1 / size).astype(np.float32) * stretch[1])[:, None]
    far = np.sqrt(x * x + y * y)
    strength = np.maximum(far, waves) ** -(1 + rough) * np.clip(far / waves, 0, 1) ** 2
    if top: strength *= np.exp(-(far / top) ** 2)
    phase = rng.standard_normal((size, size // 2 + 1, 2), dtype=np.float32)
    field = np.fft.irfft2((phase[..., 0] + 1j * phase[..., 1]) * strength, s=(size, size)).astype(np.float32)
    return (field - field.mean()) / field.std()


def step(field, low, high):
    """0 below `low`, 1 above `high`, smooth between. With low above high it falls instead."""
    t = np.clip((field - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def _padded(field, pad, work):
    """Does `work` on the picture with a border copied from its other side."""
    done = work(cv2.copyMakeBorder(field, pad, pad, pad, pad, cv2.BORDER_WRAP))
    return done[pad:-pad, pad:-pad].copy()


def blur(field, radius):
    pad = min(field.shape[0], int(radius * 3) + 2)
    return _padded(field, pad, lambda wide: cv2.GaussianBlur(wide, (0, 0), radius))


def warp(field, dx, dy):
    """Moves every pixel's source by (dx, dy) pixels."""
    size = field.shape[0]
    y, x = np.mgrid[0:size, 0:size].astype(np.float32)
    return cv2.remap(field, (x + dx) % size, (y + dy) % size, cv2.INTER_LINEAR, borderMode=cv2.BORDER_WRAP)


def cells(size, seed, count):
    """Cuts the picture into `count` patches. Returns the distance to the nearest border in pixels, and a random number for each patch."""
    rng = np.random.default_rng(seed)
    spots = np.full((size, size), 255, np.uint8)
    spots[rng.integers(0, size, count), rng.integers(0, size, count)] = 0
    pad = size // 3
    wide = cv2.copyMakeBorder(spots, pad, pad, pad, pad, cv2.BORDER_WRAP)
    _, label = cv2.distanceTransformWithLabels(wide, cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    border = (cv2.dilate(label.astype(np.float32), np.ones((3, 3))) != label).astype(np.uint8)
    away = cv2.distanceTransform(1 - border, cv2.DIST_L2, 5)
    ys, xs = np.nonzero(wide == 0)                             # a patch cut by the edge has two labels: number it by its place instead
    place = np.zeros(label.max() + 1, np.int64)
    place[label[ys, xs]] = ((ys - pad) % size) * size + (xs - pad) % size
    shade = rng.random(size * size, dtype=np.float32)[place[label]]
    return away[pad:-pad, pad:-pad].copy(), shade[pad:-pad, pad:-pad].copy()


def cracks(size, seed, count, width, wander=1.0):
    """A net of cracks, 1 in the middle of a crack and 0 a `width` in pixels away, broken off here and there."""
    away, _ = cells(size, seed, count)
    pull = size / count ** .5 * .16 * wander
    away = warp(away, noise(size, seed + 1, 9, .9) * pull, noise(size, seed + 2, 9, .9) * pull)
    broken = step(noise(size, seed + 3, 3, .8), -.3, .5)
    return np.clip(1 - away / width, 0, 1) * broken


def run_down(field, metres_fade, tile):
    """Lets marks run down the picture, fading to a third over `metres_fade`."""
    done = np.ascontiguousarray(field, np.float32).copy()
    _fast().run_down(done, done.shape[0], float(np.exp(-tile / (metres_fade * done.shape[0]))))
    return done


def specks(size, seed, count, small, large):
    """Scattered round dots, 1 inside. Sizes in pixels."""
    rng, picture = np.random.default_rng(seed), np.zeros((size, size), np.float32)
    for x, y, r in zip(rng.integers(0, size, count), rng.integers(0, size, count), small + (large - small) * rng.random(count) ** 3):
        for ox in (-size, 0, size):
            for oy in (-size, 0, size):
                if -r - 2 < x + ox < size + r + 2 and -r - 2 < y + oy < size + r + 2:
                    cv2.circle(picture, (int((x + ox) * 8), int((y + oy) * 8)), int(r * 8), 1.0, -1, cv2.LINE_AA, 3)
    return picture


def grid(size, across, down):
    """Which column and row each pixel is in, and where in that field: whole numbers and shares."""
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) + .5
    return x / size * across, y / size * down


# ── Colours ──

def rgb(code):
    """'#c8b89a' as three numbers. Three numbers stay as they are."""
    if not isinstance(code, str): return code
    return np.array([int(code[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255


def ramp(field, *stops):
    """Colours along a line: (value, '#colour') pairs, blended between."""
    at = [s[0] for s in stops]
    lines = np.stack([rgb(s[1]) for s in stops])
    return np.stack([np.interp(field, at, lines[:, k]).astype(np.float32) for k in range(3)], -1)


class Surface:
    """A material in the making: colour, height, roughness, metal, and where paint may be tinted."""

    def __init__(self, size, tile, colour, rough=.9):
        self.size, self.tile = size, tile                      # pixels, and metres that one picture covers
        self.colour = np.empty((size, size, 3), np.float32)
        self.colour[:] = rgb(colour)
        self.height, self.rough, self.metal = (np.full((size, size), v, np.float32) for v in (0, rough, 0))
        self.tint = None                                       # 1 where the tint of a material slot applies
        self.gloom = 1.0                                       # share of the hollows' shadow that goes into the colour
        # share of the height that light and shadow see: less for loose grass, which lets light through
        self.relief = 1.0
        self.bed = None                                        # height of the ground that blades grow from

    def pixels(self, metres): return metres * self.size / self.tile

    def lay(self, mask, colour=None, height=None, rough=None, metal=None, tint=None):
        """Covers the masked part with something else. `height` is added there, the rest replaces."""
        if colour is not None:
            m = mask[..., None]
            self.colour += (rgb(colour) - self.colour) * m
        if height is not None: self.height += height * mask
        for name, value in (('rough', rough), ('metal', metal), ('tint', tint)):
            if value is None: continue
            if name == 'tint' and self.tint is None: self.tint = np.zeros((self.size, self.size), np.float32)
            old = getattr(self, name)
            old += (value - old) * mask
        return self

    def tone(self, field, amount, tilt=(1, 1, 1)):
        """Makes the colour lighter where the field is high, darker where it is low. `tilt` weighs red, green and blue."""
        self.colour *= np.clip(1 + field[..., None] * amount * np.array(tilt, np.float32), 0, 3)
        return self

    def brighten(self, times, tilt=(1, 1, 1)):
        self.colour *= times * np.array(tilt, np.float32)
        return self

    def fade(self, share):
        """Takes that share of the colour out and leaves the light and dark."""
        grey = self.colour @ np.array((.30, .59, .11), np.float32)
        self.colour += (grey[..., None] - self.colour) * share
        return self

    def scatter(self, kind, shapes, **more):
        """Drops blades or stones on the surface. The highest wins. Numbers per shape as in splat.c, but heights in metres."""
        shapes = np.ascontiguousarray(shapes, np.float32)
        height = np.ascontiguousarray(self.height * self.size / self.tile, np.float32)
        colour = np.ascontiguousarray(self.colour)
        lift = [6, 7] if kind == 'blades' else [5]
        shapes[:, lift] *= self.size / self.tile
        if kind == 'blades': _fast().blades(height, colour, self.size, len(shapes), shapes, more.get('taper', 1), more.get('round', .3))
        else: _fast().stones(height, colour, height.copy(), self.size, len(shapes), shapes, more.get('rough', .12))
        self.height, self.colour = height * self.tile / self.size, colour
        return self

    def half(self):
        """The same surface with half as many pixels: smooths what the splats left jagged."""
        small = Surface(self.size // 2, self.tile, '#000000')
        for name in ('colour', 'height', 'rough', 'metal', 'tint'):
            value = getattr(self, name)
            if value is not None: setattr(small, name, cv2.resize(value, None, fx=.5, fy=.5, interpolation=cv2.INTER_AREA))
        small.gloom, small.relief = self.gloom, self.relief
        return small

    # the pictures that go into the engine

    def open_sky(self, reach=.12):
        height, open_ = np.ascontiguousarray(self.height * self.relief * self.size / self.tile, np.float32), np.empty((self.size, self.size),
                np.float32)
        _fast().openness(height, open_, self.size, self.pixels(reach))
        return open_

    def normal(self):
        """DirectX convention: red to the right, green down."""
        h = self.height * self.relief * self.size / self.tile
        wide = cv2.copyMakeBorder(h, 1, 1, 1, 1, cv2.BORDER_WRAP)
        dx = (wide[1:-1, 2:] - wide[1:-1, :-2]) / 2
        dy = (wide[2:, 1:-1] - wide[:-2, 1:-1]) / 2
        up = 1 / np.sqrt(1 + dx * dx + dy * dy)
        return np.stack([-dx * up, -dy * up, up], -1) * .5 + .5

    def finished(self):
        """(colour, normal, occlusion-roughness-metal) as 8-bit pictures."""
        sky = self.open_sky()
        shadow = 1 - .55 * self.gloom * (1 - sky)
        colour = self.colour * shadow[..., None]
        orm = np.stack([sky ** .8, self.rough, self.metal], -1)
        return tuple((np.clip(p, 0, 1) * 255 + .5).astype(np.uint8) for p in (colour, self.normal(), orm))
