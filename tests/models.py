"""Checks everything in pc/art as an engine will find it: texture sets, materials.json, index.json and every model file.

Run:  python3 tests/models.py        after python3 tools/models/build.py; needs numpy, opencv and bpy, no rendering
"""
import json
import math
import sys
from dataclasses import replace
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).parent.parent
sys.path.insert(0, str(ROOT / 'tools' / 'models'))
import cv2
import numpy as np

import t72
import turtle_tank
from armour import t64bv
from build import FINISHED, VILLAGE, front_of, roads_of, village_map
from concept_armour import LOOKS as T64_LOOKS
from layers import LONGEST
from materials import ART, ATLASES, BLENDED, SETS, SHEETS, SLOTS
from mesh import read_glb
from motor_pool import FULL, VEHICLES
from motor_pool import build as build_vehicle

MOST_MEGABYTES = 190
# What one finished building may cost, for a house of one storey and for a large one: triangles from near by, from about 60 m and from about
# 150 m, materials in one file, and megabytes of its files.
TRIANGLES = {1: (75_000, 30_000, 10_000), 2: (130_000, 30_000, 10_000)}
MATERIALS, FAR_MATERIALS, FILE_MEGABYTES = 48, 35, {1: 4, 2: 5}
# Graphics memory of every picture that any building uses. They share all of them, so a further building adds only its shape.
PICTURE_MEGABYTES = 200
GARAGE = ART / 'vehicles'
LEAST_COVER, FAR_OUT = .80, .60                 # share of the footprint that is built over; metres that solid parts may stick out
CELL = .25                                      # metres of one cell in the plans drawn from above
# what lies higher than this is a floor or a roof: a burnt-out room counts, the paving round it does not
FLOOR = .30
HEADROOM = .55                                 # what may stand up above the walls of a storey, such as rafters fallen across them
KNEE, HEAD = .40, 2.0                           # solid is what stands between these heights; steps are lower, eaves and gutters higher
DOOR = .80, 1.70                                # the least width and height a person in armour gets through
OPEN_AIR = 6                                    # a room this high has no ceiling: a flat roof one can stand on
PAINT = .006                                    # metres that the paint of a room lies before its wall

listed = json.loads((ART / 'materials.json').read_text())
index = json.loads((ART / 'index.json').read_text())


def seam(picture):
    """How much neighbouring pixels differ across the edges of a tiled picture, against the busiest line inside it.
    Below about 1 the edge is a line like any other; joints of bricks and boards lie on it as they do elsewhere."""
    p = picture.astype(np.float32)
    lines = [np.abs(np.diff(p, axis=axis)).mean(axis=tuple(k for k in range(p.ndim) if k != axis)) for axis in (0, 1)]
    edges = [np.abs(p[0] - p[-1]).mean(), np.abs(p[:, 0] - p[:, -1]).mean()]
    return max(edge / max(inside.max(), .5) for edge, inside in zip(edges, lines))


def check_textures():
    worst = 0
    for name, entry in listed['sets'].items():
        kinds = {'baseColour', 'normal', 'orm'} | ({'opacity'} if name in SHEETS + BLENDED else set())
        assert kinds <= entry.keys(), f'{name}: {kinds - entry.keys()} missing'
        assert entry['tile'] == SETS[name][1], name
        for kind in entry.keys() - {'tile'}:
            picture = cv2.imread(str(ART / entry[kind]), cv2.IMREAD_UNCHANGED)
            high, wide = picture.shape[:2]
            assert high == wide and high in (512, 1024, 2048), (name, kind, picture.shape)
            if kind == 'normal':
                x, y, z = (picture[..., k].astype(np.float32).mean() for k in (2, 1, 0))
                assert abs(x - 127.5) < 10 and abs(y - \
                           127.5) < 10 and z > 150, f'{name}: the normal picture leans or is flat, {x:.0f} {y:.0f} {z:.0f}'
            if name in SHEETS + ATLASES: continue
            found = seam(picture)
            assert found < 1.15, f'{name} {kind} shows a seam: {found:.2f}'
            worst = max(worst, found)
    return worst


