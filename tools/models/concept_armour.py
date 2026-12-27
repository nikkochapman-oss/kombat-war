"""The T-64BV in three looks, to choose from. The chosen one then sets the style of all vehicles.

Run:  python3 tools/models/concept_armour.py                    builds the three models, then takes all four pictures
      python3 tools/models/concept_armour.py lineup --draft     only the named pictures, small and quick

Models and pictures go to /home/claude/models/concepts/vehicles, or to the folder named in KOMBAT_CONCEPTS.
"""
import math
import os
import sys
from pathlib import Path

import bpy
import numpy as np

import armour
from armour import DECK, FENDER, FENDER_OUT, NOSE, PITCH, SIDES, TRACK_WIDE, TRACK_X, Look, roof_height
from mesh import move, spin
from picture import camera, evening, put, render
from scene import PROPS
from showroom import Finish, Ruts, field_road, stand
from walls import loose

OUT = Path(os.environ.get('KOMBAT_CONCEPTS', '/home/claude/models/concepts/vehicles'))
RUTS = Ruts(TRACK_X, TRACK_WIDE, PITCH)


# ── What each crew has added ──

def regular(tank):
    """A tank as the regulations want it: a tarpaulin rolled on the turret, a spare link or two, recognition crosses."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    armour.roll(turret, (-.62, 1.16, .60), (.62, 1.16, .60), .10)
    armour.spare_links(hull, move(0, NOSE + .25, .62) @ spin(math.pi / 2 + .62, 'x'), 4, .40, PITCH)
    for side in SIDES: armour.cross(hull, armour.on_side(side, FENDER_OUT + .021, 1.62, .89), .34)


def front_line(tank):
    """A tank that has been at the front for a year."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    _welded_cage(turret)
    _side_screens(hull)
    _baggage(hull, turret)
    armour.spare_links(hull, move(0, NOSE + .22, .64) @ spin(math.pi / 2 + .62, 'x'), 9, .46, PITCH)
    for side in SIDES:
        armour.spare_links(turret, armour.on_side(side, 1.20, .86, .34) @ spin(-.25, 'x') @ spin(math.pi / 2, 'x'), 3, .42, PITCH)
        loose(hull, move(side * .7, NOSE + .75, 1.10) @ spin(.37, 'x'), 'Mud', 14, (.08, .07, .035), .5, .0)


def _welded_cage(m):
    """The roof against drones: a frame of angle steel on six legs, mesh on top and down the sides, patched with sheet iron."""
    roof, low = 1.62, .98
    top = [(-1.42, -1.30, roof), (1.42, -1.30, roof - .03), (1.46, 1.72, roof + .02), (-1.40, 1.72, roof)]
    hem = [(-1.74, -1.46, low), (1.74, -1.46, low), (1.78, 2.05, low), (-1.74, 2.05, low)]
    feet = [(-1.05, -.72, .46), (1.05, -.72, .46), (.95, 1.05, .30), (-.95, 1.05, .30)]
    armour.bars(m, armour.ring_lines(top) + list(zip(feet, top)) + [((-1.41, .2, roof), (1.44, .2, roof)), ((0, -1.3, roof), (0, 1.72, roof))], .022)
    armour.bars(m, [((k * 1.12, .16, .42), (k * 1.43, .2, roof)) for k in SIDES] + list(zip(top, hem)) + armour.ring_lines(hem)[1:], .016)
    armour.lattice(m, top, .13, .0055)
    for a, b in ((1, 2), (2, 3), (3, 0)): armour.lattice(m, (top[a], top[b], hem[b], hem[a]), .13, .0055, loss=.10)
    visor = [(.25, -1.3, roof), (1.42, -1.3, roof), (1.60, -1.62, 1.22), (.25, -1.62, 1.22)]             # only beside the gun, which must rise
    armour.lattice(m, visor, .13, .0055, loss=.10)
    armour.bars(m, [(visor[3], visor[2]), (visor[0], visor[3]), (visor[1], visor[2])], .012)
    m.boxes('RustySheet', [((-.72, 1.02, roof + .030), (1.10, .92, .006), spin(.03)),
                           ((.70, .62, roof + .034), (.92, .70, .006), spin(-.06) @ spin(.02, 'x'))])
    m.box('Skirt', (.60, -.42, roof + .036), (.98, .86, .014), spin(.05))
    armour.jammer(m, move(.62, 1.28, roof + .030))
    armour.jammer(m, move(-.98, -.86, roof + .025) @ spin(1.45), 3, .30)


