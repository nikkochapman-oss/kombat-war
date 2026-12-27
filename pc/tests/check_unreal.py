"""Checks the C++ of the PC game against the real Unreal headers, on a computer without Unreal.

    python3 pc/tests/check_unreal.py <Unreal source>/Engine

Unreal's own build first writes a `*.generated.h` file for every header with classes in it. This script writes simple
stand-ins for those files and lets clang read each of our sources without building anything. It finds wrong names and
wrong types in our own files. Complaints about the engine's headers are left out: they come from the stand-ins being simpler
than the real thing. It cannot find link errors or mistakes that only show while the game runs.

The rules are plain C++ and never see the engine, so pc/tests builds and tests them. Only their public headers are read here,
because the game includes them next to the engine's own names and macros.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1] / 'KombatWar'
OUR_MODULES = [folder for folder in (PROJECT / 'Source').iterdir() if folder.is_dir()]
HEADER_FOLDERS = ('Public', 'Classes', 'Internal')
DEFINES = """
UE_BUILD_DEVELOPMENT=1 UE_BUILD_DEBUG=0 UE_BUILD_TEST=0 UE_BUILD_SHIPPING=0 UE_GAME=0 UE_EDITOR=1 UE_SERVER=0 WITH_EDITOR=1
WITH_EDITORONLY_DATA=1 WITH_ENGINE=1 WITH_UNREAL_DEVELOPER_TOOLS=1 WITH_PLUGIN_SUPPORT=1 WITH_COREUOBJECT=1 WITH_VERSE_VM=0
IS_MONOLITHIC=0 IS_PROGRAM=0 PLATFORM_LINUX=1 PLATFORM_UNIX=1 UBT_COMPILED_PLATFORM=Linux OVERRIDE_PLATFORM_HEADER_NAME=Linux
UBT_MODULE_MANIFEST="" UE_MODULE_NAME="KombatWar" UE_PLUGIN_NAME="" UE_WITH_IRIS=0 WITH_SERVER_CODE=1 USE_STATS_WITHOUT_ENGINE=0
UE_LOG_ACTIVE=1 WITH_PUSH_MODEL=0 WITH_LIVE_CODING=0 WITH_CHAOS_VISUAL_DEBUGGER=0 WITH_ACCESSIBILITY=1 ENABLE_PGO_PROFILE=0
UE_PROJECT_NAME=KombatWar UE_TARGET_NAME=KombatWarEditor WITH_STATE_STREAM_ACTOR=0 WITH_AUTOMATION_WORKER=1 UE_MERGED_MODULES=0
IMPLEMENT_ENCRYPTION_KEY_REGISTRATION()= IMPLEMENT_SIGNING_KEY_REGISTRATION()=
""".split()

TYPE = re.compile(r'^\s*(UCLASS|USTRUCT|UINTERFACE)\s*\(', re.M)
BODY = re.compile(r'\bGENERATED_(BODY|UCLASS_BODY|USTRUCT_BODY|UINTERFACE_BODY|IINTERFACE_BODY)\s*\(')
HEAD = re.compile(r'\b(?P<key>class|struct)\s+(?:(?:[A-Z][A-Z0-9_]*(?:\((?:"[^"]*"|[^"()])*\))?|alignas\([^)]*\)|\[\[[^\]]*\]\])\s+)*(?P<name>\w+)\s*(?:final\s*)?'
                  r'(?::\s*(?:public|protected|private)?\s*(?:virtual\s+)?(?P<base>[\w:]+(?:<[^{]*?>)?))?[^{;]*\{')

CLASS_BODY = 'DECLARE_CLASS2({name}, {base}, 0, CASTCLASS_None, TEXT("/Script/Stub"), Stub_{name}) '
STRUCT_BODY = 'public: static UScriptStruct* StaticStruct(); {parent}'
INTERFACE_BODY = ('protected: virtual ~{name}() {{}} public: typedef {twin} UClassType; typedef {name} ThisClass; '
                  'virtual UObject* _getUObject() const {{ return nullptr; }} ')


def without_comments(text):
    """The same text with comments blanked out, so that line numbers stay right."""
    return re.sub(r'//[^\n]*|/\*.*?\*/', lambda found: re.sub(r'[^\n]', ' ', found.group()), text, flags=re.S)


def closing(text, opened):
    depth = 0
    for at in range(opened, len(text)):
        depth += {'(': 1, ')': -1}.get(text[at], 0)
        if not depth:
            return at
    return opened


def expansion(kind, head):
    """What stands in for one GENERATED_BODY()."""
    name, base = head['name'], head['base']
    if name == 'UObject':  # the root of all classes counts as its own parent
        base = name
    if head['key'] == 'struct':
        return STRUCT_BODY.format(parent=f"typedef {head['base']} Super;" if head['base'] else '')
    if name[0] == 'I' and name[1:2].isupper():
        return INTERFACE_BODY.format(name=name, twin='U' + name[1:]) + 'public:'
    body = CLASS_BODY.format(name=name, base=base)
    if kind in ('UCLASS_BODY', 'UINTERFACE_BODY'):
        return body + f'public: {name}(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); public:'
    return body + 'private:'


def stand_in(header, text):
    """The text of <header>.generated.h."""
    text = without_comments(text)
    file_id = 'FID_' + re.sub(r'\W', '_', header.stem)
    line_of = lambda at: text.count('\n', 0, at) + 1
    lines = ['#undef CURRENT_FILE_ID', f'#define CURRENT_FILE_ID {file_id}']
    for found in TYPE.finditer(text):
        end = closing(text, text.index('(', found.start(1)))
        lines += [f'#define {file_id}_{line}_PROLOG' for line in range(line_of(found.start(1)), line_of(end) + 1)]
    heads = list(HEAD.finditer(text))
    for found in BODY.finditer(text):
        head = next((head for head in reversed(heads) if head.end() <= found.start()), None)
        if head:
            legacy = '_LEGACY' if found[1] in ('UCLASS_BODY', 'UINTERFACE_BODY', 'IINTERFACE_BODY') else ''
            lines.append(f"{head['key']} {head['name']};")
            if head['key'] == 'class' and not re.match(r'I[A-Z]', head['name']):
                lines.append(f"UClass* Stub_{head['name']}(ETypeConstructPhase);")
            lines.append(f'#define {file_id}_{line_of(found.start())}_GENERATED_BODY{legacy} {expansion(found[1], head)}')
    lines += [f'enum class {name} : {size}; template<> UEnum* StaticEnum<{name}>();'
              for name, size in re.findall(r'^UENUM\b.*?\)\s*enum\s+class\s+(\w+)\s*:\s*(\w+)', text, re.M | re.S) if size == 'uint8']
    return '\n'.join(lines) + '\n'


def modules_in(root):
    """Every module below a folder: a folder with a Build.cs file in it."""
    return {rules.name.split('.')[0]: rules.parent for rules in root.rglob('*.Build.cs')}


def write_stand_ins(folders, target):
    for folder in folders:
        for header in folder.rglob('*.h'):
            text = header.read_text('utf-8', 'replace')
            if f'{header.stem}.generated.h' in text:
                (target / f'{header.stem}.generated.h').write_text(stand_in(header, text))


def command(engine, modules, target):
    folders = [target] + [folder / part for folder in modules.values() for part in HEADER_FOLDERS if (folder / part).is_dir()]
    folders += [engine / 'Shaders/Shared', engine / 'Shaders/Public', engine / 'Source', engine / 'Source/Runtime', engine / 'Source/Runtime/Core/Public/Linux']
    apis = [f'{name.upper()}{kind}_API=' for name in modules for kind in ('', '_NON_ATTRIBUTED')]
    return ['clang++', '-fsyntax-only', '-std=c++20', '-fno-rtti', '-fno-exceptions', '-ferror-limit=0', '-fno-caret-diagnostics',
            '-Wno-everything', '-include', 'EngineSharedPCH.h', '-Werror=shadow', '-x', 'c++',
            *(f'-D{define}' for define in DEFINES + apis), *(f'-I{folder}' for folder in folders)]


def main(engine):
    modules = {**modules_in(engine / 'Source'), **modules_in(engine / 'Plugins'), **{folder.name: folder for folder in OUR_MODULES}}
    failed = 0
    with tempfile.TemporaryDirectory() as temporary:
        write_stand_ins(modules.values(), Path(temporary))
        base = command(engine, modules, Path(temporary))
        public = PROJECT / 'Source/KombatRules/Public'
        headers = Path(temporary) / 'public headers of the rules.cpp'
        headers.write_text(''.join(f'#include "{header.relative_to(public)}"\n' for header in sorted(public.rglob('*.h'))))
        for source in [headers, *sorted((PROJECT / 'Source/KombatWar').rglob('*.cpp'))]:
            said = subprocess.run([*base, str(source)], capture_output=True, text=True).stderr.splitlines()
            ours = [line for line in said if 'error:' in line and line.startswith(str(PROJECT))]
            missing = [line for line in said if 'fatal error:' in line]  # then clang stopped before it reached our code
            failed += bool(ours or missing)
            print('FAILED' if ours or missing else 'ok    ', source.name if source == headers else source.relative_to(PROJECT))
            print(*ours, *missing, sep='\n', end='\n' if ours or missing else '')
    sys.exit(bool(failed))


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve())