def check_slots():
    assert listed['slots'].keys() == SLOTS.keys()
    for name, slot in listed['slots'].items():
        assert slot['set'] in listed['sets'] and slot['tile'] == listed['sets'][slot['set']]['tile'], name
        assert len(slot['tint']) == 3 and all(0 <= c <= 1 for c in slot['tint']) and isinstance(slot['twoSided'], bool), name


def load(entry):
    """All triangles of a file as n x 3 corners, after checking that the file is sound and is what index.json says."""
    text, parts = read_glb(ART / entry['file'])
    name = entry['file']
    assert 'images' not in text and 'textures' not in text, f'{name} has pictures inside'
    assert sorted(parts) == entry['slots'] and set(parts) <= listed['slots'].keys(), f'{name}: unknown slots {set(parts) - listed["slots"].keys()}'
    corners = []
    for slot, part in parts.items():
        points, normals, uvs, triangles = (part[k] for k in ('POSITION', 'NORMAL', 'TEXCOORD_0', 'triangles'))
        assert len(points) == len(normals) == len(uvs) and triangles.max() < len(points), (name, slot)
        assert np.isfinite(points).all() and np.isfinite(uvs).all(), (name, slot)
        assert abs(np.linalg.norm(normals, axis=1) - 1).max() < .01, f'{name} {slot}: normals are not of length 1'
        a, b, c = (points[triangles[:, k]] for k in range(3))
        if listed['slots'][slot]['cutOut']:
            hangs = slot == 'Sunflower'                                                         # its heads look down, as they should
            assert hangs or normals[:, 1].mean() > -.05, f'{name} {slot}: leaves and nets lit from below look black'
        else:
            out = np.cross(b - a, c - a)
            area = np.linalg.norm(out, axis=1)
            wrong = area[(out * normals[triangles].sum(1)).sum(1) < -1e-7].sum() / area.sum()
            assert wrong < .03, f'{name} {slot}: {wrong:.0%} of the surface faces away from its normals'
            if listed['slots'][slot]['set'] not in ATLASES: check_scale(name, slot, points, uvs, triangles)
        corners.append(np.stack([a, b, c], 1))
    corners = np.concatenate(corners)
    low, high = corners.min((0, 1)), corners.max((0, 1))
    assert entry['triangles'] == len(corners), name
    assert np.allclose(low, entry['bounds']['min'], atol=.002) and np.allclose(high, entry['bounds']['max'], atol=.002), name
    return corners


def check_scale(name, slot, points, uvs, triangles):
    """One UV unit must be one tile: the texture may be squeezed on odd corners, but not over the bulk of the surface."""
    edge, step = (v[triangles[:, 1:]] - v[triangles[:, :1]] for v in (points.astype(float), uvs.astype(float)))
    area = np.linalg.norm(np.cross(edge[:, 0], edge[:, 1]), axis=1)
    drawn = np.abs(step[:, 0, 0] * step[:, 1, 1] - step[:, 0, 1] * step[:, 1, 0]) * listed['slots'][slot]['tile'] ** 2
    if area.sum() < 2: return                                                                   # small things need not be exact
    ratio = drawn.sum() / area.sum()
    least = .45 if '_far' in name else .55                                                      # boards squeezed on purpose weigh more there
    assert least < ratio < 1.7, f'{name} {slot}: the texture is drawn at {ratio:.2f} times its true area'


