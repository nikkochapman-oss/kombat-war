"""Brings the vehicles into the game: pc/art/vehicles with a .glb for every part, the masks, and vehicles.json, which says how all of it goes together.

Run:  python3 tools/models/bake.py                       every vehicle in every look, some minutes each
      python3 tools/models/bake.py bmp2_worn             only what is named

A part has at most four surfaces instead of up to twenty slots. Its first UV set lays the tiling pictures of the kit on it in metres, its second
one lays every spot of the vehicle on a place of its own in the masks. The clean colour is in the corners.
Wheels and tracks are the same in all looks of a chassis, but for the fire: they are saved once and share one small mask.
"""
import json
import sys

import bpy
import bmesh
import cv2
import numpy as np
from mathutils import Matrix
from mathutils.bvhtree import BVHTree

import paint
from armour import GEAR
from materials import ART, SETS, SLOTS, tile_of
from mesh import save_dressed
from motor_pool import VEHICLES, build, finish_of
from paint import AS_IN_THE_KIT, CLOTH, PAINT, STEEL, Nodes, Weather, piece_colours, surface_of
from texkit import blur, noise, step

OUT = ART / 'vehicles'
FINE = {PAINT: 'MetalPainted', STEEL: 'RustySheet', CLOTH: 'Burlap'}                    # the tiling set that gives each surface its fine detail
BODY, SMALL = 2048, 1024                                            # pixels of the masks
SLIGHT, THIN = .06, .03                                             # metres: smaller or narrower pieces take the mask of the plate behind them
CHASSIS = {'t72b3': 't72', 'turtle': 't72', 'bmp2': 'bmp2'}
GEAR_FROM = {'t72': 't72b3_worn', 'bmp2': 'bmp2_worn'}              # the look whose wheels stand for all looks of a chassis


# ── The second UV set ──

