"""Turns an exported map into terrain for Unreal: a detailed heightmap and one picture per ground layer.

    node tools/export-maps.js && python3 tools/pc/terrain.py [map ...]

Reads build/maps/, writes pc/art/terrain/<map>/:
    height.png          16 bit, in the units Unreal stores (see `stored`)
    layer_<Name>.png    8 bit, how much of each ground layer lies at a point; all layers add up to 255
    map.json            the exported map plus `landscape`: where Unreal has to put the terrain, and how large,
                        and `fences`: every fence section, gate and power pole (see yards.py)

The rules of the game read the smooth heights of the phone version. Everything added here is small or dug in (wheel ruts,
trenches, craters, level ground under houses), so that a unit still stands where the rules think it does.
"""
import json
import sys
from pathlib import Path

import cv2
import numpy as np

from yards import lay_out

ROOT = Path(__file__).resolve().parents[2]
MAPS, ART = ROOT / 'build/maps', ROOT / 'pc/art/terrain'

# The landscape: 32 x 40 components of 63 quads. At 0.7 m a quad it reaches about 200 m beyond the map on every side.
COMPONENTS, QUADS, QUAD_M = (32, 40), 63, .7
SIZE = tuple(count * QUADS + 1 for count in COMPONENTS)
MIDDLE_HEIGHT_M, SCALE_Z = 45, 20  # Unreal stores heights from the middle, 256 * SCALE_Z cm each way

LAYERS = ['Grass', 'Sunflower', 'Wheat', 'Stubble', 'Ploughed', 'Garden', 'Mud', 'Dirt', 'Asphalt']  # later ones lie on top
CROP_LAYER = {'sun': 'Sunflower', 'wheat': 'Wheat', 'stubble': 'Stubble', 'plough': 'Ploughed'}      # everything else is grass

# The phone maps are full of sunflowers. From close by that is too much, so only one of twelve of those plots keeps them here.
KEPT_SUNFLOWERS, INSTEAD_OF_SUNFLOWERS = 12, ('stubble', 'grass', 'plough')

ROAD_HALF_M, LANE_HALF_M, RUT_M, RUT_DEPTH_M = 3.6, 2.2, .85, .09
TRENCH_HALF_M, TRENCH_DEPTH_M, BANK_M, BANK_HEIGHT_M = 1.1, 1.7, 1.5, .45
CRATER_M, CRATER_DEPTH_M, CRATER_LIP_M = 2.4, 1.1, .3


class Grid:
    """The points of the landscape in map metres, and shapes drawn on them."""

    def __init__(self, size_m):
        self.origin = [side / 2 - (points - 1) * QUAD_M / 2 for side, points in zip(size_m, SIZE)]
        self.x, self.z = np.meshgrid(*(np.arange(points, dtype=np.float32) * QUAD_M + start
                                       for points, start in zip(SIZE, self.origin)))
        self.random = np.random.default_rng(7)

    def points(self, line):
        """Map metres to pixels, with the four extra bits OpenCV can draw with."""
        return np.round((np.float64(line) - self.origin) / QUAD_M * 16).astype(np.int32)

    def noise(self, metres):
        """Smooth random hills and hollows about `metres` wide, with a spread of 1."""
        cells = [max(4, int(points * QUAD_M / metres)) for points in SIZE]
        field = cv2.resize(self.random.standard_normal(cells[::-1]).astype(np.float32), SIZE, interpolation=cv2.INTER_CUBIC)
        return field / field.std()

    def distance_to(self, lines, reach):
        """Metres to the nearest of the lines, exact up to about `reach`."""
        drawn = np.full(SIZE[::-1], 255, np.uint8)
        for line in lines:
            cv2.polylines(drawn, [self.points(line)], False, 0, 1, cv2.LINE_8, 4)
        return np.minimum(cv2.distanceTransform(drawn, cv2.DIST_L2, 5) * QUAD_M, reach * 2)

    def polygon(self, corners):
        filled = np.zeros(SIZE[::-1], np.uint8)
        cv2.fillPoly(filled, [self.points(corners)], 255, cv2.LINE_AA, 4)
        return filled.astype(np.float32) / 255

    def outside_box(self, box, turn, grow=0):
        """Metres to a turned rectangle, 0 inside it."""
        dx, dz, cos, sin = self.x - box['x'], self.z - box['z'], np.cos(turn), np.sin(turn)
        across = np.abs(dx * cos + dz * sin) - box['size']['x'] / 2 - grow
        along = np.abs(dz * cos - dx * sin) - box['size']['z'] / 2 - grow
        return np.hypot(np.maximum(across, 0), np.maximum(along, 0))


