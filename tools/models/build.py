"""Rebuilds everything in pc/art: texture sets, models, and the lists that describe them.

Run:  python3 tools/models/build.py                      all of it, about five minutes
      python3 tools/models/build.py textures Shifer ...  only textures, or only the sets named
      python3 tools/models/build.py models               only models and pc/art/index.json
Needs numpy, scipy, opencv, bpy and gcc. Reads build/maps/village.json, which `node tools/export-maps.js` writes.
"""
import json
import math
import subprocess
import sys

import church
import crossroads  # noqa: F401 (adds its houses to FINISHED)
import finished  # noqa: F401
import landmarks
import materials
import props
from layers import FINISHED
from materials import ART
from village import DESIGNS

ROOT = ART.parent.parent
MAP = ROOT / 'build' / 'maps' / 'village.json'
VILLAGE = {**DESIGNS, 34: church.church, 35: landmarks.school, 42: landmarks.silo_bins, 43: landmarks.silo_tower}
ABOUT = {
    'axes': 'glTF: metres, y up, x right. Origin on the ground in the middle of the footprint.',
    'village': 'mapIndex is the place in `buildings` of build/maps/village.json. Put the model at that x, y, z and turn it clockwise, seen from above, by `turn`: '
               'its x then lies along size.x and its z along size.z. Nothing else to turn: `front` names the side of the model that faces the street.',
    'finished': 'mapIndex as above: these stand at the places that `village` leaves out. None if the building is not on this map. All files of '
                'one building have the same origin and stand at the same place. See docs/PC_VERSION.md.',
    'props': 'Front is +z, which is where a vehicle drives to. realSize is the true size in metres; the map draws things 1.6 times as large.',
}


def village_map():
    if not MAP.exists(): subprocess.run(['node', 'tools/export-maps.js', 'build/maps'], cwd=ROOT, check=True)
    return json.loads(MAP.read_text())


def roads_of(plan): return [road for road in (plan['mainRoad'], *plan['streets'], *plan['dirtRoads']) if road]


def front_of(place, roads):
    """The side of the plot that faces its street: towards the nearest point of any road that lies more before or behind it than beside it."""
    if place['kind'] == 'school': return '-x'                                # its long side, to the main road
    cos, sin, found = math.cos(place['turn']), math.sin(place['turn']), []
    for road in roads:
        for a, b in zip(road, road[1:]):
            run_x, run_z = b['x'] - a['x'], b['z'] - a['z']
            share = ((place['x'] - a['x']) * run_x + (place['z'] - a['z']) * run_z) / (run_x ** 2 + run_z ** 2)
            share = min(1, max(0, share))
            dx, dz = a['x'] + share * run_x - place['x'], a['z'] + share * run_z - place['z']
            beside, before = dx * cos + dz * sin, dz * cos - dx * sin
            if abs(before) > abs(beside): found.append((math.hypot(dx, dz), before))
    return '+z' if min(found)[1] > 0 else '-z'


def describe(mesh, path, **more):
    low, high = mesh.bounds()
    box = {'min': [low[0], low[2], -high[1]], 'max': [high[0], high[2], -low[1]]}
    return {'file': str(path.relative_to(ART)), 'triangles': mesh.triangle_count(),
            'bounds': {k: [round(float(v), 3) for v in p] for k, p in box.items()}, 'slots': mesh.slots, **more}


def build_village():
    """One model for each building of the map that has no finished one, no design twice."""
    plan, entries = village_map(), []
    roads = roads_of(plan)
    for number, make in sorted(VILLAGE.items()):
        place = plan['buildings'][number]
        front = front_of(place, roads)
        footprint = (place['size']['x'], place['size']['z'])
        assert make.kind == ('house' if place['kind'] == 'barn' else place['kind']), (number, make.kind, place['kind'])
        assert make.size == (footprint[::-1] if front == '-x' else footprint), (number, make.size, footprint)
        mesh = make().finished(front)
        mesh.name = f"SM_village_{number:02d}_{place['kind']}"
        path = ART / 'models' / 'village' / f'{mesh.name}.glb'
        mesh.save(path)
        entries.append(describe(mesh, path, mapIndex=number, kind=place['kind'], footprint=footprint, storeys=place['storeys'], front=front,
                                about=(make.about or '').strip()))
        print(f"{mesh.name}: {mesh.triangle_count()} triangles, {path.stat().st_size / 1e6:.2f} MB", flush=True)
    return entries


def build_props():
    """Things, fences, crops and trees."""
    entries = []
    for name, (make, more) in props.ALL.items():
        mesh = make()
        mesh.name = f'SM_{name}'
        path = ART / 'models' / 'props' / f'{mesh.name}.glb'
        mesh.save(path)
        entries.append(describe(mesh, path, name=name, **more))
        print(f"{mesh.name}: {mesh.triangle_count()} triangles, {path.stat().st_size / 1e6:.2f} MB", flush=True)
    return entries


def build_finished():
    """The buildings one can go into: a file for each layer, and a floor plan for the rules."""
    entries = []
    for name, make in FINISHED.items():
        h, folder, layers = make(), ART / 'models' / 'finished', {}
        for layer, mesh in h.models(make.front).items():
            mesh.name = f'SM_{name}_{layer}'
            path = folder / f'{mesh.name}.glb'
            mesh.save(path, compact=True)
            layers[layer] = describe(mesh, path)
        plan = folder / f'{name}_plan.json'
        plan.write_text(json.dumps(h.floor_plan(make.front), separators=(',', ':')) + '\n')
        entries.append({'name': name, 'mapIndex': make.place, 'kind': make.kind, 'footprint': make.size, 'storeys': make.storeys, 'front': make.front, 'about': make.about,
                        'plan': str(plan.relative_to(ART)), 'layers': layers})
        print(name, {layer: e['triangles'] for layer, e in layers.items()}, flush=True)
    return entries


def build_models():
    index = {'about': ABOUT, 'village': build_village(), 'finished': build_finished(), 'props': build_props()}
    kept = {ART / e['file'] for part in ('village', 'props') for e in index[part]}
    kept |= {ART / layer['file'] for e in index['finished'] for layer in e['layers'].values()}
    for old in (ART / 'models').rglob('*.glb'):
        if old not in kept: old.unlink()
    (ART / 'index.json').write_text(json.dumps(index, indent=1) + '\n')


def main(what='all', *names):
    if what in ('all', 'textures'): materials.write_all(names)
    if what in ('all', 'models'): build_models()
    total = sum(f.stat().st_size for f in ART.rglob('*') if f.is_file())
    print(f'pc/art holds {total / 1e6:.1f} MB')


if __name__ == '__main__': main(*sys.argv[1:])
