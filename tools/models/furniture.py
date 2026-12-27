"""What stands in the rooms of a village: a home, a school, and what soldiers have carried in.

Each piece is drawn at a place with its back against y = 0 and its front towards -y, x running along the wall, standing on z = 0.
"""
import math

import numpy as np

from marks import PAPERS
from materials import tile_of
from mesh import move, spin
from props import bag
from walls import loose


def _legs(wide, deep, tall, thick=.05, inset=.04):
    return [((k * (wide / 2 - inset), -deep / 2 + s * (deep / 2 - inset), tall / 2), (thick, thick, tall)) for k in (-1, 1) for s in (-1, 1)]


def _cloth(m, slot, at, wide, deep, z, drop=.0, crease=.02):
    """A cover laid over something, with creases, hanging `drop` over its edges."""
    u, v = np.meshgrid(np.linspace(-1, 1, 11), np.linspace(-1, 1, 9))
    edge = np.maximum(np.abs(u), np.abs(v)) > .9
    lift = z + crease * (np.sin(u * 5 + v * 3) * np.sin(v * 6) + m.rng.uniform(0, .6, u.shape)) - drop * edge * (1 + .2 * np.sin(u * 14 + v * 11))
    points = np.stack([u * wide / 2, -deep / 2 + v * deep / 2, lift], -1)
    m.grid(slot, points, points[..., :2] * (1, -1) / tile_of(slot), at)


# ── A home ──

def table(m, at, wide=1.3, deep=.8, tall=.75, cloth='Cloth_White', slot='WoodBrown'):
    m.boxes(slot, _legs(wide, deep, tall, .07) + [((0, -deep / 2, tall - .02), (wide, deep, .04)),
            ((0, -deep / 2, tall - .09), (wide - .1, deep - .1, .09))], at, grain=True)
    if cloth: _cloth(m, cloth, at, wide + .16, deep + .16, tall + .012, .16, .006)


def chair(m, at, slot='WoodBrown'):
    m.boxes(slot, _legs(.42, .42, .45, .04) + [((0, -.21, .46), (.44, .44, .04))]
            + [((k * .18, -.03, .70), (.04, .04, .50)) for k in (-1, 1)] + [((0, -.03, z), (.36, .025, .08)) for z in (.70, .88)], at, grain=True)


def stool(m, at): m.boxes('Wood_White', _legs(.34, .34, .44, .04) + [((0, -.17, .45), (.36, .36, .03))], at, grain=True)


def bed(m, at, long=1.95, wide=.95, cover='Cloth_Red', messy=False):
    """An iron bedstead, a mattress, a blanket and two square pillows. It stands along the wall."""
    posts = [((k * long / 2, -wide / 2 + s * (wide / 2 - .02), tall / 2), (.035, .035, tall)) for k, tall in ((-1, .90), (1, .76)) for s in (-1, 1)]
    m.boxes('Metal_Grey', posts + [((k * long / 2, -wide / 2, z), (.03, wide, .03)) for k in (-1, 1) for z in (.35, .74)]
            + [((0, -wide / 2, .34), (long, wide - .04, .05))], at)
    m.box('Cloth_White', (0, -wide / 2, .43), (long - .06, wide - .06, .15), at)
    _cloth(m, cover, at @ move(.22), long - .5, wide + .04, .53, .17, .045 if messy else .014)
    for k in range(1 if messy else 2):
        _pillow(m, at @ move(-long / 2 + .30 + k * .05, -wide / 2 + .02 * k, .53 + k * .13) @ spin(m.rng.normal(0, .1)))


def _pillow(m, at, size=.58):
    u, v = np.meshgrid(np.linspace(-1, 1, 7), np.linspace(-1, 1, 7))
    puff = (1 - u ** 4) * (1 - v ** 4) * .085 + m.rng.uniform(0, .008, u.shape)
    points = np.stack([u * size * .40, v * size / 2, puff], -1)
    m.grid('Cloth_White', points, points[..., :2] / tile_of('Cloth_White'), at)


