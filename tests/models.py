"""Checks the building kit without rendering. Run: python3 tests/models.py   (needs `pip install bpy`)"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent.parent / 'tools' / 'models'))
import bpy
from buildings import TYPES, Building, Palette, different, looks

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
print(f'building kit: {len(TYPES)} types, {len(wanted)} different buildings, all fine')
