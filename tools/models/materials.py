"""The list of texture sets and material slots, and the writer of pc/art/textures and pc/art/materials.json.

A texture set is three pictures: T_<Set>_BC.jpg (colour), T_<Set>_N.jpg (normal, DirectX) and T_<Set>_ORM.jpg (occlusion,
roughness, metal). Some have a fourth in grey: _T, where the slot's tint applies, or _O, opacity.
A slot is what a model names: a texture set with a tint and a few numbers. Many slots share one set.
"""
import json
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

import cv2

import foliage
import grounds
import marks
import surfaces

ART = Path(__file__).parent.parent.parent / 'pc' / 'art'
TEXTURES = ART / 'textures'

SETS = {                                                            # name: (maker, metres one picture covers)
    'Plaster': (surfaces.plaster, 4.0), 'PlasterFlaked': (surfaces.plaster_flaked, 4.0), 'PlasterBroken': (surfaces.broken_plaster, 3.12),
    'PlasterInside': (surfaces.inside_plaster, 2.0), 'BrickRed': (surfaces.red_brick, 3.12), 'BrickSilicate': (surfaces.silicate_brick, 3.12),
    'Burnt': (surfaces.burnt_wall, 3.12), 'WoodGrey': (surfaces.grey_planks, 1.8), 'WoodPainted': (surfaces.painted_planks, 1.8), 'WoodSound': (surfaces.sound_paint, 1.8),
    'FloorBoards': (surfaces.floor_boards, 1.8), 'Linoleum': (surfaces.linoleum, 2.0), 'Shifer': (surfaces.cement_sheet, 4.5), 'RustySheet': (surfaces.rusty_sheet, 6.0),
    'MetalPainted': (surfaces.painted_metal, 3.0), 'ClayTile': (surfaces.clay_tiles, 2.4), 'Concrete': (surfaces.concrete, 4.0),
    'Glass': (surfaces.glass, 1.0), 'Gilt': (surfaces.gilding, 2.0), 'Burlap': (surfaces.burlap, 1.0), 'Bark': (surfaces.bark, 1.0),
    'Rubble': (surfaces.rubble, 2.0), 'Debris': (surfaces.debris, 1.6), 'Straw': (surfaces.straw, 1.2),
    'GrassDry': (grounds.dry_grass, 4.0), 'DirtRoad': (grounds.dirt_road, 5.0), 'Asphalt': (grounds.asphalt, 5.0),
    'Ploughed': (grounds.ploughed, 4.0), 'Stubble': (grounds.stubble, 4.0), 'GardenSoil': (grounds.garden, 3.0),
    'LeavesPoplar': (foliage.poplar_leaves, 1.0), 'LeavesApple': (foliage.apple_leaves, 1.0),
    'Sunflower': (foliage.sunflower, 1.0), 'Grasses': (foliage.grasses, 1.0),
    'Mud': (grounds.mud, 5.0), 'LeavesVine': (foliage.vine_leaves, 1.0), 'Weeds': (foliage.weeds, 1.0), 'Litter': (foliage.leaf_litter, 1.0),
    'GrassesDull': (foliage.dull_grasses, 1.0),
    'Netting': (marks.netting, 2.4), 'Stains': (marks.stains, 1.0), 'Pane': (marks.pane, 1.0), 'Papers': (marks.papers, 1.0),
    'Mosaic': (marks.mosaic, 1.0),
}
# cut-out sheets: they do not tile, their UVs run from 0 to 1
SHEETS = 'LeavesPoplar', 'LeavesApple', 'Sunflower', 'Grasses', 'GrassesDull', 'LeavesVine', 'Weeds', 'Litter', 'Netting'
BLENDED = 'Stains', 'Pane'                                          # see-through by degrees
ATLASES = 'Papers', 'Mosaic', 'Stains'                              # many pictures on one sheet: parts are cut out by their UVs


@dataclass(frozen=True)
class Slot:
    set: str
    tint: str = '#ffffff'
    rough: float = 1.0
    two_sided: bool = False