def sofa(m, at, wide=1.9, slot='Cloth_Green'):
    m.boxes(slot, [((0, -.42, .22), (wide, .80, .34)), ((0, -.12, .58), (wide, .22, .52)), ((0, -.46, .43), (wide - .34, .66, .12))]
            + [((k * (wide / 2 - .09), -.42, .40), (.18, .80, .44)) for k in (-1, 1)], at)
    m.box('WoodDark', (0, -.42, .04), (wide - .1, .72, .06), at)


def cupboard(m, at, wide=1.0, deep=.45, tall=1.9, slot='Wood_Brown', open_=False):
    """A wardrobe or a tall cupboard, one door perhaps ajar."""
    m.boxes(slot, [((0, -deep / 2 + .01, tall / 2), (wide, deep - .02, tall)),
            ((0, -deep / 2, tall + .02), (wide + .06, deep + .05, .05))], at, grain=True)
    for k in (-1, 1):
        hinge = at @ move(k * wide / 2, -deep, 0) @ spin(k * (1.2 if open_ and k > 0 else 0))
        m.boxes(slot, [((-k * wide / 4, -.012, tall / 2 + .03), (wide / 2 - .012, .022, tall - .12))] + \
                [((-k * wide / 4, -.028, tall * s), (wide / 2 - .14, .012, tall * .36)) for s in (.29, .73)], hinge, grain=True)
        m.box('Metal_Grey', (-k * (wide / 2 - .05), -.04, tall * .5), (.02, .03, .10), hinge)


def sideboard(m, at, wide=1.3, slot='WoodBrown'):
    """A low cupboard with a television or a radio on it."""
    m.boxes(slot, [((0, -.22, .42), (wide, .44, .78)), ((0, -.22, .83), (wide + .05, .48, .04))] + \
            [(((i - 1) * wide / 3, -.45, .42), (wide / 3 - .02, .02, .70)) for i in range(3)], at, grain=True)
    m.box('Metal_Black', (-.1, -.20, 1.09), (.62, .34, .46), at)
    m.box('Glass', (-.1, -.376, 1.10), (.54, .012, .38), at)


def kitchen(m, at, wide=2.2):
    """A row of white cupboards with a sink, a gas cooker at its end, and shelves above."""
    m.boxes('Wood_White', [((0, -.28, .42), (wide - .55, .56, .84))] + [((-wide / 2 + .275 + .55 * (i + .5), -.57, .44),
            (.50, .02, .70)) for i in range(int((wide - .55) / .55))], at @ move(-.27), grain=True)
    m.box('FloorBoards', (-.27, -.29, .865), (wide - .53, .60, .04), at)
    m.boxes('Metal_White', [((wide / 2 - .27, -.29, .43), (.52, .56, .86))], at)
    m.boxes('Metal_Black', [((wide / 2 - .27, -.58, .40), (.42, .012, .36))] + \
            [((wide / 2 - .27 + a * .12, -.30 + b * .13, .87), (.17, .17, .02)) for a in (-1, 1) for b in (-1, 1)], at)
    m.box('Metal_Grey', (-.55, -.28, .885), (.46, .40, .012), at)
    m.tube('Metal_Grey', [(-.55, -.06, .88), (-.55, -.06, 1.12), (-.55, -.20, 1.14)], .013, 6, at)
    m.boxes('Wood_White', [((-.27, -.16, 1.68), (wide - .7, .32, .60))], at, grain=True)
    for x, r in ((-.95, .09), (.62, .11)):
        m.turned('Metal_Green' if x > 0 else 'Metal_White', [(.01, 0), (r, 0), (r, .13), (r * .95, .14)], at @ move(x, -.3, .885), 12)


