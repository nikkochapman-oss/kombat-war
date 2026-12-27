"""Every single vehicle that has been made, in every look. bake.py brings them into the game."""
import bmp2
import t72
import turtle_tank
from paint import Finish

VEHICLES = {                                                        # name: how to build it, its look, and how that has aged
    't72b3_regular': (t72.t72b3, t72.REGULAR, Finish(('#3d4833',), '#3d4833', .40, .34, .06, .62)),
    't72b3_worn': (t72.t72b3, t72.WORN, Finish(('#414a35',), '#6f6a4c', .90, .58, .72, 1.75)),
    't72b3_burnt': (t72.t72b3, t72.BURNT, Finish(('#3d4833',), '#3d4833', 0, .10, .10, .30, True)),
    'bmp2_regular': (bmp2.bmp2, bmp2.REGULAR, Finish(('#83856e', '#4a5338', '#262829'), '#4a5338', .40, .36, .06, .62)),
    'bmp2_worn': (bmp2.bmp2, bmp2.WORN, Finish(('#767862', '#454c36', '#2a2c2b'), '#6f6a4c', .90, .58, .72, 1.75)),
    'bmp2_burnt': (bmp2.bmp2, bmp2.BURNT, Finish(('#4a5338',), '#4a5338', 0, .10, .10, .30, True)),
    'turtle_shed': (turtle_tank.turtle, turtle_tank.SHED, Finish(('#454d3b',), '#6f6a4c', .90, .58, .62, 1.60)),
    'turtle_brushes': (turtle_tank.turtle, turtle_tank.BRUSHES, Finish(('#454d3b',), '#6f6a4c', .95, .62, .75, 1.90)),
    'turtle_burnt': (turtle_tank.turtle, turtle_tank.BURNT, Finish(('#454d3b',), '#454d3b', 0, .10, .10, .30, True)),
}

FULL = 180_000                                                      # triangles that a whole vehicle may have close up


def build(name):
    make, look, _ = VEHICLES[name]
    return make(look)


def finish_of(name): return VEHICLES[name][2]