class Spread:
    """Every piece of a group of parts laid out flat on one picture. Pieces that are too small or too thin for it borrow a spot from the nearest
    large one, and links of a track that are all the same share one place."""

    def __init__(self, vehicle, parts):
        self.vehicle, self.places, self._large, self._shared = vehicle, {}, [], {}
        first = {}
        for name, joint in vehicle.joints.items(): first.setdefault(joint.part, vehicle.where(name))
        small = []
        for part in parts:
            for slot in (s for s in vehicle.parts[part].slots if s not in AS_IN_THE_KIT):
                for i, piece in enumerate(vehicle.parts[part].pieces(slot)):
                    if not len(piece[3]): continue
                    points = piece[0] @ first[part][:3, :3].T + first[part][:3, 3]
                    entry = (part, slot, i), points, piece
                    if _is_slight(piece): small.append(entry)
                    elif part == 'track' and (key := (slot, piece[2].tobytes())) in self._shared: self._shared[key].append(entry[0])
                    else:
                        self._large.append(entry)
                        self._shared[(slot, piece[2].tobytes()) if part == 'track' else entry[0]] = [entry[0]]
        self.mesh = self._unfold()
        self._read_back()
        self._borrow(small)

    def _unfold(self):
        """One Blender mesh of all large pieces, each of its triangles numbered, unfolded and packed."""
        points = np.concatenate([p for _, p, _ in self._large])
        starts = np.cumsum([0] + [len(p) for _, p, _ in self._large])
        triangles = np.concatenate([piece[3] + start for (_, _, piece), start in zip(self._large, starts)])
        mesh = bpy.data.meshes.new('spread')
        mesh.from_pydata(points.tolist(), [], triangles.tolist())
        mesh.attributes.new('number', 'INT', 'FACE').data.foreach_set('value', np.arange(len(triangles)))
        self.slots = sorted({slot for (_, slot, _), *_ in self._large})
        mesh.polygons.foreach_set('material_index', np.concatenate([np.full(len(piece[3]), self.slots.index(slot))
                                                                    for (_, slot, _), _, piece in self._large]))
        for slot in self.slots: mesh.materials.append(None)
        shape = bmesh.new()
        shape.from_mesh(mesh)
        bmesh.ops.remove_doubles(shape, verts=shape.verts, dist=1e-4)
        shape.to_mesh(mesh)
        shape.free()
        self.body = bpy.data.objects.new('spread', mesh)
        bpy.context.scene.collection.objects.link(self.body)
        bpy.context.view_layer.objects.active = self.body
        self.body.select_set(True)
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=.0008, area_weight=0, correct_aspect=False, scale_to_bounds=False)
        bpy.ops.uv.pack_islands(rotate=True, margin_method='FRACTION', margin=.0010, shape_method='AABB')
        bpy.ops.object.mode_set(mode='OBJECT')
        mesh.set_sharp_from_angle(angle=.66)
        return mesh

    def _read_back(self):
        """The spots of every large piece, corner by corner of its triangles."""
        numbers = np.empty(len(self.mesh.polygons), int)
        self.mesh.attributes['number'].data.foreach_get('value', numbers)
        spots = np.empty(len(self.mesh.loops) * 2)
        self.mesh.uv_layers[0].data.foreach_get('uv', spots)
        loops = np.array([p.loop_indices[:] for p in self.mesh.polygons])
        count = sum(len(piece[3]) for *_, piece in self._large)
        all_spots = np.full((count, 3, 2), np.nan)
        corner_of = np.array([v.co for v in self.mesh.vertices])[np.array([p.vertices[:] for p in self.mesh.polygons])]
        self._places = np.full((count, 3, 3), np.nan)
        all_spots[numbers], self._places[numbers] = spots.reshape(-1, 2)[loops], corner_of
        start = 0
        for key, points, piece in self._large:
            wanted, found, there = points[piece[3]], all_spots[start:start + len(piece[3])], self._places[start:start + len(piece[3])]
            near = np.linalg.norm(wanted[:, :, None] - there[:, None], axis=3).argmin(2)                    # Blender may have begun at another corner
            spots_ = np.take_along_axis(found, near[..., None], 1)
            gone = np.isnan(spots_).any((1, 2))
            if gone.any(): spots_[gone] = spots_[~gone].mean((0, 1)) if not gone.all() else .5              # slivers that Blender has dropped
            for twin in self._shared[(key[1], piece[2].tobytes()) if key[0] == 'track' else key]: self.places[twin] = spots_
            start += len(piece[3])
        side, other = (all_spots[:, k] - all_spots[:, 0] for k in (1, 2))
        self.filled = np.nansum(np.abs(side[:, 0] * other[:, 1] - side[:, 1] * other[:, 0])) / 2
        self._all_spots = all_spots

    def _borrow(self, small):
        """Gives each small piece one spot: the one on the nearest large piece."""
        known = ~np.isnan(self._places).any((1, 2))
        places, spots = self._places[known], self._all_spots[known]
        tree = BVHTree.FromPolygons(places.reshape(-1, 3).tolist(), np.arange(len(places) * 3).reshape(-1, 3).tolist())
        for key, points, piece in small:
            near, _, number, _ = tree.find_nearest(points.mean(0))
            away = np.linalg.norm(places[number] - np.array(near), axis=1)
            share = 1 / np.maximum(away, 1e-4)
            self.places[key] = np.broadcast_to((spots[number] * (share / share.sum())[:, None]).sum(0), (len(piece[3]), 3, 2))


def _is_slight(piece):
    points, _, _, triangles = piece
    a, b, c = (points[triangles[:, k]] for k in range(3))
    long = np.linalg.norm(np.ptp(points, axis=0))
    return long < SLIGHT or np.linalg.norm(np.cross(b - a, c - a), axis=1).sum() / 2 / long < THIN


# ── The masks ──