def _tinted(prefix, base, colours, **more): return {f'{prefix}_{name}': Slot(base, tint, **more) for name, tint in colours.items()}


LIME = {'White': '#fffdf6', 'Blue': '#b9d3df', 'Ochre': '#ecc98c', 'Green': '#c3d6b4', 'Rose': '#e8bfa6', 'Grey': '#d3d0c8'}
PAINT = {'White': '#fbfaf5', 'Blue': '#4f8fb8', 'Green': '#5a8f63', 'Brown': '#75503c', 'Turquoise': '#58a49c', 'Red': '#a64432', 'Grey': '#9b9e9c',
         'Yellow': '#d9ae4a', 'Sky': '#a5cbdc', 'Faded': '#7f9aa6', 'Spring': '#55ad62'}
METAL = {'Green': '#4c7a58', 'Red': '#98402f', 'Blue': '#44719b', 'Brown': '#6d4a38', 'Grey': '#a6a9a8', 'White': '#f0efe9', 'Yellow': '#d9a92e',
         'Olive': '#6c7048', 'Sand': '#b9a77c', 'Black': '#3a3a3a'}

SLOTS = {
    **_tinted('Plaster', 'Plaster', LIME), **_tinted('PlasterFlaked', 'PlasterFlaked', LIME), **_tinted('PlasterBroken', 'PlasterBroken', LIME),
    'PlasterInside': Slot('PlasterInside'), 'PlasterInside_Green': Slot('PlasterInside', '#c9d8b8'), 'PlasterInside_Blue': Slot('PlasterInside',
            '#c2d6de'),
    'BrickRed': Slot('BrickRed'), 'BrickRed_Dark': Slot('BrickRed',
                                                        '#c9b5ab'), 'BrickSilicate': Slot('BrickSilicate'),
                                                        'BrickSilicate_Warm': Slot('BrickSilicate', '#f7e6cb'),
    'Burnt': Slot('Burnt'), 'WoodGrey': Slot('WoodGrey'), 'WoodBrown': Slot('WoodGrey', '#c49a70'), 'WoodDark': Slot('WoodGrey',
            '#8c7966'), 'WoodCharred': Slot('WoodGrey', '#35302c'),
    **_tinted('Wood', 'WoodPainted', PAINT), 'WoodSound': Slot('WoodSound', PAINT['White']), 'FloorBoards': Slot('FloorBoards', '#8f7062'),
    **_tinted('FloorBoards', 'FloorBoards', {'Ochre': '#bfa47c', 'Brown': '#80735c', 'Grey': '#b0ada4'}),
    'Linoleum': Slot('Linoleum', '#d2c7b1'), **_tinted('Linoleum', 'Linoleum', {'Green': '#a9b3a2', 'Brown': '#b59c8a'}),
    'Shifer': Slot('Shifer', two_sided=True), 'Shifer_Dark': Slot('Shifer', '#c2beb6', two_sided=True), 'Shifer_Mossy': Slot('Shifer', '#8f957f', two_sided=True), 'Shifer_Red': Slot('Shifer', '#d08a72',
            two_sided=True),
    'RustySheet': Slot('RustySheet', two_sided=True), 'Rust': Slot('RustySheet', '#a07a68', 1.3, True),
    **_tinted('Metal', 'MetalPainted', METAL, two_sided=True), 'ClayTile': Slot('ClayTile', '#dcdedf',
            two_sided=True), 'ClayTile_Dark': Slot('ClayTile', '#b3a9a3', two_sided=True),
    'Concrete': Slot('Concrete'), 'Concrete_Dark': Slot('Concrete', '#9a968f'), 'Roofing': Slot('Concrete', '#5a5855'), 'Rubber': Slot('Concrete',
            '#33302e'),
    'Glass': Slot('Glass'), 'Gilt': Slot('Gilt'), 'Burlap': Slot('Burlap'), 'Bark': Slot('Bark'), 'Bark_Pale': Slot('Bark',
            '#e8e2d4'), 'LogEnd': Slot('WoodGrey', '#ecd0a0'),
    'Rubble': Slot('Rubble'), 'Straw': Slot('Straw', '#b0b4d0', two_sided=True), 'Tarp_Blue': Slot('PlasterInside', '#4677b5', .55,
            True), 'Tarp_Olive': Slot('PlasterInside', '#74764f', .8, True),
    'GrassDry': Slot('GrassDry'), 'DirtRoad': Slot('DirtRoad'), 'Asphalt': Slot('Asphalt'), 'Ploughed': Slot('Ploughed'), 'Stubble': Slot('Stubble'), 'GardenSoil': Slot('GardenSoil'),
    **{name: Slot(name, two_sided=True) for name in SHEETS},
    'Stains': Slot('Stains'), 'Pane': Slot('Pane', two_sided=True), 'Papers': Slot('Papers'), 'Mosaic': Slot('Mosaic'),
    'MudGround': Slot('Mud'), 'Turf': Slot('GrassDry', '#97a285'), 'Asphalt_Dark': Slot('Asphalt', '#a39d94'),
    'Debris': Slot('Debris'), 'BrickSilicate_Old': Slot('BrickSilicate', '#fbf0dd'),
    'Burlap_Grey': Slot('Burlap', '#ccd6ee'), 'LeavesBirch': Slot('LeavesPoplar', '#dccda4', two_sided=True),
    'LeavesDull': Slot('LeavesApple', '#c5bb94', two_sided=True),
    **_tinted('Cloth', 'PlasterInside', {'White': '#efeae0', 'Red': '#94524a', 'Blue': '#7f95a8', 'Green': '#6f7a58'}, two_sided=True),
    'PlasterInside_Rose': Slot('PlasterInside', '#dcb9a4'), 'PlasterInside_Ochre': Slot('PlasterInside', '#dcc08c'),
    # vehicles
    'Armour': Slot('MetalPainted', '#4f5a3c'), 'ArmourOther': Slot('MetalPainted', '#7b7350'), 'ArmourInside': Slot('MetalPainted', '#33372b'),
    'TrackSteel': Slot('RustySheet', '#6f6660'), 'BareSteel': Slot('RustySheet', '#55504c'), 'Cage': Slot('RustySheet', '#5b4a40', two_sided=True),
    'TrackRubber': Slot('Concrete', '#2b2927'), 'Skirt': Slot('Concrete', '#34332f', two_sided=True),
    'PaintedRubber': Slot('Concrete', '#4a5439', two_sided=True),
    'Canvas': Slot('Burlap', '#6b6a4c', two_sided=True), 'GunCover': Slot('Burlap', '#4c5545', two_sided=True),
    'Lens': Slot('Glass'), 'Net': Slot('Burlap', '#66703f', two_sided=True), 'WhitePaint': Slot('MetalPainted', '#e6e3da'),
    'Mud': Slot('GardenSoil', '#cdb79a'),
    'Pouch': Slot('Burlap', '#8d9a8e'), 'Strap': Slot('Burlap', '#4b4c36', two_sided=True), 'LampRed': Slot('Glass', '#8a1c14'),
    'Canister': Slot('MetalPainted', '#59614a'),
    'ShedRust': Slot('RustySheet', '#8a6a55'), 'ShedPrimer': Slot('MetalPainted', '#6b3b2e'), 'ShedGrey': Slot('MetalPainted', '#7c7f7c'),
    'ShedBlue': Slot('MetalPainted', '#3f6f80'), 'ShedGreen': Slot('MetalPainted', '#4f5a48'),
}


