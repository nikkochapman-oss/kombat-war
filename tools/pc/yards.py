"""Fences, gates and the power line of a village, worked out from its houses and roads. Used by terrain.py.

Each place is { model, x, z, turn }, a section reaching 2 m (a gate 4 m) along its own x from there. Turns are clockwise from above.
"""
import math
import random

STYLES = ('SM_fence_pickets_blue', 'SM_fence_pickets_green', 'SM_fence_boards', 'SM_fence_wattle')
BROKEN = 'SM_fence_pickets_broken'
SECTION_M, GATE_SECTIONS = 2, 2
YARD_M = 5            # from the walls of a house to its fence
MISSING, SMASHED = .1, .12  # share of sections that the war has taken away or broken
CLEAR_OF_ROAD_M = 5.6
POLE_EVERY_M, POLE_FROM_ROAD_M = 34, 7.5


def to_segment(x, z, a, b):
    dx, dz = b[0] - a[0], b[1] - a[1]
    along = max(0, min(1, ((x - a[0]) * dx + (z - a[1]) * dz) / (dx * dx + dz * dz)))
    return math.hypot(x - a[0] - dx * along, z - a[1] - dz * along)


def to_lines(x, z, lines):
    return min((to_segment(x, z, a, b) for line in lines for a, b in zip(line, line[1:])), default=math.inf)


def outside(x, z, house):
    """Metres from a point to the walls of a house, 0 inside."""
    dx, dz, cos, sin = x - house['x'], z - house['z'], math.cos(house['turn']), math.sin(house['turn'])
    across, along = abs(dx * cos + dz * sin) - house['size']['x'] / 2, abs(dz * cos - dx * sin) - house['size']['z'] / 2
    return math.hypot(max(across, 0), max(along, 0))


def sides_of(house):
    """The four sides of a yard: where each starts, its direction, and how many sections it is long."""
    halves = [house['size'][axis] / 2 + YARD_M for axis in 'xz']
    for quarter in range(4):
        half, depth = (halves if quarter % 2 == 0 else halves[::-1])
        turn = house['turn'] + quarter * math.pi / 2
        cos, sin, count = math.cos(turn), math.sin(turn), round(2 * half / SECTION_M)
        # half a side back along it, and out from the middle to the left of its direction
        yield house['x'] - cos * half + sin * depth, house['z'] - sin * half - cos * depth, turn, count


def fence_round(house, others, roads, chance):
    style = chance.choice(STYLES)
    sides = list(sides_of(house))

    def middle(side):
        x, z, turn, count = side
        return x + math.cos(turn) * count * SECTION_M / 2, z + math.sin(turn) * count * SECTION_M / 2

    to_street = min(sides, key=lambda side: to_lines(*middle(side), roads))
    for side in sides:
        x, z, turn, count = side
        gate = count // 2 - 1 if side is to_street else None
        for section in range(count):
            at_x, at_z = x + math.cos(turn) * section * SECTION_M, z + math.sin(turn) * section * SECTION_M
            centre = at_x + math.cos(turn), at_z + math.sin(turn)
            blocked = to_lines(*centre, roads) < CLEAR_OF_ROAD_M or any(outside(*centre, other) < YARD_M - .5 for other in others)
            if blocked or gate is not None and gate < section < gate + GATE_SECTIONS:
                continue
            place = {'x': round(at_x, 2), 'z': round(at_z, 2), 'turn': round(turn, 4)}
            if section == gate:
                yield {'model': 'SM_gate', **place}
            elif chance.random() > MISSING:
                yield {'model': BROKEN if style.startswith('SM_fence_pickets') and chance.random() < SMASHED else style, **place}


def poles_along(road, buildings, roads):
    """A power line beside the street, on its left."""
    walked = 0
    for a, b in zip(road, road[1:]):
        length = math.dist(a, b)
        cos, sin = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        while walked < length:
            x, z = a[0] + cos * walked + sin * POLE_FROM_ROAD_M, a[1] + sin * walked - cos * POLE_FROM_ROAD_M
            if all(outside(x, z, building) > 1.2 for building in buildings) and to_lines(x, z, roads) > CLEAR_OF_ROAD_M:
                yield {'model': 'SM_utility_pole', 'x': round(x, 2), 'z': round(z, 2), 'turn': round(math.atan2(sin, cos) + math.pi / 2, 4)}
            walked += POLE_EVERY_M
        walked -= length


def lay_out(world, paved, dirt):
    """Every fence section, gate and pole of a map."""
    chance, buildings, roads = random.Random(11), world['buildings'], paved + dirt
    size = world['size']
    fences = [place for house in buildings if house['kind'] == 'house'
              for place in fence_round(house, [other for other in buildings if other is not house], roads, chance)]
    poles = [place for road in paved for place in poles_along(road, buildings, roads)]
    return [place for place in fences + poles if 0 < place['x'] < size['x'] and 0 < place['z'] < size['z']]
