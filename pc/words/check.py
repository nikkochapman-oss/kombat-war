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
HISTORY_SENTENCES = 3
REFERENCES = ('kind', 'explains', 'sources')    # fields that hold ids and names from other files, never shown to the player
FORBIDDEN = {
    'a dash': re.compile('[\u2013\u2014]'),
    'an exclamation mark': re.compile('!'),
    'the word that is a sector of fire here': re.compile('overwatch', re.I),
    'two spaces': re.compile('  '),
    "a maker's name": re.compile(r'\b(oerlikon|rheinmetall|saab|raytheon|nammo|kalashnikov|uralvagonzavod|zala|deviro|krauss|bushmaster|krupp|luch|bae)\b', re.I),
}
RULE_KINDS = """
const { rules } = require('./tests/core/load');
const kinds = { ...rules.KINDS, ...require('./tools/pc/soldiers').KINDS };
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
            if key not in REFERENCES:
                yield from strings(part, f'{path}/{key}')
    elif isinstance(value, list):
        for index, part in enumerate(value):
            yield from strings(part, f'{path}/{index}')


def check_style(name, data):
    for path, text in strings(data):
        for what, pattern in FORBIDDEN.items():
            expect(not pattern.search(text), f'{name}{path} has {what}: {text}')
        expect(text == text.strip() and text, f'{name}{path} is empty or has spaces at its ends')


def rule_kinds():
    done = subprocess.run(['node', '-e', RULE_KINDS], cwd=ROOT, capture_output=True, text=True, check=True)
    return json.loads(done.stdout)


def facts(equipment):
    """Every fact on every card with its sources."""
    for id, entry in equipment.items():
        for part, rows in entry['card'].items():
            for row in rows:
                yield f'{id}/{part}', row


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
    for source, facts_behind in count.most_common():
        print(f'{facts_behind:4}  {sources[source]["title"]}')
    total = sum(1 for _ in facts(equipment))
    odin = sum(any(source.startswith('odin-') for source in row['sources']) for _, row in facts(equipment))
    print(f'{total} facts on {len(equipment)} cards, {odin} of them backed by ODIN')


def main():
    sources, equipment = load('sources.json'), load('equipment.json')
    if '--count' in sys.argv:
        return count_sources(equipment, sources)
    check_style('equipment.json', equipment)
    check_equipment(equipment, sources)
    for problem in problems:
        print(problem)
    print(f'{len(problems)} problems' if problems else 'all words are in order')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