# ── Writing ──

QUALITY = range(86, 64, -4)
BUDGET = {'BC': .32, 'N': .25, 'ORM': .20, 'T': .16, 'O': .30}       # bytes for each pixel, at most: this is what keeps pc/art small


def _write(name, kind, picture):
    """Saves one picture as JPEG, as good as its budget allows. One too busy for its size is better sharp at half the size than smeared."""
    if kind in ('ORM', 'T') and len(picture) > 1024: picture = _halved(picture)
    data, quality = _packed(kind, picture)
    if data is None: picture = _halved(picture); data, quality = _packed(kind, picture, 2)
    (TEXTURES / file_name(name, kind)).write_bytes(data)
    return f'{name}_{kind} {len(picture)} px, quality {quality}, {len(data) / 1e6:.2f} MB'


def _halved(picture): return cv2.resize(picture, None, fx=.5, fy=.5, interpolation=cv2.INTER_AREA)


def _packed(kind, picture, allowance=1):
    """The picture as a JPEG file within its budget, or None."""
    detail = cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444 if kind in ('N', 'ORM') else cv2.IMWRITE_JPEG_SAMPLING_FACTOR_420
    for quality in QUALITY:
        settings = [cv2.IMWRITE_JPEG_QUALITY, quality, cv2.IMWRITE_JPEG_SAMPLING_FACTOR, detail, cv2.IMWRITE_JPEG_OPTIMIZE, 1]
        _, data = cv2.imencode('.jpg', picture if picture.ndim == 2 else picture[..., ::-1], settings)
        if len(data) <= BUDGET[kind] * allowance * picture.shape[0] * picture.shape[1]: return data, quality
    return (data, quality) if allowance > 1 else (None, None)


