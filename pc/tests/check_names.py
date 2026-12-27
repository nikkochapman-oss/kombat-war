"""Checks that the people and places in the C++ of the district campaign are those of pc/words.

    python3 pc/tests/check_names.py [folder with the words = pc/words]

The words are the original. The rules need their names too and cannot read files, so they carry a copy.
"""
import json
import re
import sys
from pathlib import Path

PC = Path(__file__).resolve().parents[1]
RULES = PC / 'KombatWar/Source/KombatRules'
PERSON = re.compile(r'\{"(\w+)", "([^"]+)", "([^"]+)", (\d+), (?:PlaceId::(\w+)|\{\}), (true|false), ')
PLACE = re.compile(r'\{"([^"]+)", PlaceUse::')
problems = []


def expect(condition, message):
    if not condition:
        problems.append(message)


def list_in(code, name):
    """The words between the brackets of a list of names."""
    return re.findall(r'"([^"]+)"', re.search(rf'\b{name}\[\] = {{(.*?)}};', code, re.S)[1])


def check_people(code, people, places):
    """`places` are the names of places by their names without spaces, as the C++ has them."""
    written = PERSON.findall(code)
    expect([key for key, *_ in written] == list(people), 'not the same people in the same order')
    for key, name, trade, age, home, is_woman in written:
        person = people.get(key, {})
        expect(name == person.get('name') and trade == person.get('trade'), f'{key} has another name or trade in the words')
        expect(int(age) == (person.get('age') or 0), f'{key} has another age in the words')
        expect((is_woman == 'true') == (person.get('gender') == 'f'), f'{key} is a man here and a woman there')
        expect(places.get(home) == (person.get('home') if person.get('home') in places.values() else None), f'{key} has another home in the words')


def check_places(places, people, names):
    known = {place['name'] for place in names['places']['villages']} | {person['home'] for person in people.values()}
    for place in places.values():
        expect(place in known, f'the words do not know the place {place}')


def check_names(code, names):
    men, women, surnames, taken = (list_in(code, name) for name in ('MEN', 'WOMEN', 'SURNAMES', 'TAKEN'))
    for name, here in (('men', men), ('women', women), ('surnames', surnames)):
        expect(here == names['ukrainian'][name], f'other names under {name} than in the words')
    drawn = {name for name in names['neverTogether'] if name.split()[0] in men + women and name.split()[1] in surnames}
    expect(set(taken) == drawn, f'names of people known to the public, on one list only: {sorted(set(taken) ^ drawn)}')


def main(words):
    people, names = (json.loads((words / f'{name}.json').read_text('utf-8')) for name in ('people', 'names'))
    code = (RULES / 'Private/District/People.cpp').read_text('utf-8')
    places = {name.replace(' ', ''): name for name in PLACE.findall((RULES / 'Private/District/Places.cpp').read_text('utf-8'))}
    check_people(code, people, places)
    check_places(places, people, names)
    check_names(code, names)
    print(*problems, sep='\n', end='\n' if problems else '')
    print(f'{len(problems)} problems' if problems else 'all names are those of the words')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1]) if len(sys.argv) > 1 else PC / 'words'))
