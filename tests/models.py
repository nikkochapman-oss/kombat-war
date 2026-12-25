"""Checks the building kit without rendering. Run: python3 tests/models.py   (needs `pip install bpy`)"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent / 'tools' / 'models'))
import bpy
from buildings import TYPES, Building, Palette, different, looks
from church import Church

for name, make in TYPES.items():
    assert make(5) == make(5), f'{name}: the same seed must give the same building'
    for seed in range(300):
        for hit in (False, True):
            spec = make(seed, hit)
            front = ''.join(spec.front)
            assert ('x' in front) == hit and ('d' in front or 'g' in front), (name, seed, hit, spec.front)
            assert len({len(p) for p in spec.front + spec.back}) == 1, (name, seed, spec.front, spec.back)

wanted = [(name, i % 3 == 0) for name in TYPES for i in range(12)]
specs = [spec for spec, _ in different(wanted, 1)]
assert len({looks(s) for s in specs}) == len(wanted), 'two buildings look the same'

for name in TYPES:                                     # every type can really be built, intact and hit
    for hit in (False, True):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        building = Building(TYPES[name](3, hit), Palette(), seed=3)
        assert all(len(o.data.polygons) for o in building.parts), f'{name}: a part has no surface'
        high = max((o.matrix_world @ v.co).z for o in building.parts for v in o.data.vertices)
        assert high >= building.spec.height, f'{name}: shorter than its walls'

names = {}
for hit in (False, True):                              # the church fits its place on the map, and a hit changes only what was hit
    bpy.ops.wm.read_factory_settings(use_empty=True)
    church = Church(Palette(), hit=hit)
    bpy.context.view_layer.update()
    corners = [o.matrix_world @ v.co for o in church.parts for v in o.data.vertices]
    walls = [o.matrix_world @ v.co for o in church.parts if 'arm end' in o.name or 'apse 3' in o.name for v in o.data.vertices]
    assert abs(max(p.x for p in walls) - 5) < .05 and abs(min(p.x for p in walls) + 5) < .05, 'the church is not 10 m wide'
    assert abs(max(p.y for p in walls) - 8.6) < .05, 'the altar end is not where the map has it'
    if not hit: assert -10.8 < min(p.y for p in corners) and max(p.x for p in corners) < 5.7, 'the church reaches past its place'
    assert all(len(o.data.polygons) for o in church.parts), 'a part of the church has no surface'
    names[hit] = {o.name.split(' ', 2 if hit else 1)[-1].split('.0')[0] for o in church.parts}
assert {'nave right breached', 'dome ribs', 'splinter marks'} <= names[True] - names[False]
assert names[False] - names[True] <= {'nave right'}, names[False] - names[True]

print(f'building kit: {len(TYPES)} types, {len(wanted)} different buildings, plus the church, all fine')
