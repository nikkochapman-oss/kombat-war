"""Checks everything the player reads: the style of the texts, the sources behind the facts, and that nothing is missing.

    python3 pc/words/check.py            all checks
    python3 pc/words/check.py --count    how many facts each source stands behind

Needs node, because the names of vehicles and weapons come from the rules themselves.
"""
import json
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SHORT_LIMIT = 90        # characters in the line that appears at a glance
SPOKEN_LIMIT = 200      # characters that somebody says in one breath
SHOUT_WORDS = 14        # words that somebody shouts in a fight
BATTLE_LINES = 150      # so that nothing is heard again too soon
EVENT_LINES = 4         # different lines for each thing that happens in a battle
HISTORY_SENTENCES = 3
NUMBER_WORDS = {word: number for number, word in enumerate(
    'two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty'.split(), 2)}
NUMBER_WORDS |= {'thirty': 30, 'forty': 40, 'fifty': 50, 'sixty': 60, 'seventy': 70, 'eighty': 80, 'ninety': 90, 'half': 0.5}
NOT_SHOWN = ('kind', 'explains', 'sources', 'neverTogether')    # ids and names from other files, never shown to the player
FORBIDDEN = {
    'a dash': re.compile('[\u2013\u2014]'),
    'an exclamation mark': re.compile('!'),
    'the word that is a sector of fire here': re.compile('overwatch', re.I),
    'two spaces': re.compile('  '),
    "a maker's name": re.compile(r'\b(oerlikon|rheinmetall|saab|raytheon|nammo|kalashnikov|uralvagonzavod|zala|deviro|krauss|bushmaster|krupp|luch|bae)\b', re.I),
}
PARTS = ('quiet', 'contact', 'column', 'bridge', 'bus')
STATIONS = ('klen', 'mist', 'dzvin', 'narrator')
CONDITIONS = {'yellowHouseSearched', 'yellowHouseNotSearched', 'irynaHelps', 'irynaDoesNotHelp', 'bohdanHelps', 'sergeantHelps', 'bohdanAlive', 'bohdanLost', 'irynaAlive',
              'zakharSaved', 'zakharLost', 'allAlive', 'someoneLost'}
SAID_BY_EVERYBODY = ('meet', 'flaw', 'strength', 'rest', 'loss')
RULE_KINDS = """
const { rules } = require('./tests/core/load');
const kinds = { ...require('./tools/pc/corrections').corrected(rules.KINDS), ...require('./tools/pc/soldiers').KINDS, ...require('./tools/pc/drones').KINDS };
console.log(JSON.stringify(Object.entries(kinds).map(([id, kind]) => ({ id, onFoot: !!kind.inf, weapons: kind.weapons.map(weapon => weapon.n) }))));
"""
problems = []


def expect(condition, message):
    if not condition:
        problems.append(message)


def load(name):
    return json.loads((HERE / name).read_text(encoding='utf-8'))


def strings(value, path=''):
    """Every text in a file that the player may see, with the way to it."""
    if isinstance(value, str):
        yield path, value
    elif isinstance(value, dict):
        for key, part in value.items():
            if key not in NOT_SHOWN:
                yield from strings(part, f'{path}/{key}')
    elif isinstance(value, list):
        for index, part in enumerate(value):
            yield from strings(part, f'{path}/{index}')


def check_style(name, data):
    for path, text in strings(data):
        for what, pattern in FORBIDDEN.items():
            expect(not pattern.search(text), f'{name}{path} has {what}: {text}')
        expect(text and text == text.strip(), f'{name}{path} is empty or has spaces at its ends')


def check_placeholders(name, data):
    known = data['placeholders']
    for path, text in strings({key: part for key, part in data.items() if key != 'placeholders'}):
        for word in re.findall(r'{(\w+)}', text):
            expect(word.lower() in known, f'{name}{path} has the unknown placeholder {word}')


# ── Equipment ──

def rule_kinds():
    done = subprocess.run(['node', '-e', RULE_KINDS], cwd=ROOT, capture_output=True, text=True, check=True)
    return json.loads(done.stdout)