def stove(m, at, wide=1.5, deep=.95, tall=1.15, chimney=None, slot='Plaster_White'):
    """The brick stove that heats a village house: a cooking plate in front, a warm wall behind, the flue going up."""
    m.boxes(slot, [((0, -deep / 2, tall * .36), (wide, deep, tall * .72)), ((0, -.20, tall * .95), (wide, .40, tall * .9))], at)
    m.box('Metal_Black', (.1, -deep * .68, tall * .725), (.72, .46, .025), at)
    for k in (-1, 1): m.turned('Rust', [(.01, 0), (.10, 0), (.10, .012), (.01, .014)], at @ move(.1 + k * .18, -deep * .68, tall * .738), 12)
    m.boxes('Metal_Black', [((.12, -deep - .012, .52), (.30, .03, .24)), ((.12, -deep - .012, .22), (.26, .03, .13))], at)
    m.boxes('Metal_Grey', [((-.02, -deep - .035, .52), (.03, .03, .10))], at)
    if chimney: m.box(slot, (-wide / 2 + .3, -.22, (tall + chimney) / 2), (.5, .42, chimney - tall), at)


def fridge(m, at):
    m.boxes('Metal_White', [((0, -.29, .78), (.56, .56, 1.50)), ((0, -.585, .50), (.55, .03, .92)), ((0, -.585, 1.28), (.55, .03, .50))], at)
    m.box('Metal_Grey', (.22, -.61, 1.06), (.03, .03, .14), at)


def carpet(m, at, wide=2.0, high=1.3, up=.85):
    """On the wall over the bed, against the cold."""
    x, z = np.meshgrid(np.linspace(-wide / 2, wide / 2, 9), np.linspace(up, up + high, 5))
    x0, y0, x1, y1 = PAPERS['carpet']
    u, v = x0 + (x1 - x0) * (x / wide + .5), y1 + (y0 - y1) * (z - up) / high
    m.grid('Papers', np.stack([x, -.03 - .012 * np.abs(np.sin(x * 4)), z], -1), np.stack([u, v], -1), at)


def rug(m, at, wide=2.2, deep=1.4):
    """A carpet on the floor, a corner turned."""
    x0, y0, x1, y1 = PAPERS['carpet']
    x, y = np.meshgrid(np.linspace(-1, 1, 9), np.linspace(-1, 1, 7))
    z = .022 + .008 * np.sin(x * 6 + y * 4) + .10 * np.clip(x + y - 1.55, 0, 1) ** 1.2
    m.grid('Papers', np.stack([x * wide / 2, y * deep / 2, z], -1), np.stack([x0 + (x1 - x0) * (x + 1) / 2, y1 + (y0 - y1) * (y + 1) / 2], -1), at)


def picture(m, at, name, wide, high, up):
    """Something from the sheet of papers, in a thin frame."""
    m.box('WoodBrown', (0, -.012, up + high / 2), (wide + .05, .022, high + .05), at, ('y+',))
    m.film('Papers', PAPERS[name], [(-wide / 2, up, wide / 2, up + high, (0, 0, 1, 1))], at, .026)


def curtains(m, at, wide, high, drawn=.35, slot='Cloth_White'):
    """Two curtains on a rod. The place is the middle of the window's sill, seen from inside."""
    m.tube('WoodBrown', [(-wide / 2 - .2, -.09, high + .12), (wide / 2 + .2, -.09, high + .12)], .014, 6, at)
    for k in (-1, 1):
        u, v = np.meshgrid(np.linspace(0, 1, 15), np.linspace(0, 1, 4))
        reach = wide * drawn * (.75 + .25 * v)
        x = k * (wide / 2 + .15 - u * reach)
        points = np.stack([x, -.09 - .035 * np.sin(u * 28), -.25 + v * (high + .37)], -1)
        if k > 0: points = points[:, ::-1]
        m.grid(slot, points, points[..., [0, 2]] * (1, -1) / tile_of(slot), at)


# ── A school ──

def desk(m, at, tipped=False):
    """A desk for two, with its two chairs."""
    if tipped: at = at @ move(0, -.3, .30) @ spin(1.5, 'x')
    m.boxes('Metal_Green', [((k * .52, -.30 + s * .2, .36), (.03, .03, .72)) for k in (-1, 1) for s in (-1, 1)] + \
            [((k * .52, -.30, .05), (.03, .46, .03)) for k in (-1, 1)] + [((0, -.14, .30), (1.04, .02, .03))], at)
    m.box('LogEnd', (0, -.30, .735), (1.2, .52, .025), at, grain=True)