def plan(corners, size, from_height, to_height=1e9, margin=0.0):
    """Heights seen from above: for every cell the highest triangle that reaches into the slice between two heights."""
    keep = (corners[..., 1].max(1) > from_height) & (corners[..., 1].min(1) < to_height)
    flat, tops = corners[keep][..., [0, 2]], corners[keep][..., 1].max(1)
    wide, deep = (round((s + 2 * margin) / CELL) for s in size)
    picture = np.zeros((deep, wide), np.float32)
    places = ((flat + np.array(size) / 2 + margin) / CELL * 16).round().astype(np.int32)
    for k in np.argsort(tops): cv2.fillConvexPoly(picture, places[k], float(tops[k]), cv2.LINE_8, 4)
    return picture


def cut_small(corners, longest=1.0):
    """The same surfaces in triangles no longer than `longest`, because `plan` gives a whole triangle the height of its top."""
    small = []
    while len(corners):
        long = np.linalg.norm(corners - np.roll(corners, 1, 1), axis=2).max(1) > longest
        small.append(corners[~long])
        a, b, c = np.moveaxis(corners[long], 1, 0)
        ab, bc, ca = (a + b) / 2, (b + c) / 2, (c + a) / 2
        corners = np.concatenate([np.stack(t, 1) for t in ((a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca))])
    return np.concatenate(small)


def solid_outside(corners, size):
    """How far the furthest solid point stands outside the footprint."""
    a = corners.reshape(-1, 3)
    solid = a[(a[:, 1] > KNEE) & (a[:, 1] < HEAD)]
    return max(np.abs(solid[:, 0]).max() - size[0] / 2, np.abs(solid[:, 2]).max() - size[1] / 2, 0)


def check_village():
    places = village_map()['buildings']
    roads = roads_of(village_map())
    assert [e['mapIndex'] for e in index['village']] == list(range(len(places))), 'a building of the map is missing'
    assert len(set(map(id, VILLAGE.values()))) == len(places), 'one drawing is used for two buildings'
    covers, reaches, plans = [], [], []
    for entry, place in zip(index['village'], places):
        size = place['size']['x'], place['size']['z']
        assert entry['kind'] == place['kind'] and tuple(entry['footprint']) == size and entry['front'] == front_of(place, roads), entry['file']
        corners = load(entry)
        cover = (plan(corners, size, FLOOR) > 0).mean()
        reach = solid_outside(corners, size)
        assert cover >= LEAST_COVER, f"{entry['file']} covers only {cover:.0%} of its footprint"
        assert reach <= FAR_OUT, f"{entry['file']} sticks out {reach:.2f} m"
        top, low = corners[..., 1].max(), corners[..., 1].min()
        assert top > 2.7 * place['storeys'] and low > -.8, f"{entry['file']}: from {low:.2f} to {top:.2f} m"
        covers.append(cover); reaches.append(reach); plans.append((size, plan(corners, size, .8), entry))
    return covers, reaches, check_different(plans)


def check_different(plans):
    """No two buildings may have the same shape, not even turned round or mirrored. Returns the smallest difference in metres of height."""
    nearest = 1e9
    for (size, a, first), (other, b, second) in combinations(plans, 2):
        if size != other: continue
        for view in (b, b[::-1, ::-1], b[:, ::-1], b[::-1]):
            apart = float(np.abs(a - view).mean())
            assert apart > .45, f"{first['file']} and {second['file']} look alike: {apart:.2f} m"
            nearest = min(nearest, apart)
    return nearest


def picture_megabytes(slots):
    """Graphics memory of all pictures behind some slots, packed four or eight bits to a pixel as engines do, with their smaller copies."""
    total = 0
    for name in {listed['slots'][slot]['set'] for slot in slots}:
        for kind, bytes_ in (('baseColour', .5), ('normal', 1), ('orm', .5), ('tintMask', .5), ('opacity', .5)):
            if kind in listed['sets'][name]: total += cv2.imread(str(ART / listed['sets'][name][kind]), cv2.IMREAD_GRAYSCALE).size * bytes_ * 4 / 3
    return total / 1e6


