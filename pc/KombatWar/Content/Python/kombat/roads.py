"""Where the roads run, as a picture the land material can read: how far every point is from the middle of the nearest road.

The ground layers are painted with one dot every 70 cm, which leaves the edge of a road blurred. A distance changes evenly from dot to
dot, so the material can find the edge to the centimetre between them, and knows where along the width the wheels run.
"""
import math
import struct
import zlib

import unreal

from .files import import_files

PIXEL_M, REACH_M = 1.0, 8.0  # size of a dot, and the distance at which a road no longer counts: the brightest value
ROAD_HALF_M, RUT_M = 3.6, .85  # half the width of a paved road, and of a dirt road from its middle to a wheel rut: as tools/pc/terrain.py lays them
BEYOND_M = 260  # a road that leaves the map goes straight on over the land around it, as far as terrain.py paints it


def build(folder, world):
    """The picture of one map as a texture: red is the distance to a paved road, green to a dirt road, 0 to 1 over REACH_M."""
    shape = world['landscape']
    size_m = [count * shape['quads'] * scale / 100 for count, scale in zip(shape['components'], shape['scale'])]
    start_m = [centre / 100 - side / 2 for centre, side in zip(shape['centre_cm'], size_m)]
    across, down = (math.ceil(side / PIXEL_M) for side in size_m)
    paved = [points_of(line) for line in ([world['mainRoad']] if world['mainRoad'] else []) + world['streets']]
    kinds = [far_from([beyond_the_edge(line, world['size']) for line in lines], start_m, across, down)
             for lines in (paved, [points_of(line) for line in world['dirtRoads']])]
    file = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + f"{world['id']}_roads.png"
    write_png(file, across, down, kinds)
    texture, = import_files([(file, f'{folder}/T_Roads')])
    for setting, value in {
        'srgb': False, 'compression_settings': unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP,  # numbers, kept exactly
        'mip_gen_settings': unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, 'filter': unreal.TextureFilter.TF_BILINEAR,
        'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP,
    }.items():
        texture.set_editor_property(setting, value)
    return texture, [value * 100 for value in start_m], [across * PIXEL_M * 100, down * PIXEL_M * 100]


def points_of(line):
    return [(point['x'], point['z']) for point in line]


def beyond_the_edge(line, size):
    def extended(end, before):
        on_edge = min(end[0], end[1], size['x'] - end[0], size['z'] - end[1]) < 1
        length = math.dist(end, before)
        return [tuple(end[axis] + (end[axis] - before[axis]) / length * BEYOND_M for axis in (0, 1))] if on_edge else []
    return extended(line[0], line[1]) + line + extended(line[-1], line[-2])


def far_from(lines, start_m, across, down):
    """One byte for every dot: the distance from its middle to the nearest of the lines, 255 at REACH_M and beyond."""
    far = bytearray(b'\xff' * (across * down))
    for line in lines:
        for (ax, az), (bx, bz) in zip(line, line[1:]):
            dx, dz = bx - ax, bz - az
            length_squared = dx * dx + dz * dz or 1
            columns = range(max(0, int((min(ax, bx) - REACH_M - start_m[0]) / PIXEL_M)), min(across, int((max(ax, bx) + REACH_M - start_m[0]) / PIXEL_M) + 1))
            for row in range(max(0, int((min(az, bz) - REACH_M - start_m[1]) / PIXEL_M)), min(down, int((max(az, bz) + REACH_M - start_m[1]) / PIXEL_M) + 1)):
                z = start_m[1] + (row + .5) * PIXEL_M - az
                for column in columns:
                    x = start_m[0] + (column + .5) * PIXEL_M - ax
                    along = min(1, max(0, (x * dx + z * dz) / length_squared))
                    value = int(math.hypot(x - along * dx, z - along * dz) / REACH_M * 255)
                    if value < far[row * across + column]:
                        far[row * across + column] = value
    return far


def write_png(file, across, down, channels):
    """An 8 bit picture with red, green and blue; channels that are not given are white."""
    channels = list(channels) + [b'\xff' * (across * down)] * (3 - len(channels))
    rows = bytearray()
    for row in range(down):
        line = bytearray(across * 3)
        for index, channel in enumerate(channels):
            line[index::3] = channel[row * across:(row + 1) * across]
        rows += b'\x00' + line

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    with open(file, 'wb') as out:
        out.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', across, down, 8, 2, 0, 0, 0))
                  + chunk(b'IDAT', zlib.compress(bytes(rows), 1)) + chunk(b'IEND', b''))


# What the land material makes of the two distances, in metres, of the brightness of the asphalt picture laid out large,
# and of the light and dark areas of the land, which are tens of metres wide.
# x: 1 on the paved road. y: how dark the asphalt is, with its wheel tracks, cracks and broken rim.
# z: how dark a dirt road is, with its two ruts. w: 1 on the strip of grass that is left between them.
# Wheel tracks that run on unchanged look painted: these come and go with the areas of the land, and the lighter stains of the asphalt break them up.
# The areas let them through in full on a third of the road and not at all on another third: 0.99 and 0.12 are fitted to what land.patches gives.
MARKS = f"""float width = {ROAD_HALF_M};
float worn = saturate((Patches - 0.99) / 0.12) * saturate((0.22 - Large) / 0.1);
float tracks = max(exp(-pow((Paved - 0.95) / 0.3, 2)), exp(-pow((Paved - 2.55) / 0.3, 2))) * worn;
float cracked = saturate((0.1 - Large) * 22);
float rim = saturate((Paved - (width - 0.5)) / 0.5);
float asphalt = (1 - 0.24 * tracks) * (1 - 0.7 * cracked) * (1 - 0.3 * rim);
float ruts = exp(-pow((Lane - {RUT_M}) / 0.3, 2));
return float4(saturate((width - Paved) / 0.08), asphalt, 1 - 0.4 * ruts, saturate((0.45 - Lane) / 0.2));"""
