"""Runs the scripts that build the maps against a stand-in for Unreal, on a computer without Unreal.

    python3 pc/tests/check_python.py <Unreal source>/Engine [map]

The stand-in knows every class, function, property and enum that the real headers offer to Python, under the names Python
sees. Using a name that does not exist, or giving a function too many arguments, stops the check. Whether the result looks
right only Unreal itself can show.
"""
import re
import sys
import types
from pathlib import Path

from check_unreal import HEAD, without_comments, closing

PROJECT = Path(__file__).resolve().parents[1] / 'KombatWar'
SCRIPTS = PROJECT / 'Content/Python'
PARTS = ('Source/Runtime', 'Source/Editor', 'Source/Developer', 'Plugins')
MARKED = re.compile(r'\b(UCLASS|USTRUCT)\s*\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)[^;{}]*$')
# Written by hand in the engine's Python plugin, not in any header
BUILT_IN = {
    'Vector': 'x y z', 'Vector4': 'x y z w', 'Rotator': 'roll pitch yaw', 'LinearColor': 'r g b a', 'IntPoint': 'x y',
    'Transform': 'translation rotation scale3d', 'FloatInterval': 'min max', 'Name': '', 'Text': '',
}


def python_name(name):
    """The name Unreal's Python plugin gives to something: words split where a capital starts one, and joined by underscores."""
    words = re.sub(r'(?<=[a-z])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])', '_', name)  # digits never split a word: Scale3D is scale3d
    return re.sub(r'_+', '_', words).strip('_').lower()


def property_name(name):
    while re.match(r'b[A-Z]|In[A-Z]', name):
        name = name[1:] if name[0] == 'b' else name[2:]
    return python_name(name)


class Kind:
    """What the headers say about one class or struct."""

    def __init__(self, name, base):
        self.name, self.base, self.properties, self.functions = name, base, {}, {}


