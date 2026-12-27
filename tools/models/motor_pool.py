"""Every single vehicle that has been made, in every look, and the writer of their files.

Run:  python3 tools/models/motor_pool.py FOLDER [NAME ...]      saves the parts as .glb with their list of joints, in three levels of detail
"""
import sys
from pathlib import Path

import bmp2
import t72
import turtle_tank

VEHICLES = {                                                        # name: how to build it, and its look
    't72b3_regular': (t72.t72b3, t72.REGULAR), 't72b3_worn': (t72.t72b3, t72.WORN), 't72b3_burnt': (t72.t72b3, t72.BURNT),
    'bmp2_regular': (bmp2.bmp2, bmp2.REGULAR), 'bmp2_worn': (bmp2.bmp2, bmp2.WORN), 'bmp2_burnt': (bmp2.bmp2, bmp2.BURNT),
    'turtle_shed': (turtle_tank.turtle, turtle_tank.SHED), 'turtle_brushes': (turtle_tank.turtle, turtle_tank.BRUSHES),
    'turtle_burnt': (turtle_tank.turtle, turtle_tank.BURNT),
}

FULL = 180_000                                                      # triangles that a whole vehicle may have close up
LEVELS = {'LOD1': (50_000, .07), 'LOD2': (15_000, .20)}             # further away: triangles, and the smallest thing in metres that stays


def build(name):
    make, look = VEHICLES[name]
    return make(look)


def save(name, folder):
    vehicle = build(name)
    vehicle.save(folder / name, name)
    for level, (budget, smallest) in LEVELS.items(): vehicle.lighter(budget, smallest).save(folder / name, f'{name}_{level}')


if __name__ == '__main__':
    for wanted in sys.argv[2:] or VEHICLES:
        save(wanted, Path(sys.argv[1]))
        print(wanted, flush=True)