def _side_screens(m):
    """Mesh panels standing off the hull behind the bricks, on arms welded to the fenders."""
    for side in SIDES:
        for i in range(3):
            y0, y1, x = .72 + i * .82, .72 + (i + 1) * .82 - .05, side * (1.93 + m.rng.normal(0, .02))
            corners = [(x, y0, .56), (x, y1, .56 + m.rng.normal(0, .02)), (x, y1, 1.60), (x, y0, 1.60)]
            armour.bars(m, armour.ring_lines(corners), .013)
            armour.lattice(m, corners, .115, .005, loss=.08)
            armour.bars(m, [((side * 1.60, y, z), (x, y, z)) for y in (y0 + .1, y1 - .1) for z in (FENDER, )]
                        + [((side * 1.55, y, FENDER + .2), (x, y, 1.52)) for y in (y0 + .1, y1 - .1)], .013)


def _baggage(hull, turret):
    """Packs, tarpaulins, cans and logs, wherever there is room for them."""
    armour.roll(turret, (-.95, 1.72, .52), (.85, 1.74, .54), .13)
    armour.roll(turret, (-.52, 1.18, .60), (.60, 1.20, .60), .12)
    for x, y, a in ((-.80, 1.10, .5), (.74, 1.12, -.5)): armour.pack(turret, move(x, y, .50) @ spin(a), .60, .40, .34)
    armour.pack(turret, move(.10, 1.46, .68) @ spin(.1), .58, .36, .32)
    for i, slot in enumerate(('ArmourOther', 'Armour', 'Armour')):
        armour.canister(hull, move(-.62 + i * .19, 2.42, DECK + .02) @ spin(math.pi / 2 + hull.rng.normal(0, .08)), slot)
    armour.pack(hull, move(.45, 2.46, DECK + .02) @ spin(.2), .62, .42, .34)
    armour.log(hull, (-1.46, .25, 1.45), (-1.42, 2.65, 1.45), .085)
    armour.log(hull, (-1.28, .42, 1.43), (-1.27, 2.55, 1.43), .070)
    armour.log(hull, (1.44, .10, 1.46), (1.40, 2.50, 1.46), .090)
    armour.drape(hull, [hull], ((.98, -2.0), (1.66, -.75)), 'Canvas', .05, 1.6, .012, FENDER - .02, .03)


def digital(tank):
    """A tank in pixel camouflage, hidden a little further with netting and cut branches. A light cage covers only the hatches."""
    hull, turret = tank.parts['hull'], tank.parts['turret']
    roof = 1.46
    top = [(-1.02, -.62, roof), (.98, -.62, roof), (.98, 1.10, roof), (-1.02, 1.10, roof)]
    feet = [(x * .86, y, roof_height(x * .86, y) - .02) for x, y, _ in top]
    armour.bars(turret, armour.ring_lines(top) + list(zip(feet, top)) + [((-1.02, .24, roof), (.98, .24, roof))], .015)
    armour.lattice(turret, top, .115, .005)
    armour.drape(turret, [turret], ((-1.62, .25), (1.62, 2.10)), 'Net', .055, 1.9, .025, .18, .16)
    armour.drape(hull, [hull], ((.96, -.35), (1.92, 2.95)), 'Net', .055, 2.4, .025, .74, .16)
    armour.drape(hull, [hull], ((-1.92, .85), (-.96, 2.95)), 'Net', .055, 2.4, .025, .80, .16)
    _branches(hull, turret)