def check_finished():
    """The buildings with rooms: whole, within their budgets, lifted apart in the right places, and with a floor plan that hangs together."""
    assert [e['name'] for e in index['finished']] == list(FINISHED)
    costs, plans, places = {}, [], village_map()['buildings']
    roads = roads_of(village_map())
    for entry in index['finished']:
        name, layers = entry['name'], entry['layers']
        if entry['mapIndex'] is not None:
            place = places[entry['mapIndex']]
            assert tuple(entry['footprint']) == (place['size']['x'], place['size']['z']) and entry['front'] == front_of(place, roads), name
            assert (entry['kind'], entry['storeys']) == (place['kind'], place['storeys']), name
        near = [layer for layer in layers if not layer.startswith('far')]
        assert {'roof', 'far1', 'far2', *(f'storey{i}' for i in range(entry['storeys']))} <= layers.keys(), name
        corners = {layer: load(e) for layer, e in layers.items()}
        for layer, e in layers.items():
            blended = [listed['slots'][slot]['blend'] for slot in e['slots']]
            assert all(blended) if layer.endswith('_marks') else not any(blended), f'{name} {layer}: see-through and solid materials in one file'
            assert len(e['slots']) <= (FAR_MATERIALS if layer.startswith('far') else MATERIALS), f"{name} {layer}: {len(e['slots'])} materials"
        found = sum(layers[layer]['triangles'] for layer in near), layers['far1']['triangles'], layers['far2']['triangles']
        assert all(a <= b for a, b in zip(found, TRIANGLES[entry['storeys']])), f'{name}: {found} triangles'
        size = sum((ART / e['file']).stat().st_size for e in layers.values()) / 1e6
        assert size <= FILE_MEGABYTES[entry['storeys']], f'{name}: files of {size:.1f} MB'
        whole = np.concatenate([corners[layer] for layer in near])
        cover = (plan(whole, entry['footprint'], FLOOR) > 0).mean()
        assert cover >= LEAST_COVER, f'{name} covers only {cover:.0%} of its footprint'
        far = [plan(cut_small(c), entry['footprint'], .8) for c in (corners['far2'], whole)]
        assert np.abs(far[0] - far[1]).mean() < .35, f'{name}: from far away it is another building'
        laid = json.loads((ART / entry['plan']).read_text())
        check_floor_plan(name, entry, laid, corners)
        check_lifting(name, entry['storeys'], laid['rooms'], corners)
        check_closed(name, laid)
        check_bend(name)
        plans.append((entry['footprint'], far[1], {'file': name}))
        costs[name] = (*found, size)
    check_different(plans)
    used = index['village'] + [e for entry in index['finished'] for e in entry['layers'].values()]
    memory = picture_megabytes({slot for e in used for slot in e['slots']})
    assert memory <= PICTURE_MEGABYTES, f'the buildings use {memory:.0f} MB of pictures'
    return costs, memory


def check_lifting(name, storeys, rooms, corners):
    """Somebody on one floor is seen from above once the layers over him are gone: nothing of his own storey may rise above its walls."""
    for level in range(storeys):
        above = [r['floor'] for r in rooms if r['level'] == level + 1]
        ceiling = min(above) if above else max(r['floor'] + r['high'] for r in rooms if r['level'] == level and r['high'] < OPEN_AIR)
        for layer in (f'storey{level}', f'storey{level}_marks'):
            top = corners[layer][..., 1].max() if layer in corners else 0
            assert top < ceiling + HEADROOM, f'{name}: something in {layer} reaches up to {top:.2f} m, its walls end at {ceiling:.2f} m'