def facts(equipment):
    """Every fact on every card with its sources."""
    for id, entry in equipment.items():
        for part, rows in entry['card'].items():
            for row in rows:
                yield f'{id}/{part}', row


def numbers(text):
    """Every number in a text, in digits or in words. Names such as T-72 or 2A46 are no numbers, and neither is the word one."""
    found = {float(digits.replace(',', '')) for digits in re.findall(r'(?<![\w.,-])\d+(?:,\d{3})*(?:\.\d+)?(?![\w-])', text)}
    for word, hundred in re.findall(r'\b([a-z]+)( hundred)?\b', text.lower()):
        number = 1 if word == 'a' and hundred else NUMBER_WORDS.get(word)
        if number:
            found.add(float(number * (100 if hundred else 1)))
    return found


def check_manual(id, entry):
    """What the manual says in numbers has to stand on the card, where every fact has a source. Units are not compared."""
    on_card = set()
    for rows in entry['card'].values():
        for row in rows:
            on_card |= numbers(row.get('value') or row['text'])
    for step, lines in entry['manual'].items():
        for line in lines:
            missing = numbers(line) - on_card
            expect(not missing, f'{id}/{step} states {sorted(missing)}, which is not on its card: {line}')


def check_equipment(equipment, sources):
    used = set()
    for where, row in facts(equipment):
        expect(row['sources'], f'{where} has no source: {row}')
        expect(len(set(row['sources'])) == len(row['sources']), f'{where} names a source twice: {row}')
        for source in row['sources']:
            expect(source in sources, f'{where} names an unknown source {source}')
            used.add(source)
        expect('text' not in row or row['text'].endswith('.'), f'{where} does not end with a full stop: {row}')
    expect(used == set(sources), f'sources that no card uses: {sorted(set(sources) - used)}')

    for id, entry in equipment.items():
        expect(entry['side'] in ('UA', 'RU', 'both'), f'{id} has no side')
        expect(len(entry['short']) <= SHORT_LIMIT, f'{id} is too long for a glance: {entry["short"]}')
        expect(len(entry['card']['history']) == HISTORY_SENTENCES, f'{id} needs {HISTORY_SENTENCES} sentences of history')
        for part in ('specs', 'goodAt', 'badAt'):
            expect(entry['card'][part], f'{id} has nothing under {part}')
        for step in ('first', 'some', 'known'):
            expect(entry['manual'][step], f'{id} reveals nothing at the step {step}')
        check_manual(id, entry)

    kinds = rule_kinds()
    with_card = [entry['kind'] for entry in equipment.values() if 'kind' in entry]
    explained = [weapon for entry in equipment.values() for weapon in entry.get('explains', [])]
    expect(len(set(with_card)) == len(with_card), 'two cards for the same kind of unit')
    expect(len(set(explained)) == len(explained), 'two cards explain the same weapon')
    expect(set(with_card) <= {kind['id'] for kind in kinds}, 'a card for a kind of unit that the rules do not have')
    for kind in kinds:
        expect(kind['onFoot'] or kind['id'] in with_card, f'no card for {kind["id"]}')
        for weapon in kind['weapons']:
            expect(weapon in explained, f'no card explains {weapon} of {kind["id"]}')


def count_sources(equipment, sources):
    count = Counter(source for _, row in facts(equipment) for source in row['sources'])
    for source, behind in count.most_common():
        print(f'{behind:4}  {sources[source]["title"]}')
    total = sum(1 for _ in facts(equipment))
    odin = sum(any(source.startswith('odin-') for source in row['sources']) for _, row in facts(equipment))
    print(f'{total} facts on {len(equipment)} cards, {odin} of them backed by ODIN')


# ── People and the first morning ──

def check_people(people):
    names = [person['name'] for person in people.values()]
    expect(len(set(names)) == len(names), 'two people have the same name')
    for id, person in people.items():
        for kind in SAID_BY_EVERYBODY:
            expect(person['lines'].get(kind), f'{id} has nothing to say for {kind}')
    for id in ('iryna', 'bohdan', 'sergeant'):
        for kind in ('zakharLived', 'zakharDied'):
            expect(people[id]['lines'].get(kind), f'{id} has nothing to say for {kind}')


