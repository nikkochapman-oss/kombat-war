"""Pictures that are laid over walls and roofs, and those that hang on them. Each function returns a finished Surface, those
with holes or see-through parts with their opacity.

Stains and panes are see-through by degrees: their opacity is blended, not cut. The wall sheet of stains is wrapped from left to
right in its two upper quarters, so that a band of dirt can run along a whole house. `STAINS` says what lies where, as
(left, top, right, bottom) shares of the picture.
"""
import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from texkit import Surface, blur, cells, cracks, grid, noise, ramp, rgb, run_down, step

SPLASH, EAVES = (0, 0, 1, .25), (0, .25, 1, .5)
STAINS = {'drip': (0, .5, .25, 1), 'soot': (.25, .5, .5, 1), 'crack': (.5, .5, .75, 1), 'moss': (.75, .5, 1, 1)}
PAPERS = {'sign': (0, 0, .5, .125), 'plate': (0, .125, .125, .25), 'map': (.5, 0, 1, .375), 'board': (0, .25, .5, .5), 'icon': (.125, .125, .25, .25),
          'notices': (.25, .125, .5, .25), 'drawings': (.5, .375, 1, .5), 'carpet': (0, .5, .5, .75), 'carpet_blue': (0, .75, .5, 1),
          'carpet_flowers': (.5, .75, 1, 1), 'runner': (.5, .625, 1, .75), 'mines': (.5, .5, .75, .625),
          'calendar': (.75, .5, .875, .625)}
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'


def _window(size, area):
    """The part of a picture that an area of a sheet covers, with shares across and down it."""
    x0, y0, x1, y1 = (round(v * size) for v in area)
    down, across = np.mgrid[0:y1 - y0, 0:x1 - x0].astype(np.float32)
    return np.s_[y0:y1, x0:x1], (across + .5) / (x1 - x0), (down + .5) / (y1 - y0)


def _faded(across, down, side=.14, foot=.10): return step(np.minimum(across, 1 - across), 0, side) * step(np.minimum(down, 1 - down), 0, foot)