def check_closed(name, laid):
    """Every room has a wall on all its sides, and every door is one a person fits through."""
    for wall in laid['walls']:
        for o in wall['openings']:
            assert o['kind'] != 'door' or o['wide'] >= DOOR[0] and o['high'] >= DOOR[1], f"{name}: a door of {o['wide']} by {o['high']} m"
    for room in laid['rooms']:
        if room['high'] >= OPEN_AIR: continue
        walls = [(np.array(w['from']), np.subtract(w['to'], w['from']), w['thick']) for w in laid['walls'] if w['level'] == room['level']]
        for a, b in zip(room['outline'], room['outline'][1:] + room['outline'][:1]):
            for share in np.linspace(.03, .97, 24):
                x, z = np.array(a) + np.subtract(b, a) * share
                beside = lambda start, run, thick: (abs((x - start[0]) * run[1] - (z - start[1]) * run[0]) / np.hypot(*run) < thick + .15
                                                    and -.05 < ((x, z) - start) @ run / (run @ run) < 1.05)
                assert any(beside(*wall) for wall in walls), f"{name}: the {room['name']} has no wall at x {x:.1f}, z {z:.1f}"


def check_bend(name):
    """Paint and wall are cut into triangles differently, so between two corners they may not bend apart as far as the paint lies out."""
    h, rng = FINISHED[name](), np.random.default_rng(1)
    top, h.sags = max(w.tall for w in h.wings), []                                              # ridges sag, but nobody paints them
    a, turn = rng.uniform((0, 0, 0), (*h.size, top), (6000, 3)), rng.normal(size=(6000, 3))
    b = a + turn / np.linalg.norm(turn, axis=1)[:, None] * LONGEST[0]
    a, b = (ends[b[:, 2] < top] for ends in (a, b))
    apart = np.linalg.norm(h._out_of_true((a + b) / 2) - (h._out_of_true(a) + h._out_of_true(b)) / 2, axis=1).max()
    assert apart < PAINT, f'{name}: a wall may bulge {apart * 1000:.0f} mm out of its paint'


def inside(room, x, z, margin=.0):
    xs, zs = zip(*room['outline'])
    return min(xs) - margin < x < max(xs) + margin and min(zs) - margin < z < max(zs) + margin


def check_floor_plan(name, entry, laid, corners):
    rooms, walls = laid['rooms'], laid['walls']
    wide, deep = (v / 2 for v in entry['footprint'])
    joined = {i: set() for i in range(-1, len(rooms))}                              # -1 is the open air
    for wall in walls:
        (x0, z0), (x1, z1) = wall['from'], wall['to']
        long = math.dist((x0, z0), (x1, z1))
        assert abs(wall['sections'][-1]['to'] - long) < .05 and wall['sections'][0]['from'] == 0, f'{name}: sections do not add up to their wall'
        assert all(s['to'] - s['from'] < 3.1 for s in wall['sections']), f'{name}: a section of wall is too long to break as one piece'
        for o in wall['openings']:
            assert o['wide'] / 2 <= o['at'] <= long - o['wide'] / 2, f'{name}: an opening leaves its wall'
            if o['kind'] != 'door': continue
            x, z = (a + (b - a) * o['at'] / long for a, b in ((x0, x1), (z0, z1)))
            nx, nz = (z1 - z0) / long, (x0 - x1) / long                              # across the wall
            sides = {next((i for i, r in enumerate(rooms) if r['level'] == wall['level']
                          and inside(r, x + nx * d, z + nz * d)), -1) for d in (-.55, .55)}
            for a in sides: joined[a] |= sides
    for way in laid['stairs']:
        ends = [next((i for i, r in enumerate(rooms) if r['level'] == level and inside(r, *way['way'][end])), None)
                for level, end in ((way['level'], 0), (way['level'] + 1, -1))]
        assert None not in ends, f'{name}: stairs that begin or end in no room: {way}'
        joined[ends[0]].add(ends[1]); joined[ends[1]].add(ends[0])
        x, z = np.mean(way['way'][-2:], 0)                              # half way up nobody may bump his head
        floor = rooms[ends[1]]['floor']
        lid = plan(corners[f"storey{way['level'] + 1}"], entry['footprint'], floor - .3, floor + .1)
        across, down = (int((v + size / 2) / CELL) for v, size in zip((x, z), entry['footprint']))
        assert lid[down, across] == 0, f'{name}: the stairs run into the floor above'
    reached, open_ = {-1}, [-1]
    while open_:
        for next_ in joined[open_.pop()] - reached: reached.add(next_); open_.append(next_)
    shut = [r['name'] for i, r in enumerate(rooms) if i not in reached]
    assert not shut, f'{name}: nobody can get into {shut}'
    assert laid['posts'], f'{name} has no window to shoot from'
    for post in laid['posts']:
        assert any(r['level'] == post['level'] and inside(r, post['x'], post['z']) for r in rooms), f'{name}: a post at {post} stands in no room'
        assert abs(math.hypot(post['outX'], post['outZ']) - 1) < .01
    for thing in laid['cover']:
        assert abs(thing['x']) < wide + 2 and abs(thing['z']) < deep + 2 and .4 <= thing['height'] < 3.5, f'{name}: {thing}'