def file_name(name, kind): return f'T_{name}_{kind}.jpg'


def make_set(name):
    """Draws one texture set and saves its pictures."""
    made = SETS[name][0]()
    surface, opacity = made if isinstance(made, tuple) else (made, None)
    pictures = dict(zip(('BC', 'N', 'ORM'), surface.finished()))
    for kind, share in (('T', surface.tint), ('O', opacity)):
        if share is not None: pictures[kind] = (share.clip(0, 1) * 255 + .5).astype('uint8')
    return [_write(name, kind, picture) for kind, picture in pictures.items()]


def tint_of(slot):
    """The tint as linear light, which is what a shader multiplies with."""
    parts = [int(slot.tint[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [round(c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4, 4) for c in parts]


@lru_cache(None)
def tile_of(slot): return SETS[SLOTS[slot].set][1]


def write_list():
    """materials.json: everything an engine needs to make one material for each slot."""
    def pictures(name):
        kinds = {'baseColour': 'BC', 'normal': 'N', 'orm': 'ORM', 'tintMask': 'T', 'opacity': 'O'}
        return {key: f'textures/{file_name(name, kind)}' for key, kind in kinds.items() if (TEXTURES / file_name(name, kind)).exists()}
    slots = {name: {'set': s.set, 'tile': SETS[s.set][1], 'tint': tint_of(s), 'roughnessScale': s.rough, 'twoSided': s.two_sided,
                    'cutOut': s.set in SHEETS, 'blend': s.set in BLENDED} for name, s in SLOTS.items()}
    about = {
        'colour': 'baseColour x lerp(1, tint, tintMask); a set without a tintMask is tinted all over. tint is linear light.',
        'tile': 'Metres that one picture covers. The UVs of the models already have this in them: 1 UV unit is 1 picture.',
        'normal': 'DirectX: green points down. baseColour is sRGB, every other picture is linear.',
        'orm': 'Red occlusion, green roughness (times roughnessScale), blue metal.',
        'cutOut': 'Leaves and grass: masked, UVs from 0 to 1 on a sheet that does not tile. Opaque where opacity is above 0.4. '
                  'Both sides are lit alike: do not turn the normal round on the back, or half of the grass goes black.',
        'blend': 'Dirt and window glass: translucent, opacity is how much they cover. Models keep these slots in files of their own.',
    }
    (ART / 'materials.json').write_text(json.dumps({'about': about,
                                                    'sets': {name: {'tile': tile, **pictures(name)} for name, (_, tile) in SETS.items()},
                                                    'slots': slots}, indent=1) + '\n')


def write_all(only=()):
    """Makes the texture sets, all of them or those named, on two cores, and the list of materials."""
    TEXTURES.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(2) as pool:
        for lines in pool.map(make_set, only or SETS): print(*lines, sep='\n', flush=True)
    write_list()