def check_first_morning(morning, people):
    expect({id for id, person in people.items() if person.get('firstMorning')} == set(morning['people']), 'the people of the first morning differ between the files')
    scenes = morning['scenes']
    ids = [scene['id'] for scene in scenes]
    expect(len(set(ids)) == len(ids), 'two scenes have the same id')
    expect([scene['part'] for scene in scenes] == sorted((scene['part'] for scene in scenes), key=PARTS.index), 'the scenes are out of order')
    expect(sum('scripted' in scene for scene in scenes) == 1, 'exactly one hit in the game is scripted')
    for scene in scenes:
        for line in scene['lines']:
            expect(line['who'] in (*morning['people'], *STATIONS), f'{scene["id"]}: nobody is called {line["who"]}')
            expect(set(line.get('if', '').split()) <= CONDITIONS, f'{scene["id"]} has an unknown condition: {line}')
            expect(len(line['text']) <= SPOKEN_LIMIT, f'{scene["id"]}: too long to say in one breath: {line["text"]}')


# ── Radio, shouts and prisoners ──

def check_radio(radio):
    seen = Counter(line['text'] for group in ('battle', 'enemy', 'net') for event in radio[group].values() for line in event['lines'])
    for text, times in seen.items():
        expect(times == 1 or len(text.split()) == 1, f'heard in {times} places: {text}')
    for event_id, event in radio['battle'].items():
        lines = event['lines']
        expect(len(lines) >= EVENT_LINES, f'{event_id} has only {len(lines)} lines')
        for line in lines:
            expect(len(line['text'].split()) <= SHOUT_WORDS, f'{event_id}: too long to shout: {line["text"]}')
    for group in ('battle', 'enemy', 'net'):
        for event in radio[group].values():
            expect(all(line['voice'] in radio['voices'] for line in event['lines']), f'unknown voice in "{event["when"]}"')
    expect(sum(len(event['lines']) for event in radio['battle'].values()) >= BATTLE_LINES, f'fewer than {BATTLE_LINES} lines for a battle')


def check_prisoners(prisoners):
    natures = {'frightened', 'tired', 'silent', 'liar', 'officer'}
    met = {(meeting['prisoner'], meeting['questioner']) for meeting in prisoners['meetings']}
    for nature in natures:
        for questioner in ('calm', 'hothead'):
            expect((nature, questioner) in met, f'no meeting of a {questioner} questioner with a prisoner of the kind {nature}')
    for role, known in prisoners['knows'].items():
        expect(known['tells'] and known['doesNotKnow'], f'{role} needs things he knows and things he does not know')


# ── Names ──

def check_names(names):
    for people in (names['ukrainian'], names['russian']):
        for list_name, entries in people.items():
            if isinstance(entries, list):
                keys = [entry if isinstance(entry, str) else entry['m'] for entry in entries]
                expect(len(set(keys)) == len(keys), f'a name stands twice under {list_name}')
        for pair in people['surnamesByGender']:
            expect(pair['f'].endswith('a') and pair['m'] != pair['f'], f'the form for a woman looks wrong: {pair}')
    stations = [station['name'] for station in names['callSigns']['stations']]
    expect(len(set(stations)) == len(stations), 'two stations have the same call sign')


def main():
    sources, equipment = load('sources.json'), load('equipment.json')
    if '--count' in sys.argv:
        return count_sources(equipment, sources)
    people, morning, radio, prisoners, names, campaign = (load(f'{name}.json') for name in ('people', 'first_morning', 'radio', 'prisoners', 'names', 'campaign'))
    for name, data in (('equipment', equipment), ('people', people), ('first_morning', morning), ('radio', radio), ('prisoners', prisoners), ('names', names), ('campaign', campaign)):
        check_style(name, data)
    check_equipment(equipment, sources)
    check_people(people)
    check_first_morning(morning, people)
    for name, data in (('radio', radio), ('prisoners', prisoners), ('campaign', campaign)):
        check_placeholders(name, data)
    check_radio(radio)
    check_prisoners(prisoners)
    check_names(names)
    for problem in problems:
        print(problem)
    print(f'{len(problems)} problems' if problems else 'all words are in order')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
