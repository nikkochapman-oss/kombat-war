"""The level itself: everything that stands on the land, the light, and the player's place."""
import math

import unreal

from .files import read_json
from .models import finished, mesh_name

CM = 100
SHADES = {'house': 8, 'barn': 8, 'church': 14, 'silo': 11}  # height in metres of the plain box that stands in for a missing model
PLANTS = {  # what the map calls a plant: the models that show it, and their size next to the map's
    'oak': (('SM_tree_walnut',), 1), 'birch': (('SM_tree_poplar_a', 'SM_tree_walnut'), .8), 'pine': (('SM_tree_poplar_b',), 1), 'poplar': (('SM_tree_poplar_a', 'SM_tree_poplar_b'), 1),
    'bush': (('SM_tree_apple',), .45), 'bales': (('SM_bales_round',), 1),
}
THINGS = {  # the same for the things that lie about, at their real size
    'car': ('SM_car_shot', 'SM_car_burnt'), 'bus': ('SM_bus',), 'tractor': ('SM_tractor',), 'sandbags': ('SM_sandbags_wall', 'SM_sandbags_nest'), 'blocks': ('SM_concrete_blocks',),
    'hedgehog': ('SM_tank_trap', 'SM_tank_trap_wired'), 'logs': ('SM_log_pile', 'SM_log_pile_sawn'), 'bales': ('SM_bales_square',), 'barrels': ('SM_barrels',), 'crates': ('SM_crates',),
    'rubble': ('SM_rubble',), 'well': ('SM_well',), 'crater': ('SM_crater_a', 'SM_crater_b'),
}
LIGHTS = {  # the light a battlefield can stand in; the first is the usual one. The settings of each actor, by its label in the level.
    # A grey day: nearly all light comes from the whole sky. The sun only gives every shape a soft shadow, and stands in the west so that
    # the shadow falls beside the thing and not behind it, where the player, who looks north, would not see it.
    'overcast': {
        'Sun': {'pitch': -50, 'yaw': 12, 'intensity': 2.5, 'temperature': 6700, 'light_source_angle': 16.0, 'shadow_amount': .75, 'volumetric_scattering_intensity': .3},
        'Sky': {'rayleigh_scattering': unreal.LinearColor(.62, .64, .68, 1), 'rayleigh_scattering_scale': .05, 'mie_scattering_scale': .03},
        'Light from the sky': {'intensity': 6.0},
        'Haze': {'fog_density': .016, 'fog_height_falloff': .1, 'volumetric_fog_scattering_distribution': .2},
        'Picture': {'auto_exposure_bias': -.25, 'bloom_intensity': .15, 'color_saturation': unreal.Vector4(1, 1, 1, .74), 'color_contrast': unreal.Vector4(1, 1, 1, 1.08)},
    },
    'evening': {  # a low sun from the west; the air itself makes it golden
        'Sun': {'pitch': -13, 'yaw': -28, 'intensity': 7.5, 'temperature': 5200, 'light_source_angle': .9, 'volumetric_scattering_intensity': 1.4},
        'Sky': {},
        'Clouds': {},
        'Light from the sky': {'intensity': 1.1},
        'Haze': {'fog_density': .012, 'fog_height_falloff': .12, 'volumetric_fog_scattering_distribution': .55},
        'Picture': {'auto_exposure_bias': .3, 'bloom_intensity': .35, 'color_saturation': unreal.Vector4(1, 1, 1, .94), 'color_contrast': unreal.Vector4(1, 1, 1, 1.04)},
    },
}

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def path_of(map_name):
    return f'/Game/Maps/{map_name.capitalize()}'


def open_empty(map_name):
    """A new level, or the one from last time with everything taken out. Nothing may use the old materials when they are replaced."""
    path = path_of(map_name)
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        opened = levels.new_level(path)
    else:
        opened = levels.load_level(path)
        editor = unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
        for land in editor.get_landscapes():
            editor.delete_landscape(land)
        actors.destroy_actors(actors.get_all_level_actors())
    if not opened:
        raise RuntimeError(f'Could not open the level {path}')


def save():
    unreal.EditorAssetLibrary.save_directory('/Game', only_if_is_dirty=True, recursive=True)
    levels.save_current_level()


# ── Places ──

def at(spot, lift=0.0):
    """Map metres (x east, y up, z south) to Unreal's centimetres (X east, Y south, Z up)."""
    return unreal.Vector(spot['x'] * CM, spot['z'] * CM, (spot['y'] + lift) * CM)


def turned(turn):
    """The map turns clockwise seen from above, and so does Unreal."""
    return unreal.Rotator(roll=0, pitch=0, yaw=math.degrees(turn))


def stand(mesh, name, folder, spot, scale=1.0):
    actor = actors.spawn_actor_from_object(mesh, at(spot), turned(spot['turn']))
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.set_actor_label(name)
    actor.set_folder_path(folder)
    return actor


def stand_box(name, folder, spot, height):
    """A plain box of the right size, for whatever has no model yet."""
    box = actors.spawn_actor_from_object(unreal.load_asset('/Engine/BasicShapes/Cube'), at(spot, height / 2), turned(spot['turn']))
    box.set_actor_scale3d(unreal.Vector(spot['size']['x'], spot['size']['z'], height))
    box.set_actor_label(name)
    box.set_folder_path(folder)


# ── What stands on the land ──