class Library:
    """Everything the headers offer to Python."""

    def __init__(self, engine):
        self.kinds, self.enums = {}, {}
        self.lent = []  # functions of helper classes that Python offers as methods of their first argument
        folders = [engine / part for part in PARTS] + [PROJECT / 'Source/KombatWar']
        for header in (header for folder in folders for header in folder.rglob('*.h')):
            text = header.read_text('utf-8', 'replace')
            if 'UCLASS' in text or 'USTRUCT' in text or 'UENUM' in text:
                self.read(without_comments(text))
        for method, returns, arguments in self.lent:
            owner, rest = split_arguments(arguments)[0], split_arguments(arguments)[1:]
            kind = self.kinds.get(re.sub(r'\bUPARAM\([^)]*\)|\b(const|class|struct)\b|[*&\s]', ' ', owner).split()[0][1:])
            if kind:
                kind.functions[method] = (returns, ','.join(rest))

    def read(self, text):
        for found in re.finditer(r'^\s*UENUM\s*\(.*?\)\s*(?:namespace\s+(\w+)\s*\{\s*)?enum\s+(?:class\s+)?(\w+)[^{;]*\{(.*?)\}\s*;', text, re.M | re.S):
            values = re.sub(r'UMETA\s*\((?:[^()"]|"[^"]*"|\([^()]*\))*\)', '', re.sub(r'^\s*#.*$', '', found[3], flags=re.M))
            names = [value.split('=')[0].strip() for value in values.split(',')]
            self.enums[(found[1] or found[2]).removeprefix('E')] = {name.strip() for name in names if name}
        heads = [head for head in HEAD.finditer(text) if self.is_shown(head, text)]
        for head, after in zip(heads, [*heads[1:], None]):
            body = text[head.end():after.start() if after else len(text)]
            kind = self.kinds.setdefault(head['name'][1:], Kind(head['name'][1:], (head['base'] or ' ')[1:]))
            self.read_body(kind, body)

    @staticmethod
    def is_shown(head, text):
        """Is this class or struct marked for Unreal's own type system? An interface is marked on its twin with a U."""
        if head['name'][0] == 'I' and re.search(rf'\bclass\b[^;{{]*\bU{head["name"][1:]}\b[^;{{]*{{', text):
            return True
        return bool(MARKED.search(text[max(0, head.start() - 3000):head.start()]))

    def read_body(self, kind, body):
        for found in re.finditer(r'\bUPROPERTY\s*\(', body):
            end = closing(body, found.end() - 1) + 1
            declared = re.match(r'\s*(?:UE_DEPRECATED\([^)]*\)\s*)?(?:mutable\s+)?([^;={}]*?[\s>*&])(\w+)\s*(?::\s*\d+\s*)?(?:\[[^\]]*\]\s*)?(?:=[^;]*|\{[^;]*)?;', body[end:])
            if declared and re.search(r'(?i)edit|blueprint|visible|interp', body[found.start():end]):
                kind.properties[property_name(declared[2])] = declared[1].strip()
        for found in re.finditer(r'\bUFUNCTION\s*\(', body):
            end = closing(body, found.end() - 1) + 1
            declared = re.match(r'\s*(?:UE_DEPRECATED\([^)]*\)\s*)?([^;{(]*?[\s*&>])(\w+)\s*(\()', body[end:])
            words = body[found.start():end]
            if declared and re.search(r'BlueprintCallable|BlueprintPure|PythonCallable|BlueprintSetter|BlueprintGetter', words):
                given = re.search(r'ScriptName\s*=\s*"?(\w+)', words)
                start = end + declared.start(3)
                arguments = body[start + 1:closing(body, start)]
                kind.functions[python_name(given[1] if given else declared[2])] = (declared[1].strip(), arguments)
                method = re.search(r'ScriptMethod(?:\s*=\s*"?(\w+))?', words)
                if method:
                    self.lent.append((python_name(method[1] or declared[2]), declared[1].strip(), arguments))

    def lookup(self, name, group, member):
        while name in self.kinds:
            kind = self.kinds[name]
            if member in getattr(kind, group):
                return getattr(kind, group)[member]
            name = kind.base
        return None

    def is_a(self, name, ancestor):
        while name in self.kinds and name != ancestor:
            name = self.kinds[name].base
        return name == ancestor


def split_arguments(text):
    """Splits at the commas that are not inside brackets."""
    parts, depth = [''], 0
    for letter in text:
        depth += {'(': 1, '<': 1, '{': 1, ')': -1, '>': -1, '}': -1}.get(letter, 0)
        parts = [*parts, ''] if letter == ',' and not depth else [*parts[:-1], parts[-1] + letter]
    return [part for part in parts if part.strip()]


class Checked(type):
    """Lets `unreal.SomeClass.some_function(...)` and class checks work on the stand-in."""

    def __getattr__(cls, name):
        if name.startswith('__'):
            raise AttributeError(name)
        return cls().__getattr__(name)


def value_of(library, declared, given=None):
    """An object of the type that a function or property declares."""
    plain = re.sub(r'\b(const|class|struct|virtual|static|inline|enum|UE_INTERNAL|[A-Z]+_API|UE_API)\b|[*&\s]', '', declared)
    array = re.fullmatch(r'TArray<(.*)>', plain)
    if array:
        return [value_of(library, array[1])]
    plain = re.sub(r'^T\w+<(.*)>$', r'\1', plain)
    if plain in ('bool',):
        return True
    if plain in ('float', 'double', 'int32', 'uint8', 'uint32', 'FName', 'FString', 'FText', 'void'):
        return {'void': None, 'FName': 'Name', 'FString': 'Text', 'FText': 'Text'}.get(plain, 0)
    return library.make(given or plain[1:])


