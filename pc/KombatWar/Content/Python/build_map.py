"""Builds one battlefield, or builds it again from scratch.

From outside the editor (Build-Game.bat does this):  UnrealEditor.exe KombatWar.uproject -ExecutePythonScript="build_map.py village"
In the editor's Output Log, set to Cmd:              py build_map.py village
A second word chooses the light, one of battlefield.LIGHTS:  py build_map.py village evening

Everything in Content that this script makes can be thrown away and made again. Do not edit those files by hand: change
the script or the files in pc/art instead.
"""
import sys
import traceback

import unreal

from kombat import battlefield, land, materials, models, vehicles
from kombat.files import read_json

STEPS = 8


def build(map_name, light=next(iter(battlefield.LIGHTS))):
    """A step that fails does not stop the others, so that one run shows everything that is wrong. The build still counts as failed."""
    world = read_json(f'terrain/{map_name}/map.json')
    failed = []
    with unreal.ScopedSlowTask(STEPS, f"Building {world['name']}") as progress:
        progress.make_dialog(True)

        def step(title, work, otherwise=None):
            if progress.should_cancel():
                sys.exit('Cancelled')
            progress.enter_progress_frame(1, title)
            unreal.log(f'Kombat-War: {title}')
            try:
                return work()
            except Exception:
                failed.append(title)
                unreal.log_error(f'Kombat-War: {title} failed\n{traceback.format_exc()}')
                return otherwise

        def place_everything():
            battlefield.place_buildings(world, meshes)
            battlefield.place_things(world, meshes)
            battlefield.place_fences(world, meshes)

        def finish():
            battlefield.light(light)
            battlefield.place_player(world)

        battlefield.open_empty(map_name)
        surfaces = step('Textures and materials', materials.build_all, {})
        meshes = step('Models', lambda: models.import_all(map_name, surfaces), {})
        step('Land', lambda: land.build(map_name, world, meshes))
        step('Buildings and things', place_everything)
        step('Trees and bushes', lambda: battlefield.plant(world, meshes))
        step('Light and air', finish)
        step('Saving', battlefield.save)
        # The vehicles of all battlefields stand in a level of their own. The battlefield is the one to be left open.
        step('Vehicles', lambda: vehicles.build(world, surfaces, light))
        battlefield.levels.load_level(battlefield.path_of(map_name))
    if failed:
        raise RuntimeError(f"{world['name']} is there, but not complete. Failed: {', '.join(failed)}")
    unreal.log(f"Kombat-War: {world['name']} is ready")


if __name__ == '__main__':
    build(*sys.argv[1:3] or ['village'])