def ease(value):
    value = np.clip(value, 0, 1)
    return value * value * (3 - 2 * value)


def points_of(line):
    return [(point['x'], point['z']) for point in line]


def beyond_the_edge(line, size, by=260):
    """A road that leaves the map goes straight on, instead of stopping where the game ends."""
    def extended(end, before):
        on_edge = min(end[0], end[1], size['x'] - end[0], size['z'] - end[1]) < 1
        step = np.subtract(end, before)
        return [tuple(end + step / np.hypot(*step) * by)] if on_edge else []
    return extended(line[0], line[1]) + line + extended(line[-1], line[-2])


def roads_of(world):
    size = world['size']
    paved = [points_of(line) for line in ([world['mainRoad']] if world['mainRoad'] else []) + world['streets']]
    return [[beyond_the_edge(line, size) for line in lines] for lines in (paved, [points_of(line) for line in world['dirtRoads']])]


# ── Height ──

def land_height(world, grid):
    land = world['land']
    coarse = np.fromfile(MAPS / f"{world['id']}-land.f32", '<f4').reshape(land['down'], land['across'])
    to_cell = [((axis + land['margin']) / land['step']).astype(np.float32) for axis in (grid.x, grid.z)]
    return cv2.remap(coarse, *to_cell, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)


def level_under(height, grid, boxes):
    """Flat ground under each building at the height the map gives it, easing back into the land over 5 m."""
    for box in boxes:
        height += (box['y'] - height) * (1 - ease(grid.outside_box(box, box['turn'], grow=.5) / 5))


def cut_ruts(height, from_lane):
    height -= RUT_DEPTH_M * np.exp(-((from_lane - RUT_M) / .28) ** 2)


def dig_trenches(height, from_trench):
    dug = 1 - ease((from_trench - TRENCH_HALF_M) / .7)
    bank = np.exp(-((from_trench - TRENCH_HALF_M - BANK_M) / .8) ** 2)
    height += bank * BANK_HEIGHT_M - dug * TRENCH_DEPTH_M


def dig_craters(height, grid, craters):
    for crater in craters:
        away = np.hypot(grid.x - crater['x'], grid.z - crater['z']) / CRATER_M
        height += CRATER_LIP_M * np.exp(-((away - 1.15) / .28) ** 2) - CRATER_DEPTH_M * (1 - ease(away))


def height_at(height, grid, place):
    column, row = ((place[axis] - start) / QUAD_M for axis, start in zip('xz', grid.origin))
    return round(float(height[round(row), round(column)]), 3)


def stored(height):
    """Metres to the numbers in Unreal's heightmaps."""
    values = 32768 + (height - MIDDLE_HEIGHT_M) * 100 * 128 / SCALE_Z
    assert values.min() >= 0 and values.max() <= 65535, 'the land is too high or too low'
    return np.round(values).astype(np.uint16)


# ── Ground layers ──

def thin_out_sunflowers(fields):
    plots = [field for field in fields if field['crop'] == 'sun']
    for index, field in enumerate(plots):
        if index % KEPT_SUNFLOWERS:
            field['crop'] = INSTEAD_OF_SUNFLOWERS[index % len(INSTEAD_OF_SUNFLOWERS)]


def field_masks(world, grid):
    """How much of each crop grows at a point. A plot counts only in its own quarter of the map."""
    east_line, south_line = (np.float32(world['borders'][name]) for name in ('eastOf', 'southOf'))
    is_east = grid.x >= np.interp(grid.z, east_line[:, 1], east_line[:, 0])
    is_south = grid.z >= np.interp(grid.x, south_line[:, 0], south_line[:, 1])
    masks = {name: np.zeros(SIZE[::-1], np.float32) for name in CROP_LAYER.values()}
    for field in world['fields']:
        layer = CROP_LAYER.get(field['crop'])
        if layer:
            quarter = (is_east == bool(field['east'])) & (is_south == bool(field['south']))
            masks[layer] = np.maximum(masks[layer], inset(grid.polygon(field['corners'])) * quarter)
    return masks


def inset(mask):
    """Leaves a grass strip of about 1.5 m between two plots."""
    return cv2.erode(mask, np.ones((3, 3), np.uint8))


def ovals(grid, patches):
    """1 inside the woods or mud patches, fading out at the rim."""
    inside = np.zeros(SIZE[::-1], np.float32)
    for patch in patches:
        share = np.hypot((grid.x - patch['x']) / patch['across'], (grid.z - patch['z']) / patch['down'])
        inside = np.maximum(inside, 1 - ease((share - .9) / .2))
    return inside