def check_props():
    kinds = {}
    for entry in index['props']:
        corners = load(entry)
        kinds.setdefault(entry['kind'], []).append(entry['name'])
        real, box = entry['realSize'], corners.max((0, 1)) - corners.min((0, 1))
        for axis, found in zip('xz', box[[0, 2]]):
            assert found < real[axis] * 1.35 + .35, f"{entry['name']}: {found:.2f} m along {axis}, should be {real[axis]}"
        if real['y']: assert .75 < box[1] / real['y'] < 1.35, f"{entry['name']}: {box[1]:.2f} m high, should be {real['y']}"
        if entry['kind'] == 'sunflower': assert entry['triangles'] < 400
    wanted = [t['kind'] for t in village_map()['things']]
    for kind in set(wanted): assert len(kinds[kind]) >= (2 if wanted.count(kind) > 2 else 1), f'{kind}: too few variants'
    return kinds


def spread(vehicle, axis, *joints):
    """From where to where some joints of a vehicle reach along an axis."""
    ends = []
    for name in joints:
        at = vehicle.where(name)
        points = vehicle.parts[vehicle.joints[name].part].corners().reshape(-1, 3) @ at[:3, :3].T + at[:3, 3]
        ends += [points[:, axis].min(), points[:, axis].max()]
    return min(ends), max(ends)


def check_measurements():
    """The vehicles against the data sheets that their scripts name, to within three centimetres."""
    tank, carrier = build_vehicle('t72b3_regular'), build_vehicle('bmp2_regular')
    wheels = lambda v, last: v.where(f'wheel_left_{last}')[1, 3] - v.where('wheel_left_1')[1, 3]
    tracks = lambda v: np.ptp(spread(v, 0, 'track_left', 'track_right'))
    found = {
        'T-72B3 with its gun': (t72.BACK - spread(tank, 1, 'gun')[0], 9.53), 'T-72B3 hull': (t72.BACK - t72.FRONT, 6.86),
        'T-72B3 on the ground': (wheels(tank, 6), 4.27), 'T-72B3 over the tracks': (tracks(tank), 3.37),
        'T-72B3 turret roof': (tank.where('turret')[2, 3] + max(z for _, z in t72.PROFILE), 2.19),
        'BMP-2 hull': (np.ptp(spread(carrier, 1, 'hull')), 6.735), 'BMP-2 width': (np.ptp(spread(carrier, 0, 'hull')), 3.15),
        'BMP-2 on the ground': (wheels(carrier, 6), 3.60), 'BMP-2 over the tracks': (tracks(carrier), 2.55 + .30),
    }
    for what, (is_, should) in found.items(): assert abs(is_ - should) < .03, f'{what}: {is_:.3f} m, should be {should}'