def _branches(hull, turret):
    rng = turret.rng
    for k in range(17):                                                                                    # behind the bricks round the turret
        side, share = SIDES[k % 2], rng.uniform(0, 1)
        x, y = 1.02 + .22 * share, -1.02 + 1.55 * share
        armour.twigs(turret, move(side * x, y, .46) @ spin(side * rng.uniform(.3, 1.0), 'y') @ spin(rng.uniform(-.3, .5), 'x'), rng.uniform(.45, .75))
    for x, y in ((-.8, -2.05), (-.35, -2.10), (.42, -2.06), (.86, -2.10), (.70, -2.5), (-.78, -2.55)):
        armour.twigs(hull, move(x, y, 1.22) @ spin(rng.uniform(.9, 1.3), 'x') @ spin(rng.normal(0, .4), 'y'), rng.uniform(.4, .65))
    for k in range(8):
        side, y = SIDES[k % 2], rng.uniform(-2.0, .6)
        armour.twigs(hull, move(side * 1.45, y, FENDER + .16) @ spin(side * rng.uniform(.7, 1.3), 'y'), rng.uniform(.4, .6))


# ── Looks ──

LOOKS = {
    'a_regular': (Look('regular', dress=regular), Finish(('#414a31',), '#414a31', .55, .50, .28, .75), dict(turret=-.20, gun=.05)),
    'b_frontline': (Look('front_line', .09, .13, 1.0, front_line), Finish(('#474e37',), '#80744f', .95, .75, .82, 1.55), dict(turret=-.14, gun=.03)),
    'c_digital': (Look('digital', .0, .0, .1, digital), Finish(('#2a3226', '#4f5b3d', '#8b8762', '#b9aa83'), '#4f5b3d', .25, .28, .22, .65),
                  dict(turret=-.06, gun=.07)),
}


def build(name):
    """Builds one look's tank, saves its parts and returns it."""
    look, *_ = LOOKS[name]
    tank = armour.t64bv(look)
    tank.save(OUT / 'models', f'T64BV_{look.name}')
    print(f'{name}: {tank.triangle_count()} triangles', {part: m.triangle_count() for part, m in tank.parts.items()})
    return tank


def _place(name, tank, x=0, y=0):
    _, finish, pose = LOOKS[name]
    stand(tank, finish, move(x, y), {'turret': spin(pose['turret']), 'gun': spin(-pose['gun'], 'x')})


# ── The pictures ──

def hero(name, tank):
    """One tank on a field road, from the front and 25 degrees above."""
    field_road([0], RUTS, 30000)
    for kind, x, y, turn in (('tree_apple', 11, 17, 1), ('tree_apple', -8, 21, 3)): put(PROPS / f'SM_{kind}.glb', x, y, 0, turn)
    _place(name, tank)
    evening(-76, 27, 5.0)
    far, up, a = 16.0, math.radians(25), math.radians(-40)
    aim = np.array((-.10, -1.25, 1.38))
    camera(tuple(aim + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, 62)


def lineup(tanks):
    """All three from the camera of the game, 45 degrees above."""
    roads = [-6.2, 0, 6.2]
    field_road(roads, RUTS, 42000)
    a = math.radians(-24)
    for x, (name, tank) in zip(roads, tanks.items()): _place(name, tank, x, x * math.tan(a))              # level in the picture
    evening(-66, 30, 5.0)
    far, up = 27, math.radians(45)
    aim = np.array((.65, -1.1, .8))
    camera(tuple(aim + far * np.array((math.sin(a) * math.cos(up), -math.cos(a) * math.cos(up), math.sin(up)))), aim, 47)


def main(*wanted, draft=False):
    tanks = {name: build(name) for name in LOOKS if not wanted or name in wanted or 'lineup' in wanted}
    folder = OUT / 'draft' if draft else OUT
    folder.mkdir(parents=True, exist_ok=True)
    for name in wanted or (*LOOKS, 'lineup'):
        lineup(tanks) if name == 'lineup' else hero(name, tanks[name])
        bpy.context.scene.cycles.adaptive_threshold = .05                                  # stop early where the picture is calm already
        render(folder / f'{name}.png', *((640, 10) if draft else (1600, 24)), 1.0, (16, 10))
        print('picture', folder / f'{name}.png')


if __name__ == '__main__': main(*[a for a in sys.argv[1:] if a != '--draft'], draft='--draft' in sys.argv)
