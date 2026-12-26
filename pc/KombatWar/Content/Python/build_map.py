"""Builds one battlefield, or builds it again from scratch.

From outside the editor (Build-Game.bat does this):  UnrealEditor.exe KombatWar.uproject -ExecutePythonScript="build_map.py village"
In the editor's Output Log, set to Cmd:              py build_map.py village

Everything in Content that this script makes can be thrown away and made again. Do not edit those files by hand: change
the script or the files in pc/art instead.
"""
import sys

import unreal

from kombat import battlefield, land, materials, models
from kombat.files import read_json

STEPS = ('Empty level', 'Textures and materials', 'Models', 'Land', 'Buildings and things', 'Trees and bushes', 'Light and air')


def build(map_name):
    world = read_json(f'terrain/{map_name}/map.json')
    steps = iter(STEPS)
    with unreal.ScopedSlowTask(len(STEPS), f"Building {world['name']}") as progress:
        progress.make_dialog(True)

        def next_step():
            title = next(steps)
            if progress.should_cancel():
                sys.exit('Cancelled')
            progress.enter_progress_frame(1, title)
            unreal.log(f'Kombat-War: {title}')

        next_step()
        battlefield.open_empty(map_name)
        next_step()
        surfaces = materials.build_all()
        next_step()
        meshes = models.import_all(map_name, surfaces)
        next_step()
        land.build(map_name, world, meshes)
        next_step()
        battlefield.place_buildings(world, meshes)
        battlefield.place_things(world, meshes)
        battlefield.place_fences(world, meshes)
        next_step()
        battlefield.plant(world, meshes)
        next_step()
        battlefield.light(world)
        battlefield.place_player(world)
        battlefield.save()
    unreal.log(f"Kombat-War: {world['name']} is ready")


if __name__ == '__main__':
    build(sys.argv[1] if len(sys.argv) > 1 else 'village')