def bake(spread, finish, pixels, turns, camouflaged):
    """The masks as pixels in the order mud, dust, stains, worn edges, and the camouflage or None."""
    def shader(channels):
        for i, slot in enumerate(spread.slots):
            m = bpy.data.materials.new(slot)
            m.use_nodes = True
            n = Nodes(m.node_tree)
            for node in list(m.node_tree.nodes):
                if node.type == 'BSDF_PRINCIPLED': m.node_tree.nodes.remove(node)
            out = next(node for node in m.node_tree.nodes if node.type == 'OUTPUT_MATERIAL')
            n.give(out.inputs['Surface'], n.new('Emission', n.new('CombineColor', *channels(n, slot)), 1.0))
            picture = m.node_tree.nodes.new('ShaderNodeTexImage')
            picture.image, m.node_tree.nodes.active = image, picture
            spread.mesh.materials[i] = m
        bpy.ops.object.bake(type='EMIT', margin=6, margin_type='EXTEND')
        found = np.empty(pixels * pixels * 4, np.float32)
        image.pixels.foreach_get(found)
        return found.reshape(pixels, pixels, 4)[::-1, :, :3]
    image = bpy.data.images.new('mask', pixels, pixels, float_buffer=True, is_data=True)
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.samples, scene.cycles.use_denoising = 'CYCLES', 2, False
    front = shader(lambda n, slot: paint.masks(n, slot, finish, turns)[:3])
    back = shader(lambda n, slot: (paint.masks(n, slot, finish, turns)[3], paint.camouflage(n, slot) if camouflaged else 0, 0))
    bpy.data.images.remove(image)
    return np.dstack([front, back[..., 0]]), back[..., 1] if camouflaged else None


def write_masks(name, mask, pattern):
    """Mud, dust and stains as the red, green and blue of one picture, worn edges and camouflage as grey ones. Returns the file names by kind.
    As JPEG they take a quarter of the space of one picture with four channels, which only PNG could hold."""
    pictures = {'mask': (f'T_{name}_Mask.jpg', mask[..., (2, 1, 0)]), 'edges': (f'T_{name}_Edges.jpg', mask[..., 3])}
    if pattern is not None: pictures['camouflage'] = f'T_{name}_Camouflage.png', pattern
    for file, picture in pictures.values():
        cv2.imwrite(str(OUT / file), (picture.clip(0, 1) * 255 + .5).astype(np.uint8),
                    [cv2.IMWRITE_JPEG_QUALITY, 80, cv2.IMWRITE_JPEG_SAMPLING_FACTOR, cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444])
    return {kind: file for kind, (file, _) in pictures.items()}


# ── The parts ──

def dressed(m, finish, spread, name):
    """A part with its slots merged: [(surface, positions, normals, UVs, triangles, second UVs, colours)]."""
    gathered = {}
    for slot in m.slots:
        kit = slot in AS_IN_THE_KIT
        surface = 'WoodDark' if kit else surface_of(slot)
        scale = tile_of(slot) / SETS[SLOTS[surface].set if kit else FINE[surface]][1]
        colours, start = None if kit else piece_colours(m, slot, finish), 0
        for i, (points, normals, uvs, triangles) in enumerate(m.pieces(slot)):
            colour = np.ones((len(points), 4)) if kit else colours[start:start + len(points)]
            start += len(points)
            if not len(triangles): continue
            spots = np.zeros((len(triangles), 3, 2)) if kit else spread.places[name, slot, i]
            corners = triangles.ravel()
            rows = np.hstack([points[corners], normals[corners], uvs[corners] * scale, spots.reshape(-1, 2) * (1, -1) + (0, 1), colour[corners]])
            gathered.setdefault(surface, []).append(rows)
    done = []
    for surface, rows in sorted(gathered.items()):
        rows, number = np.unique(np.concatenate(rows).round(5), axis=0, return_inverse=True)
        done.append((surface, rows[:, :3], rows[:, 3:6], rows[:, 6:8], number.reshape(-1, 3), rows[:, 8:10], rows[:, 10:]))
    return done


def _in_gltf(place):
    """A place in the axes of the files: x to the left of the vehicle, y up, z forward. As a point and a turn (quaternion x, y, z, w)."""
    change = np.array([(1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)], float)
    point, turn, _ = Matrix((change @ place @ change.T).tolist()).decompose()
    return {'at': [round(v, 5) for v in point], 'turn': [round(v, 6) for v in (turn.x, turn.y, turn.z, turn.w)]}