def stains(size=2048):
    """Splashed earth, dirt that runs down from the eaves, single drips, soot, cracks and moss."""
    s, cover = Surface(size, 4.0, '#5e564a', .97), np.zeros((size, size), np.float32)

    def put(area, colour, share):
        here = _window(size, area)[0]
        s.colour[here], cover[here] = (colour if isinstance(colour, np.ndarray) else rgb(colour)), np.clip(share, 0, 1)

    part, across, down = _window(size, SPLASH)
    wave, fine = noise(size, 801, 7, .7)[part], noise(size, 802, 90, .4)[part]
    reach = down * 2.3 - .95 + .34 * wave + .16 * fine
    put(SPLASH, ramp(down + .15 * wave, (0, '#6d6252'), (.6, '#544836'), (1, '#40382a')), step(reach, -.1, 1.15) * .86)
    green = step(noise(size, 803, 9, .6)[part] + down * 1.2 + .4 * fine, 1.2, 2.4)
    s.colour[part] += (rgb('#4c5136') - s.colour[part]) * (green * .8)[..., None]

    part, across, down = _window(size, EAVES)
    starts = step(noise(size, 811, 60, .5, (1, .5)), .5, 2.4) + .55 * step(noise(size, 812, 14, .7), .1, 2)
    streaks = blur(run_down(np.roll(starts, part[0].start - size // 6, 0) * (np.arange(size)[:, None] < size * .32), .42, 4.0), 1.3)[part]
    put(EAVES, ramp(noise(size, 813, 40, .5)[part], (-2, '#40392f'), (2, '#5f5749')),
        streaks * step(1 - down, 0, .75) * .72 + .30 * step(.22 - down, 0, .22))

    part, across, down = _window(size, STAINS['drip'])
    strands = sum(h * np.exp(-((across - x - .015 * np.sin(down * 9 + x * 40)) / w) ** 2) * step(long - down, 0, .5)
                  for x, w, h, long in ((.30, .030, .8, .7), (.42, .05, .9, 1.0), (.55, .028, .8, .85), (.64, .04, .6, .6), (.74, .02, .6, .75)))
    put(STAINS['drip'], ramp(noise(size, 821, 50, .5)[part] + 1.4 * (1 - down), (-1, '#4d463a'), (1, '#5c4a36'), (3, '#6d4a30')),
        strands * _faded(across, down, .2, .02) * .85)

    part, across, down = _window(size, STAINS['soot'])
    tongue = np.exp(-((across - .5 - .06 * np.sin(down * 7)) / (.13 + .17 * down)) ** 2) * step(down, 0, .75) + .22 * noise(size, 831, 9, .6)[part]
    put(STAINS['soot'], ramp(noise(size, 832, 40, .5)[part], (-2, '#171412'), (2, '#2f2a25')),
        step(tongue, .12, .85) * _faded(across, down, .12, .02) * .94)

    part, across, down = _window(size, STAINS['crack'])
    net = cracks(size, 841, 150, 3.2, 1.6)[part] * step(.42 - np.hypot((across - .5) * .85, (down - .5) * .55), 0, .10)
    line = sum(np.interp(down, np.linspace(0, 1, n), np.random.default_rng(84 + n).uniform(-1, 1, n)) / n ** .85 for n in (5, 11, 26, 60, 140))
    fork = np.abs(across - .5 - .42 * line) * size * .25
    put(STAINS['crack'], '#2e2820', np.maximum(np.maximum(net * .8, np.clip(1.25 - fork / 3.4, 0, 1)), .30 * np.clip(1 - fork / 24, 0, 1))
        * _faded(across, down, .05, .08))

    part, across, down = _window(size, STAINS['moss'])
    blot = 1.25 - 2.9 * np.hypot((across - .5), (down - .5) * .9) + .30 * noise(size, 851, 14, .5)[part] + .22 * noise(size, 852, 90, .3)[part]
    put(STAINS['moss'], ramp(noise(size, 853, 70, .4)[part], (-2, '#3b3d2b'), (0, '#53553a'), (2, '#6f6d4b')), step(blot, .10, .8) * .80)
    s.height[part] += step(blot, .2, .9) * .006
    s.gloom = .4
    return s, cover


def pane(size=512):
    """Window glass that lets the room behind show: thin dust in the middle, thick in the corners."""
    s = Surface(size, 1.0, ramp(noise(size, 871, 3, .8), (-2, '#1c2326'), (2, '#3a4346')), .08)
    dust = step(noise(size, 872, 4, .6), .1, 2.2)
    s.lay(dust * .45, '#6f6e67', rough=.45)
    s.lay(run_down(step(noise(size, 873, 60, .4), 2.1, 2.6), .2, 1.0) * .4, '#a09b8d', rough=.5)
    return s, np.clip(.52 + .22 * dust, 0, 1)


def netting(size=1024):
    """Camouflage net: strips of dull cloth knotted into a mesh, with holes that show what is behind."""
    s, cover = Surface(size, 2.4, '#5d5f42', .95), np.zeros((size, size), np.float32)
    away, tone = cells(size, 881, 700)
    x, y = grid(size, 26, 26)
    cord = np.minimum(np.abs((x + y) % 1 - .5), np.abs((x - y) % 1 - .5))
    cloth = step(noise(size, 882, 24, .5) + 1.1 * (tone - .5) + np.minimum(away, 10) * .05, -.45, -.15)
    s.colour = ramp(tone, (0, '#454c38'), (.35, '#676d50'), (.6, '#857d5f'), (.8, '#5f553e'), (1, '#757c5e'))
    s.tone(noise(size, 883, 80, .4), .12)
    s.height += cloth * .006 + noise(size, 884, 40, .5) * .002
    cover = np.maximum(cloth, step(cord, .07, .035))
    return s, cover


def mosaic(size=1024):
    """The wall picture at the school door, laid from broken tiles in the seventies: a sun, two cranes over wheat, a river."""
    s = Surface(size, 2.4, '#8f897c', .55)
    away, tone = cells(size, 891, 6200)
    x, y = grid(size, 1, 1)
    angle, far = np.arctan2(y - .36, x - .5), np.hypot(x - .5, y - .36)
    colour = ramp(y + .05 * np.sin(x * 9), (0, '#5f8496'), (.45, '#a9bdb9'), (.62, '#c9c1a0'))
    rays = (np.sin(angle * 14) > .1) & (far > .19) & (far < .33 + .05 * np.sin(angle * 5))
    picture = Image.new('L', (size, size), 0)
    pen = ImageDraw.Draw(picture)
    for cx, cy, k, flip in ((.27, .34, .24, 1), (.75, .25, .20, -1)):              # a crane: long neck, two wings, legs behind
        bird = [(-1.1, -.10), (-.42, .02), (-.15, -.62), (.12, -.66), (.06, -.04), (.42, .06),
                 (.98, .16), (.42, .16), (.10, .16), (-.02, .55), (-.22, .50), (-.25, .12), (-.5, .08)]
        pen.polygon([((cx + flip * a * k) * size, (cy + b * k) * size) for a, b in bird], fill=255)
    birds = np.array(picture) > 0
    ears = (y > .66 + .05 * np.sin(x * 40)) & (np.abs((x * 17) % 1 - .5) < .30 - .25 * np.abs(((y * 9) % 1) - .5))
    river = (y > .60) & (y < .70 + .02 * np.sin(x * 14))
    for where, tint in ((river, '#446a80'), (far < .17, '#c48a34'), (rays, '#bd6d3a'), (y > .69, '#8d7a3c'), (ears, '#d0ab54'), (birds, '#e3dfd2')):
        colour[where] = rgb(tint)
    pieces = colour * (.72 + .5 * tone[..., None])
    lost = step(noise(size, 893, 4, .6) + .5 * (tone - .5), 1.35, 1.40)
    s.lay(step(away, 1.0, 2.0) * (1 - lost), pieces, height=.004, rough=.32)
    s.tone(noise(size, 894, 5, .7), .08)
    return s


def papers(size=1024):
    """Signs, a school map, a blackboard, a notice board, children's drawings, a wall carpet, an icon, and a minefield plate."""
    big = size * 2
    picture = Image.new('RGB', (big, big), '#b9b2a2')
    pen = ImageDraw.Draw(picture)
    rng = np.random.default_rng(90)

    def box(name): return [round(v * big) for v in PAPERS[name]]

    def text(name, words, colour, size_, at=(.5, .5), anchor='mm'):
        x0, y0, x1, y1 = box(name)
        pen.multiline_text((x0 + (x1 - x0) * at[0], y0 + (y1 - y0) * at[1]), words, colour,
                           ImageFont.truetype(FONT, size_), anchor, align='center', spacing=10)

    pen.rectangle(box('sign'), '#35506b')
    x0, y0, x1, y1 = box('sign')
    pen.rectangle((x0 + 12, y0 + 12, x1 - 12, y1 - 12), outline='#cfc9b4', width=5)
    text('sign', 'ЗАГАЛЬНООСВІТНЯ\nШКОЛА', '#e2ddcb', 74)
    pen.rectangle(box('plate'), '#dcd8cb'); text('plate', '14', '#2e4a72', 150)
    pen.rectangle(box('mines'), '#a83a2c'); text('mines', 'МІНИ', '#eee8da', 130)
    pen.rectangle(box('calendar'), '#d9d2bf'); x0, y0, x1, y1 = box('calendar')
    pen.rectangle((x0, y0, x1, y0 + 90), '#6b8a5c')
    for k in range(35): pen.rectangle((x0 + 20 + k % 7 * 32, y0 + 110 + k // 7 * 28, x0 + 40 + k % 7 * 32, y0 + 124 + k // 7 * 28), '#7a7468')
    _school_map(pen, box('map'), rng)
    pen.rectangle(box('board'), '#2f4238')
    text('board', 'Двадцять четверте\nлютого', '#c9d0c4', 62, (.40, .30))
    text('board', '3x + 7 = 28', '#b9c2b6', 54, (.72, .74))
    pen.rectangle(box('icon'), '#8d6a2c'); x0, y0, x1, y1 = box('icon')
    pen.rectangle((x0 + 26, y0 + 26, x1 - 26, y1 - 26), '#b98f3f')
    pen.ellipse((x0 + 70, y0 + 40, x1 - 70, y0 + 160), '#d8b45c'); pen.ellipse((x0 + 98, y0 + 62, x1 - 98, y0 + 142), '#9a6b46')
    pen.polygon([(x0 + 50, y1 - 26), (x0 + 95, y0 + 135), (x1 - 95, y0 + 135), (x1 - 50, y1 - 26)], '#5b2d2a')
    for name, across, down, papers_ in (('notices', 6, 2, ('#e2ddd0', '#d9d2ae', '#cfd8d4')), ('drawings', 7, 2, ('#e6e2d6', '#dfe3e0', '#ece0c8'))):
        pen.rectangle(box(name), '#7d5f43' if name == 'notices' else '#9fae97')
        x0, y0, x1, y1 = box(name)
        for k in range(across * down):
            w, h = (x1 - x0) / across, (y1 - y0) / down
            a, b = x0 + (k % across + rng.uniform(.06, .16)) * w, y0 + (k // across + rng.uniform(.06, .16)) * h
            pen.rectangle((a, b, a + w * .78, b + h * .78), papers_[rng.integers(3)])
            _scribble(pen, rng, a, b, w * .78, h * .78, name == 'drawings')
    _wall_carpet(pen, box('carpet'), ('#5b231f', '#b39a6b', '#3b2320', '#6f2a25'), ('#b39a6b', '#2f3a40', '#8d4a38', '#c3b088', '#5b231f'))
    _wall_carpet(pen, box('carpet_blue'), ('#2b3440', '#a59c84', '#39454f', '#3f5262'), ('#8f8a76', '#5a3b36', '#6f8290', '#b5ab90', '#2b3440'), 4)
    _flowered_carpet(pen, box('carpet_flowers'), rng)
    _runner(pen, box('runner'), rng)
    colour = cv2.resize(np.asarray(picture, np.float32) / 255, (size, size), interpolation=cv2.INTER_AREA)
    s = Surface(size, 2.0, '#ffffff', .8)
    s.colour[:] = colour
    s.brighten(.92, (1, .985, .95))
    s.tone(noise(size, 901, 5, .7), .05); s.tone(noise(size, 902, 120, .4), .03)
    s.lay(step(noise(size, 903, 6, .6), 1.3, 2.6) * .35, '#8a7c62')
    return s


def _school_map(pen, area, rng):
    """A physical map of no country in particular: plains, hills, a river that splits, a sea."""
    x0, y0, x1, y1 = area
    w, h = x1 - x0, y1 - y0
    pen.rectangle(area, '#d8d3c2')
    pen.rectangle((x0 + 24, y0 + 24, x1 - 24, y1 - 24), '#8fb0b8')
    coast = [(x0 + w * (.06 + .88 * t), y0 + h * (.74 + .10 * np.sin(t * 9) + .04 * np.sin(t * 31))) for t in np.linspace(0, 1, 40)]
    pen.polygon([(x0 + w * .06, y0 + h * .07), (x0 + w * .94, y0 + h * .07), *coast[::-1]], '#a9b98a')
    for _ in range(26):
        a, b, r = x0 + w * rng.uniform(.12, .85), y0 + h * rng.uniform(.12, .58), h * rng.uniform(.02, .10)
        pen.ellipse((a - r * 1.7, b - r, a + r * 1.7, b + r), ('#c4b684', '#b89d6c', '#9db07f')[rng.integers(3)])
    for start in (.3, .55, .7):
        pen.line([(x0 + w * (start + (.52 - start) * t + .02 * np.sin(t * 13)), y0 + h * (.12 + .66 * t))
                 for t in np.linspace(0, 1, 20)], '#54829a', 6)


def _scribble(pen, rng, x, y, w, h, coloured):
    """Lines of writing, or a house with a sun as children draw it."""
    if not coloured:
        for k in range(5): pen.line((x + w * .12, y + h * (.2 + k * .15), x + w * rng.uniform(.5, .88), y + h * (.2 + k * .15)), '#5d5a55', 3)
        return
    pen.rectangle((x, y + h * .72, x + w, y + h), '#7f9a55')
    a = x + w * rng.uniform(.15, .45)
    pen.rectangle((a, y + h * .42, a + w * .36, y + h * .78), ('#b0574a', '#c79a4b', '#6f8fae')[rng.integers(3)])
    pen.polygon([(a - w * .06, y + h * .44), (a + w * .18, y + h * .20), (a + w * .42, y + h * .44)], '#6b4a3a')
    pen.ellipse((x + w * .74, y + h * .08, x + w * .92, y + h * .28), '#d9ab3c')


def _wall_carpet(pen, area, frame, medallion, corners=8):
    """The carpet above every village bed: a border in the colours of `frame`, and three medallions with so many `corners`."""
    x0, y0, x1, y1 = area
    w, h = x1 - x0, y1 - y0
    for k, colour in enumerate(frame): pen.rectangle((x0 + k * 22, y0 + k * 22, x1 - k * 22, y1 - k * 22), colour)
    for i in range(28):
        for y in (y0 + 33, y1 - 33): pen.regular_polygon((x0 + (i + .5) * w / 28, y, 13), 4, 0, medallion[2])
    for cx, r in ((.5, .30), (.22, .18), (.78, .18)):
        for share, colour in zip((1, .86, .62, .40, .2), medallion):
            pen.regular_polygon((x0 + w * cx, y0 + h * .5, h * r * share), corners, 180 / corners, colour)
        for k in range(12):
            a = k * np.pi / 6
            x, y = x0 + w * cx + np.cos(a) * h * r * .74, y0 + h * .5 + np.sin(a) * h * r * .74
            pen.ellipse((x - 10, y - 10, x + 10, y + 10), medallion[3])


def _flowered_carpet(pen, area, rng):
    """Faded roses on brown, thrown over a sofa or laid under a table."""
    x0, y0, x1, y1 = area
    for inset, colour in ((0, '#4c4136'), (30, '#8a7a5e'), (44, '#5d5143')): pen.rectangle((x0 + inset, y0 + inset, x1 - inset, y1 - inset), colour)
    for i in range(9):
        for j in range(4):
            x, y = x0 + 105 + i * (x1 - x0 - 210) / 8, y0 + 95 + j * (y1 - y0 - 190) / 3 + (24 if i % 2 else -12)
            for k in range(5):
                a = k * 1.257 + rng.uniform(0, 1)
                pen.ellipse([v + d for d in (-17, 17) for v in (x + 19 * np.cos(a), y + 19 * np.sin(a))], ('#8f6358', '#a07a6a')[(i + j) % 2])
            pen.ellipse((x - 10, y - 10, x + 10, y + 10), '#b99f72')
            for side in (-1, 1): pen.ellipse((x + side * 44 - 15, y + 12, x + side * 44 + 15, y + 26), '#6b7355')


def _runner(pen, area, rng):
    """A runner woven from rags, in stripes that never come twice."""
    x0, y0, x1, y1 = area
    x, colours = x0, ('#77695a', '#5b6470', '#8d8068', '#6d4b43', '#9a917c', '#55593f', '#463d36')
    while x < x1:
        wide = rng.uniform(8, 46)
        pen.rectangle((x, y0, min(x + wide, x1), y1), colours[rng.integers(len(colours))])
        x += wide