def school_chair(m, at):
    m.boxes('Metal_Green', [((k * .17, -.19 + s * .16, .22), (.022, .022, .44)) for k in (-1, 1)
            for s in (-1, 1)] + [((k * .17, -.02, .62), (.022, .022, .40)) for k in (-1, 1)], at)
    m.boxes('LogEnd', [((0, -.19, .45), (.38, .37, .014)), ((0, -.035, .74), (.38, .014, .17))], at, grain=True)


def blackboard(m, at, wide=2.6):
    picture(m, at, 'board', wide, wide * .42, .95)
    m.box('WoodBrown', (0, -.07, .93), (wide, .10, .025), at)


def radiator(m, at, ribs=12):
    """A cast iron radiator on its pipe, below the window."""
    m.boxes('Metal_White', [(((i - ribs / 2 + .5) * .085, -.10, .40), (.065, .13, .52)) for i in range(ribs)], at)
    m.tube('Metal_White', [(-ribs * .0425 - .15, -.10, .0), (-ribs * .0425 - .15, -.10, .20), (ribs * .0425, -.10, .20)], .018, 6, at)


def bookcase(m, at, wide=1.1, tall=2.0, full=.8):
    """Open shelves with books, some fallen over, some gone."""
    m.boxes('WoodBrown', [((k * wide / 2, -.16, tall / 2), (.03, .32, tall)) for k in (-1, 1)] + [((0, -.16, z), (wide, .32, .025))
            for z in np.linspace(.06, tall - .01, 6)] + [((0, -.008, tall / 2), (wide, .012, tall))], at, grain=True)
    slots, step = ('Cloth_Red', 'Cloth_Blue', 'Cloth_Green', 'Cloth_White', 'Wood_Brown'), (tall - .07) / 5
    books = {s: [] for s in slots}
    for shelf in range(5):
        x = -wide / 2 + .04
        while x < wide / 2 - .06:
            thick, high = m.rng.uniform(.03, .11), m.rng.uniform(.19, .27)
            if m.rng.random() < full:
                book = (x + thick / 2, -.14, .075 + shelf * step + high / 2), (thick - .004, .20, high), spin(m.rng.normal(0, .05), 'y')
                books[slots[m.rng.integers(5)]].append(book)
            x += thick
    for slot, items in books.items(): m.boxes(slot, items, at)


def coat_hooks(m, at, wide=1.6):
    """A rail with hooks, a bench below it, one coat left."""
    m.boxes('WoodBrown', [((0, -.02, 1.55), (wide, .03, .12)), ((0, -.20, .36), (wide, .28, .035))] + \
            [((k * wide * .42, -.20, .17), (.05, .26, .34)) for k in (-1, 1)], at, grain=True)
    m.boxes('Metal_Black', [(((i + .5) / 6 * wide - wide / 2, -.07, 1.53), (.02, .09, .02)) for i in range(6)], at)
    m.box('Cloth_Blue', (wide * .25, -.10, 1.12), (.42, .12, .80), at)


# ── What soldiers have brought ──

def bag_wall(m, at, long=1.8, high=.95, deep=2):
    """A breastwork of sandbags, bags across their neighbours' joints."""
    for row in range(round(high / .145)):
        for layer in range(deep if row < round(high / .145) - 2 else 1):
            count = max(1, round(long / .56))
            for i in range(count):
                x = -long / 2 + (i + .5 + (.35 if row % 2 else 0)) * long / count
                if row > 3 and m.rng.random() < .10: continue
                bag(m, at @ move(min(x, long / 2 - .1), -.18 - layer * .32 + m.rng.normal(0, .02), row * .145)
                    @ spin(m.rng.normal(0, .08)), .60, .33, m.rng.uniform(.155, .18), 'Burlap_Grey', 8, 5)