def check_vehicle(name):
    """One vehicle in one look: sound parts on joints that hold together, standing on the ground, and the same in its files."""
    vehicle = build_vehicle(name)
    for joint in vehicle.joints.values(): assert vehicle.parts[joint.part].slots, f'{name}: nothing in {joint.part}'
    assert {joint.parent for joint in vehicle.joints.values()} <= vehicle.joints.keys() | {None}, name
    low = vehicle.corners()[..., 2].min()
    assert -.30 < low < .03, f'{name} stands {low:.2f} m above the ground'
    assert vehicle.triangle_count() <= FULL, f'{name}: {vehicle.triangle_count()} triangles'
    for part, m in vehicle.parts.items():
        for slot in m.slots:
            points, normals, uvs, triangles = m.joined(slot)
            assert slot in SLOTS, f'{name} {part}: unknown slot {slot}'
            check_shape(f'{name} {part} {slot}', points, normals, uvs, triangles)
    check_files(name, vehicle)
    return vehicle.triangle_count()


def check_shape(what, points, normals, uvs, triangles):
    assert np.isfinite(points).all() and np.isfinite(uvs).all(), what
    assert abs(np.linalg.norm(normals, axis=1) - 1).max() < .01, f'{what}: normals are not of length 1'
    a, b, c = (points[triangles[:, k]] for k in range(3))
    agree = (np.cross(b - a, c - a) * normals[triangles].sum(1)).sum(1) > -1e-6
    assert agree.mean() > .94, f'{what}: {1 - agree.mean():.0%} of the triangles face away from their normals'


def check_files(name, vehicle):
    """What the engine finds in pc/art/vehicles, put together by the list, must be the vehicle that the scripts draw, and as muddy."""
    look = json.loads((GARAGE / 'vehicles.json').read_text())['looks'][name]
    masks = {own: {kind: cv2.imread(str(GARAGE / file)) for kind, file in kinds.items()} for own, kinds in look['masks'].items()}
    for own, kinds in masks.items():
        for kind, picture in kinds.items(): assert picture.shape[:2] == ((2048, 2048) if own == 'body' else (1024, 1024)), (name, own, kind)
    parts = {part: (entry['masks'], read_glb(GARAGE / entry['file'])[1]) for part, entry in look['parts'].items()}
    assert look['joints'].keys() == vehicle.joints.keys(), name
    upright = np.array([(1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)])                    # from the axes of the scripts to those of the files
    places, height, mud = {}, [], []
    for own, joint in look['joints'].items():
        places[own] = (places[joint['parent']] if joint['parent'] else np.eye(4)) @ placed(joint['at'], joint['turn'])
        assert np.allclose(places[own], upright @ vehicle.where(own) @ upright.T, atol=.001), f'{name}: {own} stands elsewhere than in the scripts'
        pictures, slots = parts[joint['part']]
        assert len(slots) <= 4 and slots.keys() <= {'VehiclePaint', 'VehicleSteel', 'VehicleCloth', 'WoodDark'}, (name, own, slots.keys())
        found = np.concatenate([slot['POSITION'][slot['triangles']] for slot in slots.values()]).reshape(-1, 3)
        drawn = vehicle.parts[joint['part']].corners().reshape(-1, 3) @ upright[:3, :3].T
        for measure in (np.min, np.max, np.mean):
            assert np.allclose(measure(found, 0), measure(drawn, 0), atol=.001), f'{name}: the file of {joint["part"]} is older than the scripts'
        for slot, part in slots.items():
            check_shape(f'{name} {own} {slot}', part['POSITION'], part['NORMAL'], part['TEXCOORD_0'], part['triangles'])
            if slot != 'VehiclePaint' or pictures != 'body': continue
            across, down = (part['TEXCOORD_1'] / 65535 * 2047).round().astype(int).T
            height.append((part['POSITION'] @ places[own][:3, :3].T + places[own][:3, 3])[:, 1]); mud.append(masks['body']['mask'][down, across, 2])
    count = sum(len(slot['triangles']) for joint in look['joints'].values() for slot in parts[joint['part']][1].values())
    assert count == vehicle.triangle_count(), f'{name}: {count} triangles in the files'
    follows = np.corrcoef(np.concatenate(height), np.concatenate(mud))[0, 1]
    assert follows < -.6, f'{name}: mud does not get less with height ({follows:.2f}), so the second UV set and the mask do not match'