def stand_in_class(library, name):
    def __init__(self, *values, **named):
        words = BUILT_IN.get(name)
        if words is not None and (len(values) > len(words.split()) or set(named) - set(words.split())):
            raise TypeError(f'{name} does not take {values} {named}')
        if words is None:
            for key, value in named.items():
                self.set_editor_property(key, value)

    def __getattr__(self, member):
        found = library.lookup(name, 'functions', member)
        if found:
            return lambda *values, **named: call(library, name, member, found, values, named)
        declared = library.lookup(name, 'properties', member)
        if declared:
            return value_of(library, declared)
        raise AttributeError(f'unreal.{name} has no "{member}"')

    def get_editor_property(self, member):
        declared = library.lookup(name, 'properties', member)
        if not declared:
            raise AttributeError(f'unreal.{name} has no property "{member}"')
        return value_of(library, declared)

    def set_editor_property(self, member, value):
        self.get_editor_property(member)

    base = library.make_class(library.kinds[name].base) if name in library.kinds and library.kinds[name].base in library.kinds else object
    return Checked(name, (base,), dict(__init__=__init__, __getattr__=__getattr__, get_name=lambda self: name,
                                      get_editor_property=get_editor_property, set_editor_property=set_editor_property))


def call(library, owner, member, declared, values, named):
    returns, arguments = declared[0], split_arguments(declared[1])
    names = [property_name(re.split(r'=', part)[0].split()[-1].strip('*&')) for part in arguments]
    needed = [name for name, part in zip(names, arguments) if '=' not in part and not re.search(r'(?<!const )\b\w+[^=]*&\s*Out', part)]
    unknown = set(named) - set(names)
    missing = [name for name in needed[len(values):] if name not in named]
    if len(values) > len(names) or unknown or missing:
        raise TypeError(f'unreal.{owner}.{member}({", ".join(names)}): {len(values)} values given, unknown {unknown}, missing {missing}')
    given = next((value.__name__ for value in values if isinstance(value, type)), None)
    return value_of(library, returns, given)


def stand_in_module(library):
    module, classes = types.ModuleType('unreal'), {}

    def make_class(name):
        if name not in classes:
            classes[name] = stand_in_class(library, name)
        return classes[name]

    class Enum(type):
        def __getattr__(cls, value):
            known = {python_name(entry).upper() for entry in library.enums[cls.__name__]}
            if value in known:
                return (cls.__name__, value)
            raise AttributeError(f'unreal.{cls.__name__} has no value {value}; it has {sorted(known)[:40]}')

    def lookup(name):
        if name in library.kinds or name in BUILT_IN:
            return make_class(name)
        if name in library.enums:
            return Enum(name, (), {})
        raise AttributeError(f'unreal has no "{name}"')

    library.make_class, library.make = make_class, lambda name: make_class(name)()
    module.__getattr__ = lookup
    return module


class Progress:
    """unreal.ScopedSlowTask, which the Python plugin writes by hand."""

    def __init__(self, amount, title): self.left = amount
    def __enter__(self): return self
    def __exit__(self, failed, *_): assert failed or not self.left, f'{self.left} steps of the progress bar were never reached'
    def make_dialog(self, _): pass
    def should_cancel(self): return False
    def enter_progress_frame(self, amount, title): self.left -= amount


def main(engine, map_name='village'):
    library = Library(engine)
    print(f'{len(library.kinds)} classes and {len(library.enums)} enums read')
    module = stand_in_module(library)
    module.ScopedSlowTask, module.log = Progress, print
    module.log_warning = lambda text: print('warning:', text)
    module.get_editor_subsystem = lambda kind: kind()
    module.load_asset = lambda path: library.make('StaticMesh' if 'Shapes' in path else 'Texture2D')
    module.Paths = types.SimpleNamespace(project_dir=lambda: str(PROJECT), project_saved_dir=lambda: '', convert_relative_path_to_full=lambda path: path)
    sys.modules['unreal'] = module
    sys.path.insert(0, str(SCRIPTS))
    from kombat import files, models
    files.imported = lambda task, path: library.make('StaticMesh' if '/Models/' in path else 'Texture2D')
    import build_map
    build_map.build(map_name)
    import init_unreal  # noqa: F401  the menu entry
    print('Every name the scripts use exists in Unreal')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve(), *sys.argv[2:])
