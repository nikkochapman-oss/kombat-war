"""Checks everything in pc/art as an engine will find it: texture sets, materials.json, index.json and every model file.

Run:  python3 tests/models.py        after python3 tools/models/build.py; needs numpy, opencv and bpy, no rendering
"""
import json
import math
import sys
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).parent.parent
sys.path.insert(0, str(ROOT / 'tools' / 'models'))
import cv2
import numpy as np

from build import VILLAGE, front_of, roads_of, village_map
from finished import FINISHED
from materials import ART, ATLASES, BLENDED, SETS, SHEETS, SLOTS
from mesh import read_glb

MOST_MEGABYTES = 115
# What one finished building may cost, for a house of one storey and for a large one: triangles from near by, from about 60 m and from about
# 150 m, materials in one file, and megabytes of graphics memory for all the pictures it uses, most of which other buildings share.
TRIANGLES = {1: (75_000, 30_000, 10_000), 2: (130_000, 30_000, 10_000)}
MATERIALS, FAR_MATERIALS, PICTURE_MEGABYTES = 45, 35, 150
LEAST_COVER, FAR_OUT = .80, .60                 # share of the footprint that is built over; metres that solid parts may stick out
CELL = .25                                      # metres of one cell in the plans drawn from above
# what lies higher than this is a floor or a roof: a burnt-out room counts, the paving round it does not
FLOOR = .30
HEADROOM = .55                                 # what may stand up above the walls of a storey, such as rafters fallen across them
KNEE, HEAD = .40, 2.0                           # solid is what stands between these heights; steps are lower, eaves and gutters higher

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
            agree = (np.cross(b - a, c - a) * normals[triangles].sum(1)).sum(1) > -1e-7
            assert agree.mean() > .97, f'{name} {slot}: {1 - agree.mean():.0%} of the triangles face away from their normals'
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
    assert .55 < ratio < 1.7, f'{name} {slot}: the texture is drawn at {ratio:.2f} times its true area'


def plan(corners, size, from_height, to_height=1e9, margin=0.0):
    """Heights seen from above: for every cell the highest triangle that reaches into the slice between two heights."""
    keep = (corners[..., 1].max(1) > from_height) & (corners[..., 1].min(1) < to_height)
    flat, tops = corners[keep][..., [0, 2]], corners[keep][..., 1].max(1)
    wide, deep = (round((s + 2 * margin) / CELL) for s in size)
    picture = np.zeros((deep, wide), np.float32)
    places = ((flat + np.array(size) / 2 + margin) / CELL * 16).round().astype(np.int32)
    for k in np.argsort(tops): cv2.fillConvexPoly(picture, places[k], float(tops[k]), cv2.LINE_8, 4)
    return picture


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
    costs, places = {}, village_map()['buildings']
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
        memory = picture_megabytes({slot for e in layers.values() for slot in e['slots']})
        assert memory <= PICTURE_MEGABYTES, f'{name}: {memory:.0f} MB of pictures'
        whole = np.concatenate([corners[layer] for layer in near])
        cover = (plan(whole, entry['footprint'], FLOOR) > 0).mean()
        assert cover >= LEAST_COVER, f'{name} covers only {cover:.0%} of its footprint'
        far = plan(corners['far2'], entry['footprint'], .8), plan(whole, entry['footprint'], .8)
        assert np.abs(far[0] - far[1]).mean() < .45, f'{name}: from far away it is another building'
        laid = json.loads((ART / entry['plan']).read_text())
        check_floor_plan(name, entry, laid)
        check_lifting(name, entry['storeys'], laid['rooms'], corners)
        costs[name] = (*found, memory)
    return costs


def check_lifting(name, storeys, rooms, corners):
    """Somebody on one floor is seen from above once the layers over him are gone: nothing of his own storey may rise above its walls."""
    for level in range(storeys):
        above = [r['floor'] for r in rooms if r['level'] == level + 1]
        ceiling = min(above) if above else max(r['floor'] + r['high'] for r in rooms if r['level'] == level and r['high'] < 6)
        for layer in (f'storey{level}', f'storey{level}_marks'):
            top = corners[layer][..., 1].max() if layer in corners else 0
            assert top < ceiling + HEADROOM, f'{name}: something in {layer} reaches up to {top:.2f} m, its walls end at {ceiling:.2f} m'


def inside(room, x, z, margin=.0):
    xs, zs = zip(*room['outline'])
    return min(xs) - margin < x < max(xs) + margin and min(zs) - margin < z < max(zs) + margin


def check_floor_plan(name, entry, laid):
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
    for a, b in combinations(range(len(rooms)), 2):                                 # stairs join what lies over each other
        if rooms[a]['name'] == rooms[b]['name'] == 'corridor': joined[a].add(b); joined[b].add(a)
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


def main():
    check_slots()
    worst = check_textures()
    covers, reaches, nearest = check_village()
    costs = check_finished()
    props = check_props()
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
    for name, (near, middle, far, memory) in costs.items():
        print(f'{name}: {near} triangles near by, {middle} and {far} from afar, {memory:.0f} MB of pictures')
    print(f"{sum(map(len, props.values()))} props of {len(props)} kinds; pc/art holds {total:.1f} MB: all fine")


if __name__ == '__main__': main()
