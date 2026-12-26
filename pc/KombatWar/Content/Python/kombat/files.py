"""Finding files on disk, and bringing them into the project."""
import json
from pathlib import Path

import unreal

ART = (Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).parent / 'art').resolve()


def read_json(name):
    return json.loads((ART / name).read_text(encoding='utf-8'))


def import_files(jobs, options=None):
    """Imports (file, content path) pairs in one go and returns the main asset of each, in the same order."""
    tasks = []
    for file, path in jobs:
        folder, name = path.rsplit('/', 1)
        task = unreal.AssetImportTask()
        task.set_editor_property('filename', str(file))
        task.set_editor_property('destination_path', folder)
        task.set_editor_property('destination_name', name)
        task.set_editor_property('automated', True)
        task.set_editor_property('replace_existing', True)
        task.set_editor_property('save', False)
        if options:
            task.set_editor_property('options', options)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return [imported(task, path) for task, (_, path) in zip(tasks, jobs)]


def imported(task, path):
    if not task.get_objects():
        raise RuntimeError(f'Could not import {path}. The Output Log says why.')
    return task.get_objects()[0]


def new_asset(path, asset_class, factory=None):
    """An empty asset at a content path. One that is already there is replaced. Most kinds need the factory that belongs to them."""
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    folder, name = path.rsplit('/', 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