def ammunition(m, at, count=3):
    """Long green boxes with rope handles, one open."""
    for i in range(count):
        row, turn = i // 2, m.rng.normal(0, .06)
        here = at @ move((i % 2) * .98 - .48, -.20, row * .20) @ spin(turn)
        m.boxes('Wood_Green', [((0, 0, .09), (.92, .32, .17)), ((0, 0, .185), (.94, .34, .025))], here, grain=True)
        m.boxes('Metal_Black', [((k * .25, -.165, .15), (.05, .02, .09)) for k in (-1, 1)], here)
        for k in (-1, 1): m.tube('Burlap', [(k * .47, -.07, .11), (k * .53, 0, .08), (k * .47, .07, .11)], .012, 4, here)


def sleeping_place(m, at):
    """A mat, a sleeping bag and a rucksack on the floor."""
    _cloth(m, 'Tarp_Olive', at, 1.95, .62, .03, 0, .008)
    u, v = np.meshgrid(np.linspace(-1, 1, 15), np.linspace(-1, 1, 8))
    points = np.stack([u * .92, -.31 + v * .30, .05 + .17 * (1 - v ** 4) * (.8 + .2 * np.sin(u * 9 + v * 3)) * (1 - .3 * (u + 1) / 2)], -1)
    m.grid('Cloth_Green', points, points[..., :2] / tile_of('Cloth_Green'), at)
    rucksack(m, at @ move(-1.15, -.3))


def rucksack(m, at):
    m.turned('Tarp_Olive', [(.02, 0), (.17, .02), (.20, .16), (.19, .38), (.13, .52), (.04, .57)], at, 10)
    m.turned('Tarp_Olive', [(.01, 0), (.09, .02), (.09, .16), (.02, .19)], at @ move(0, -.19, .06), 8)


def radio_table(m, at):
    """The command post: a table with two radios, a map, a thermos and a lamp made from a car battery."""
    table(m, at, 1.5, .75, .74, None)
    m.film('Papers', PAPERS['map'], [(-.42, -.25, .42, .25, (0, 0, 1, 1))], at @ move(.12, -.36, .755) @ spin(-math.pi / 2, 'x') @ spin(.12, 'y'))
    m.boxes('Metal_Olive', [((-.52, -.20, .86), (.30, .26, .20)), ((-.52, -.22, 1.02), (.24, .20, .10))], at)
    m.boxes('Metal_Black', [((-.52, -.335, .87), (.24, .01, .12)), ((.60, -.20, .83), (.22, .16, .16))], at)
    m.tube('Metal_Black', [(-.63, -.16, .96), (-.63, -.16, 1.75)], .006, 4, at)
    m.turned('Metal_Green', [(.045, 0), (.045, .24), (.03, .28), (.02, .30)], at @ move(.55, -.55, .76), 10)


def generator(m, at):
    """A petrol generator in its frame, with two canisters."""
    m.boxes('Metal_Red', [((0, -.24, .34), (.40, .30, .26))], at)
    m.boxes('Metal_Black', [((0, -.24, .12), (.34, .28, .18))] + [((a * .29, -.24 + b * .20, .24), (.03, .03, .48)) for a in (-1, 1) for b in (-1, 1)]
            + [((0, -.24 + b * .20, z), (.60, .03, .03)) for b in (-1, 1) for z in (.03, .47)], at)
    for k in range(2): canister(m, at @ move(.55 + k * .24, -.2 - k * .05) @ spin(m.rng.normal(0, .3)))


def canister(m, at, slot='Metal_Olive'):
    m.boxes(slot, [((0, 0, .22), (.16, .34, .44)), ((0, .02, .47), (.03, .20, .03))], at)


def bottles(m, at, count=12):
    """Packs of drinking water."""
    for i in range(count):
        m.turned('Glass', [(.04, 0), (.04, .20), (.015, .26), (.015, .30)], at @ move((i % 4 - 1.5) * .09, -.08 - (i // 4) * .09, 0), 6)


def fallen_plaster(m, at, spread=.8, count=26):
    """Plaster, glass and dust on a floor after a hit near by."""
    loose(m, at, 'Plaster_White', count, (.16, .12, .018), spread, .02)
    loose(m, at, 'BrickRed', count // 4, (.22, .11, .065), spread * .7, .02)
