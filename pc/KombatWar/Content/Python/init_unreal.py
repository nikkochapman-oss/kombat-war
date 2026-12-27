"""Runs when the editor starts: adds building the village again, and changing its light, to the Tools menu."""
import unreal

ENTRIES = {  # name: label, what it runs
    'KombatBuildVillage': ('Kombat-War: build the village again', 'import build_map; build_map.build("village")'),
    'KombatLightOvercast': ('Kombat-War: light of a grey day', 'from kombat import battlefield; battlefield.light("overcast")'),
    'KombatLightEvening': ('Kombat-War: light of a golden evening', 'from kombat import battlefield; battlefield.light("evening")'),
}


def add_menu_entries():
    menu = unreal.ToolMenus.get().extend_menu('LevelEditor.MainMenu.Tools')
    for name, (label, command) in ENTRIES.items():
        entry = unreal.ToolMenuEntry(name=name, type=unreal.MultiBlockType.MENU_ENTRY)
        entry.set_label(label)
        entry.set_string_command(unreal.ToolMenuStringCommandType.PYTHON, '', command)
        menu.add_menu_entry('Kombat', entry)


add_menu_entries()