def layers_of(world, grid, from_road, from_lane, from_trench):
    """Lays the layers on top of each other and returns the share of each that can still be seen."""
    ragged = grid.noise(3) * .5 + grid.noise(1.5) * .3  # metres by which edges wander
    near_home = np.min([grid.outside_box(box, box['turn']) for box in world['buildings']], axis=0)
    wild = np.maximum.reduce([ovals(grid, world['woods']), 1 - ease((grid.distance_to(map(points_of, world['treeLines']), 12) - 6) / 3)])
    kept = (1 - wild) * ease((near_home + ragged * 2 - 14) / 3) * ease((np.minimum(from_road - ROAD_HALF_M, from_lane - LANE_HALF_M) + ragged - 1.5) / 1.5)
    laid = {name: mask * kept for name, mask in field_masks(world, grid).items()}
    beds = ease(grid.noise(14) * .8 - .1)
    laid['Garden'] = (1 - ease((near_home + ragged * 2 - 12) / 3)) * beds * .9
    laid['Mud'] = ovals(grid, world['mud']) * ease(grid.noise(9) * .5 + .8)
    laid['Dirt'] = np.maximum.reduce([
        1 - ease((from_lane + ragged - LANE_HALF_M) / 1),
        1 - ease((from_road + ragged - ROAD_HALF_M - .9) / 1.2),   # the shoulder of the paved road
        1 - ease((from_trench + ragged - TRENCH_HALF_M - 3) / 1.5),
        *(1 - ease((np.hypot(grid.x - hole['x'], grid.z - hole['z']) + ragged - 3.6) / 1.4) for hole in craters_of(world)),
        (1 - ease((near_home + ragged - 1) / 1.5)) * .8,
    ])
    laid['Asphalt'] = 1 - ease((from_road + ragged * .35 - ROAD_HALF_M) / .5)
    return visible(laid)


def visible(laid):
    left, shares = np.ones(SIZE[::-1], np.float32), {}
    for name in reversed(LAYERS[1:]):
        shares[name] = laid[name] * left
        left = left - shares[name]
    return {'Grass': left, **shares}


def whole_numbers(shares):
    """0 to 255, adding up to exactly 255: the others are rounded down and grass takes what is left."""
    whole = {name: (share * 255).astype(np.uint8) for name, share in shares.items() if name != 'Grass'}
    return {'Grass': 255 - sum(whole.values()), **whole}


def craters_of(world):
    return [thing for thing in world['things'] if thing['kind'] == 'crater']


# ── One map ──

def build(name):
    world = json.loads((MAPS / f'{name}.json').read_text())
    thin_out_sunflowers(world['fields'])
    grid, folder = Grid((world['size']['x'], world['size']['z'])), ART / name
    paved, dirt = roads_of(world)
    from_road, from_lane = grid.distance_to(paved, 40), grid.distance_to(dirt, 40)
    from_trench = grid.distance_to(map(points_of, world['trenches']), 12)

    height = land_height(world, grid)
    height += .05 * grid.noise(6) + .02 * grid.noise(2)
    level_under(height, grid, world['buildings'])
    cut_ruts(height, from_lane)
    dig_trenches(height, from_trench)
    dig_craters(height, grid, craters_of(world))

    folder.mkdir(parents=True, exist_ok=True)
    cv2.imwrite(str(folder / 'height.png'), stored(height))
    for layer, share in whole_numbers(layers_of(world, grid, from_road, from_lane, from_trench)).items():
        cv2.imwrite(str(folder / f'layer_{layer}.png'), share)
    world['landscape'] = {
        'components': COMPONENTS, 'quads': QUADS, 'layers': LAYERS,
        'centre_cm': [world['size']['x'] * 50, world['size']['z'] * 50, MIDDLE_HEIGHT_M * 100],
        'scale': [QUAD_M * 100, QUAD_M * 100, SCALE_Z],
    }
    world['fences'] = [{**place, 'y': height_at(height, grid, place)} for place in lay_out(world, paved, dirt)]
    (folder / 'map.json').write_text(json.dumps(world, separators=(',', ':')))
    print(f'{name}: {SIZE[0]} x {SIZE[1]} points, {height.min():.1f} to {height.max():.1f} m')


if __name__ == '__main__':
    for chosen in sys.argv[1:] or sorted(file.stem for file in MAPS.glob('*.json')):
        build(chosen)