def bring(name, about):
    """Writes everything of one look."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    vehicle, finish, chassis = build(name), finish_of(name), CHASSIS[name.split('_')[0]]
    used = {joint.part for joint in vehicle.joints.values()}
    body = Spread(vehicle, sorted(used - set(GEAR)))
    pictures = {'body': write_masks(name, *bake(body, finish, BODY, False, len(finish.paint) == 3)),
                'gear': {kind: f'T_{chassis}_Gear_{kind.title()}.jpg' for kind in ('mask', 'edges')}}
    files = {}
    for part in sorted(used - set(GEAR)):
        files[part] = {'file': f'SM_{name}_{part}.glb', 'masks': 'body'}
        save_dressed(OUT / files[part]['file'], f'SM_{name}_{part}', dressed(vehicle.parts[part], finish, body, part))
    end = '_burnt' if finish.burnt else ''
    for part in sorted(used & set(GEAR)): files[part] = {'file': f'SM_{chassis}_{part}{end}.glb', 'masks': 'gear'}
    weather = Weather.of(finish)
    about[name] = {
        'parts': files, 'masks': pictures,
        'joints': {own: {'part': joint.part, 'parent': joint.parent, **_in_gltf(joint.place)} for own, joint in vehicle.joints.items()},
        'numbers': {'mudHeight': weather.mud, 'mudWet': weather.wet, 'dust': weather.dust},
        'dustColour': weather.dust_colour, 'stainColour': weather.stain_colour,
        'triangles': vehicle.triangle_count(),
    }
    if len(finish.paint) == 3:
        about[name]['camouflageSteps'] = dict(zip(('pale', 'black'), (step.round(3).tolist() for step in paint.camouflage_steps(finish.paint))))
    print(f'{name}: {body.filled:.0%} of the mask used', flush=True)


def bring_gear(chassis):
    """The wheels and tracks of a chassis, whole and burnt, and their mask."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    whole, burnt = build(GEAR_FROM[chassis]), build(GEAR_FROM[chassis].replace('worn', 'burnt'))
    spread = Spread(whole, GEAR)
    write_masks(f'{chassis}_Gear', *bake(spread, finish_of(GEAR_FROM[chassis]), SMALL, True, False))
    for vehicle, look, end in ((whole, GEAR_FROM[chassis], ''), (burnt, GEAR_FROM[chassis].replace('worn', 'burnt'), '_burnt')):
        for part in GEAR:
            own = f'SM_{chassis}_{part}{end}'
            save_dressed(OUT / f'{own}.glb', own, dressed(vehicle.parts[part], finish_of(look), spread, part))
    print(f'{chassis}: {spread.filled:.0%} of the mask used', flush=True)


NETTING = .8                                                        # metres that the picture of the holes in a net covers


def write_netting(size=512):
    """Strips of cloth knotted into a net: black where there is a hole, grey for the green strips and white for the pale ones. It tiles."""
    cloth = blur(step(noise(size, 71, 10, .9), -.32, -.18), .8) * (.6 + .4 * step(noise(size, 72, 4, 1.2), .2, .3))
    cv2.imwrite(str(OUT / 'T_Netting.png'), (cloth * 255 + .5).astype(np.uint8))


ABOUT = {
    'axes': 'glTF: metres, x to the left of the vehicle, y up, z forward. Each part is built round its own joint. '
            '`at` and `turn` (quaternion x, y, z, w) place a joint in its parent.',
    'netting': {'file': 'T_Netting.png', 'tile': NETTING},
    'fine': {surface: {'set': name, 'tile': SETS[name][1]} for surface, name in FINE.items()},
    'mudColour': Weather.mud_colour, 'primer': paint.linear(paint.PRIMER), 'bareSteel': paint.linear(paint.BARE),
    'surfaces': 'VehiclePaint, VehicleSteel, VehicleCloth: see docs/PC_VEHICLES.md. WoodDark is the slot of that name in materials.json.',
}


def main(*wanted):
    OUT.mkdir(parents=True, exist_ok=True)
    write_netting()
    path = OUT / 'vehicles.json'
    looks = json.loads(path.read_text())['looks'] if path.exists() else {}
    for chassis in sorted({CHASSIS[name.split('_')[0]] for name in wanted or VEHICLES}): bring_gear(chassis)
    for name in wanted or VEHICLES: bring(name, looks)
    path.write_text(json.dumps({'about': ABOUT, 'looks': {name: looks[name] for name in VEHICLES if name in looks}}, indent=1) + '\n')


if __name__ == '__main__': main(*sys.argv[1:])
