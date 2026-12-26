"""Runs when the editor starts: adds "Build the village again" to the Tools menu."""
import unreal


def add_menu_entry():
    menu = unreal.ToolMenus.get().extend_menu('LevelEditor.MainMenu.Tools')
    entry = unreal.ToolMenuEntry(name='KombatBuildVillage', type=unreal.MultiBlockType.MENU_ENTRY)
    entry.set_label('Kombat-War: build the village again')
    entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, '', 'import build_map; build_map.build("village")')
    menu.add_menu_entry('Kombat', entry)


add_menu_entry()