def place_buildings(world, meshes):
    with_rooms = {building['mapIndex']: building for building in finished(read_json('index.json'))}
    for index, spot in enumerate(world['buildings']):
        name = f"SM_{world['id']}_{index:02}_{spot['kind']}"
        if index in with_rooms:
            stand_in_layers(with_rooms[index], meshes, spot)
        elif name in meshes:
            stand(meshes[name], name[3:], 'Buildings', spot)
        else:
            stand_box(f'{name[3:]} (box)', 'Buildings', spot, SHADES.get(spot['kind'], spot['storeys'] * 3 + 2))


def stand_in_layers(building, meshes, spot):
    """A building with rooms: every storey and the roof is a part of its own, which the game takes away to show who is inside."""
    actor = actors.spawn_actor_from_class(unreal.Building, at(spot), turned(spot['turn']))
    actor.fill({layer: meshes[mesh_name(values['file'])] for layer, values in building['layers'].items()})
    actor.set_actor_label(building['name'])
    actor.set_folder_path('Buildings')


def place_things(world, meshes):
    for index, spot in enumerate(world['things']):
        looks = [meshes[look] for look in THINGS.get(spot['kind'], ()) if look in meshes]
        name = f"{spot['kind']}_{index:02}"
        if looks:
            stand(looks[index % len(looks)], name, 'Things', spot)
        else:
            stand_box(f'{name} (box)', 'Things', spot, max(spot['size']['y'], .2))


def fill_group(mesh, spots, folder, blocks):
    """One object that holds every copy of a model."""
    group = actors.spawn_actor_from_class(unreal.Scatter, unreal.Vector(0, 0, 0))
    group.fill(mesh, spots, blocks)
    group.set_actor_label(mesh.get_name()[3:])
    group.set_folder_path(folder)


def place_fences(world, meshes):
    places = {}
    for spot in world['fences']:
        if spot['model'] in meshes:
            places.setdefault(spot['model'], []).append(unreal.Transform(at(spot), turned(spot['turn']), unreal.Vector(1, 1, 1)))
    for name, spots in places.items():
        fill_group(meshes[name], spots, 'Fences', True)


def plant(world, meshes):
    places = {}
    for index, spot in enumerate(world['plants']):
        names, share = PLANTS[spot['kind']]
        looks = [name for name in names if name in meshes]
        if looks:
            size = spot['size'] * share
            place = unreal.Transform(at(spot), turned(spot['turn']), unreal.Vector(size, size, size))
            places.setdefault(looks[index % len(looks)], []).append(place)
    for name, spots in places.items():
        fill_group(meshes[name], spots, 'Plants', False)


# ── Light and air ──

def spawn(kind, name, height=60.0, rotation=None):
    actor = actors.spawn_actor_from_class(kind, unreal.Vector(500 * CM, 700 * CM, height * CM), rotation or unreal.Rotator(0, 0, 0))
    actor.set_actor_label(name)
    actor.set_folder_path('Light')
    return actor


def settings_of(actor, kind, **values):
    component = actor.get_component_by_class(kind)
    for name, value in values.items():
        component.set_editor_property(name, value)


def light(mood):
    """The sun, the sky and the look of the picture for one of LIGHTS. Whatever lit the level before is taken out."""
    chosen = LIGHTS[mood]
    actors.destroy_actors([actor for actor in actors.get_all_level_actors() if str(actor.get_folder_path()) == 'Light'])
    sun = dict(chosen['Sun'])
    settings_of(spawn(unreal.DirectionalLight, 'Sun', rotation=unreal.Rotator(roll=0, pitch=sun.pop('pitch'), yaw=sun.pop('yaw'))), unreal.DirectionalLightComponent,
                mobility=unreal.ComponentMobility.MOVABLE, use_temperature=True, atmosphere_sun_light=True, **sun)
    settings_of(spawn(unreal.SkyAtmosphere, 'Sky'), unreal.SkyAtmosphereComponent, **chosen['Sky'])
    if 'Clouds' in chosen:
        spawn(unreal.VolumetricCloud, 'Clouds')
    settings_of(spawn(unreal.SkyLight, 'Light from the sky'), unreal.SkyLightComponent, mobility=unreal.ComponentMobility.MOVABLE, real_time_capture=True,
                **chosen['Light from the sky'])
    settings_of(spawn(unreal.ExponentialHeightFog, 'Haze', height=5), unreal.ExponentialHeightFogComponent, enable_volumetric_fog=True,
                volumetric_fog_distance=60000.0, **chosen['Haze'])
    set_picture(spawn(unreal.PostProcessVolume, 'Picture'), chosen['Picture'])


def set_picture(volume, look):
    """The look of the picture itself. Every value needs its own "override" switch to count."""
    volume.set_editor_property('unbound', True)
    settings = volume.get_editor_property('settings')
    for name, value in {
        'auto_exposure_min_brightness': -1.0, 'auto_exposure_max_brightness': 5.0, 'vignette_intensity': .3, 'film_slope': .92, 'film_toe': .58,
        'ambient_occlusion_intensity': .6, 'motion_blur_amount': 0.0, **look,
    }.items():
        settings.set_editor_property(f'override_{name}', True)
        settings.set_editor_property(name, value)
    volume.set_editor_property('settings', settings)


def place_player(world):
    """The first look: from the south over the place both sides fight for."""
    goal = world['goals'][0]
    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(goal['x'] * CM, goal['z'] * CM, 60 * CM), unreal.Rotator(roll=0, pitch=0, yaw=-90))
    start.set_actor_label('First look')
    height = world['landscape']['centre_cm'][2]
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(
        unreal.Vector(goal['x'] * CM, (goal['z'] + 95) * CM, height + 10 * CM), unreal.Rotator(roll=0, pitch=-24, yaw=-90))