def placed(at, turn):
    """A place from a point and a quaternion x, y, z, w."""
    x, y, z, w = turn
    place = np.eye(4)
    place[0, :3] = 1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)
    place[1, :3] = 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)
    place[2, :3] = 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)
    place[:3, 3] = at
    return place


def check_vehicles():
    check_measurements()
    counts = {name: check_vehicle(name) for name in VEHICLES}
    garage = json.loads((GARAGE / 'vehicles.json').read_text())
    named = {'vehicles.json', garage['about']['netting']['file']}
    for look in garage['looks'].values():
        named |= {part['file'] for part in look['parts'].values()} | {file for kinds in look['masks'].values() for file in kinds.values()}
    assert named == {f.name for f in GARAGE.iterdir()}, f'vehicles.json and the folder do not agree: {named ^ {f.name for f in GARAGE.iterdir()}}'
    first, again = (build_vehicle('bmp2_worn').corners() for _ in range(2))
    assert np.array_equal(first, again), 'the same drawing must give the same vehicle'
    for name in ('turtle_shed', 'turtle_brushes'):                                              # nothing of the turret may stick out of the shed
        tank = build_vehicle(name)
        assert spread(tank, 2, 'turret', 'cupola')[1] < turtle_tank.HIGH and max(map(abs, spread(tank, 0, 'turret'))) < turtle_tank.OUT, name
    for name in ('t72b3_burnt', 'bmp2_burnt', 'turtle_burnt'):
        assert not any('TrackRubber' in m.slots for m in build_vehicle(name).parts.values()), f'{name} still has rubber'
    for look, *_ in T64_LOOKS.values():
        bare = t64bv(replace(look, dress=lambda tank: None))
        assert t64bv(look).triangle_count() > bare.triangle_count(), f'the crew of the T-64 {look.name} has added nothing'
    return counts


def main():
    check_slots()
    worst = check_textures()
    covers, reaches, nearest = check_village()
    costs, memory = check_finished()
    props = check_props()
    vehicles = check_vehicles()
    first, again = (VILLAGE[0]().finished('+z').corners() for _ in range(2))
    assert np.array_equal(first, again), 'the same drawing must give the same building'
    first, again = (FINISHED['khata']().models('+z') for _ in range(2))
    assert all(np.array_equal(first[layer].corners(), again[layer].corners()) for layer in first), 'the same seed must give the same second pass'
    files = [f for f in ART.rglob('*') if f.is_file()]
    total = sum(f.stat().st_size for f in files) / 1e6
    assert total < MOST_MEGABYTES, f'pc/art holds {total:.1f} MB'
    named = {ART / e['file'] for part in ('village', 'props') for e in index[part]}
    named |= {ART / layer['file'] for e in index['finished'] for layer in e['layers'].values()}
    assert named == set((ART / 'models').rglob('*.glb')), 'index.json and the folder do not agree'
    print(f"{len(listed['sets'])} texture sets, worst seam {worst:.2f}; {len(listed['slots'])} slots")
    print(f"{len(covers)} village buildings: cover {min(covers):.0%} to {max(covers):.0%}, stick out at most {max(reaches):.2f} m, "
          f"nearest two differ by {nearest:.2f} m on average")
    for name, (near, middle, far, size) in costs.items():
        print(f'{name}: {near} triangles near by, {middle} and {far} from afar, {size:.1f} MB of files')
    print(f'all buildings together: {memory:.0f} MB of pictures in graphics memory')
    print(f"{len(vehicles)} vehicles of up to {max(vehicles.values())} triangles")
    print(f"{sum(map(len, props.values()))} props of {len(props)} kinds; pc/art holds {total:.1f} MB: all fine")


if __name__ == '__main__': main()
