"""Checks that the people and places in the C++ of the district campaign are those of pc/words, and that there are words for everything in it.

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
KEYS = re.compile(r'KEYS<(?:district::)?(\w+)> = \{(.*?)\}', re.S)
PLACE = re.compile(r'\{"([^"]+)", PlaceUse::')
# Where the words for a list of names stand in campaign.json, if not under the name of the list.
ELSEWHERE = {'OperationKind': ['operation'], 'NeighbourKind': ['neighbour'], 'NewsKind': ['news'], 'Habit': ['rival/expects'], 'TraitName': ['trait'], 'FrontEnd': ['ending/front'], 'Fame': ['ending/fame'], 'Opinion': ['opinion', 'ending/opinion'],
             'Weather': ['weather', 'weatherMeans']}
NO_WORDS = {'PlaceId'}                                                      # places have names
HAS_NONE = {('Tie', 'none'), ('PrisonerNature', 'liar')}                    # the player is never told that a prisoner lies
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


def check_campaign(campaign, headers, traits_of_battle):
    """Every key of every list has words, and no words are left over. The battle has its own words for the traits it knows."""
    lists = {name: re.findall(r'"(\w+)"', keys) for header in headers for name, keys in KEYS.findall(header)}
    for name, keys in lists.items():
        if name in NO_WORDS:
            continue
        for path in ELSEWHERE.get(name, [name[0].lower() + name[1:]]):
            words = campaign
            for part in path.split('/'):
                words = words.get(part, {})
            needed = {key for key in keys if (name, key) not in HAS_NONE} - (set(traits_of_battle) if name == 'TraitName' else set())
            expect(set(words) == needed, f'campaign.json, {path}: missing or left over: {sorted(set(words) ^ needed)}')


def check_first_morning(morning, places, flaws):
    """What is said on the way east fits the map, and his people have something to say about every flaw that a commander can have."""
    numbers = 'zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty'.split()
    expect(f'{numbers[len(places)]} places' in morning['toTheEast']['arrival'][0], f'the map has {len(places)} places, the arrival in the east says something else')
    expect(set(morning['whatTheySayAboutYou']['flaws']) == flaws, f"nothing said about these flaws, or too much: {sorted(set(morning['whatTheySayAboutYou']['flaws']) ^ flaws)}")


def main(words):
    people, names, campaign, morning = (json.loads((words / f'{name}.json').read_text('utf-8')) for name in ('people', 'names', 'campaign', 'first_morning'))
    code = (RULES / 'Private/District/People.cpp').read_text('utf-8')
    places = {name.replace(' ', ''): name for name in PLACE.findall((RULES / 'Private/District/Places.cpp').read_text('utf-8'))}
    check_people(code, people, places)
    check_places(places, people, names)
    check_names(code, names)
    headers = [path.read_text('utf-8') for path in sorted((RULES / 'Public/Kombat/District').glob('*.h'))]
    traits_of_battle = dict(KEYS.findall((RULES / 'Public/Kombat/Traits.h').read_text('utf-8')))['SoldierTrait']
    check_campaign(campaign, headers, re.findall(r'"(\w+)"', traits_of_battle))
    flaws = {name[0].lower() + name[1:] for name in re.findall(r'case (\w+):', (RULES / 'Private/District/TraitNames.cpp').read_text('utf-8'))}
    check_first_morning(morning, places, flaws)
    print(*problems, sep='\n', end='\n' if problems else '')
    print(f'{len(problems)} problems' if problems else 'all names are those of the words, and nothing in the campaign is without words')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1]) if len(sys.argv) > 1 else PC / 'words'))
