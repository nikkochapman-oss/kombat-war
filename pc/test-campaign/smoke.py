"""Plays a whole campaign on the page in a real browser, fails on any page error and takes pictures. Run build.sh first.

    python3 pc/test-campaign/smoke.py [folder for pictures] [--width 390] [--seed 5] [--fights 1]

Needs Playwright for Python and Google Chrome.
"""

import argparse
from pathlib import Path

from playwright.sync_api import sync_playwright

PAGE = Path(__file__).resolve().parents[2] / 'build' / 'test-campaign' / 'index.html'
LONGEST = 60        # days
SMALLEST_TAP = 40   # pixels
SMALLEST_TEXT = 12
MOST_ROUNDS = 45
CHROME_ARGS = ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'] # the battle is drawn in 3D

# Everybody goes towards his own edge of the map, one after the other.
WALK_OUT = """async () => {
    const { bottom } = TestBattle.area;
    for (const { id, uid } of TestBattle.state.units) {
        const unit = TestBattle.unitOf(id);
        if (uid && unit && !unit.allied && !TestBattle.state.over) await TestBattle.give(`move ${id} ${unit.x} ${bottom - 6}`);
    }
}"""

# Everything that is too wide for the page, too small to tap or to read, or still has a gap or a key where words should be.
FAULTS = """([tap, size]) => {
    const isSeen = node => node.getClientRects().length > 0;
    const faults = [];
    const width = document.documentElement.clientWidth;
    for (const node of document.querySelectorAll('body *')) {
        if (!isSeen(node)) continue;
        const box = node.getBoundingClientRect();
        if (box.right > width + 1 && !node.closest('svg')) faults.push(`too wide: ${node.tagName} ${node.className} ${node.textContent.slice(0, 40)}`);
        if (node.matches('button, select, summary') && box.height < tap) faults.push(`too small to tap: ${node.textContent.slice(0, 40)}`);
        const text = [...node.childNodes].filter(part => part.nodeType === 3).map(part => part.data).join('').trim();
        const shrunk = node.closest('#map') ? document.getElementById('map').getBoundingClientRect().width / 400 : 1;
        if (text && parseFloat(getComputedStyle(node).fontSize) * shrunk < size - .6) faults.push(`too small to read: ${text}`);
        if (/undefined|null|NaN|[{}]|[a-z][A-Z]/.test(text)) faults.push(`not in words: ${text}`);
    }
    return [...new Set(faults)];
}"""


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('pictures', nargs='?', default='/tmp/test-campaign', type=Path)
    parser.add_argument('--width', type=int, default=390)
    parser.add_argument('--seed', type=int, default=5)
    parser.add_argument('--fights', type=int, default=0, help='so many of the first battles are fought on the page of the test battle')
    options = parser.parse_args()
    options.pictures.mkdir(parents=True, exist_ok=True)
    is_phone = options.width < 900
    problems = []

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path='/usr/bin/google-chrome', args=CHROME_ARGS)
        size = {'width': options.width, 'height': 844 if is_phone else 900}
        page = browser.new_context(viewport=size, has_touch=is_phone, is_mobile=is_phone, reduced_motion='reduce').new_page()
        page.on('pageerror', lambda error: problems.append(f'page error: {error}'))
        page.on('console', lambda message: message.type == 'error' and problems.append(f'console: {message.text}'))

        def look(name, picture=False):
            problems.extend(f'{name}: {fault}' for fault in page.evaluate(FAULTS, [SMALLEST_TAP, SMALLEST_TEXT]))
            if not picture:
                return
            if page.locator('#sheet').is_visible(): # it scrolls by itself, so the window has to be as high as the sheet
                page.set_viewport_size({'width': options.width, 'height': page.evaluate('document.getElementById("sheet").scrollHeight')})
            page.screenshot(path=options.pictures / f'{options.width}-{name}.png', full_page=True)
            page.set_viewport_size(size)

        def turn_to(name):
            page.click(f'#tabs [data-panel={name}]')

        def open_card(card):
            if card.get_attribute('open') is None:
                card.locator('summary').click()

        def close_sheets():
            while page.locator('#sheet').is_visible():
                if page.locator('#sheet >> text=How it ended').count():
                    return
                if page.locator('#sheet button >> text=On paper').count():
                    page.click('#sheet button >> text=On paper')
                    continue
                button = page.locator('#sheet button.main')
                (button if button.count() else page.locator('#sheet .candidate button')).first.click()

        def fight_it():
            """Leaves the battle before it begins and in the middle, and finds it waiting as it was, also after the page has been closed. Then only ends turns until it is over."""
            opened = lambda: page.frame_locator('iframe')
            page.click('#sheet button >> text=Fight it')
            opened().locator('button >> text=Begin').wait_for(timeout=60_000)
            opened().locator('button >> text=Leave it for now').click()
            page.reload()
            page.click('text=Go on where you were')
            page.click('#sheet button >> text=Fight it')
            opened().locator('button >> text=Begin').wait_for(timeout=60_000)
            page.screenshot(path=options.pictures / f'{options.width}-battle-orders.png')
            opened().locator('button >> text=Begin').click()
            frame = page.frames[-1]
            ready = 'TestBattle.isBusy === false'
            how_it_is = 'JSON.stringify(TestBattle.rules.ask("state"))'
            frame.wait_for_function(ready, timeout=60_000)
            page.wait_for_timeout(2500)
            page.screenshot(path=options.pictures / f'{options.width}-battle-start.png')
            frame.evaluate("TestBattle.give('retreat')")
            frame.wait_for_function(ready, timeout=60_000)
            frame.evaluate('TestBattle.endTurn()')
            frame.wait_for_function(ready, timeout=180_000)
            left = frame.evaluate(how_it_is)
            page.reload()
            page.click('text=Go on where you were')
            assert not page.locator('#sheet button >> text=On paper').count(), 'a battle that has begun can still be settled on paper'
            page.click('#sheet button >> text=Back to the battle')
            opened().locator('button >> text=Back to the battle').click(timeout=60_000)
            frame = page.frames[-1]
            frame.wait_for_function(ready, timeout=60_000)
            assert frame.evaluate(how_it_is) == left, 'the battle does not go on where it was left'
            for _ in range(MOST_ROUNDS):
                frame.wait_for_function(ready, timeout=180_000)
                if frame.evaluate('Boolean(TestBattle.state.over)'):
                    break
                assert frame.evaluate('TestBattle.state.side') == 0, 'the player has no turn'
                frame.evaluate(WALK_OUT)
                if not frame.evaluate('Boolean(TestBattle.state.over)'):
                    frame.evaluate('TestBattle.endTurn()')
            opened().locator('button >> text=Back to the district').wait_for(timeout=60_000)
            page.screenshot(path=options.pictures / f'{options.width}-battle-end.png')
            opened().locator('button >> text=Back to the district').click()
            page.wait_for_selector('iframe', state='detached')

        page.goto(f'{PAGE.as_uri()}?seed={options.seed}')
        look('beginning', True)
        page.click('#sheet >> text=Planner >> nth=0')
        page.click('#sheet >> text=Knows his people')
        assert page.locator('#sheet button.main').get_attribute('aria-disabled') == 'true', 'a second strength is free'
        page.click('#sheet >> text=Talker')
        page.click('#sheet button.main')
        look('arrival', True)
        close_sheets()
        page.reload()
        page.click('text=Go on where you were')

        battles = 0
        has_ended = lambda: page.evaluate('Boolean(TestCampaign.ask("picture").epilogue)')
        for day in range(LONGEST):
            show = day in (0, 6)
            if has_ended():
                break
            for name in (['map'] if is_phone else []) + ['people', 'brigade', 'today']:
                turn_to(name)
                look(f'day-{day}-{name}', show)
            if day == 1:
                turn_to('people')
                open_card(page.locator('#people .card').nth(1))
                look('person', True)
                turn_to('brigade')
                page.locator('#brigade .asks button').first.click()
                turn_to('today')
            if day % 3 == 2 and is_phone:
                turn_to('map')
            if day % 3 == 2:
                page.locator('#map .place.them .touch').nth(1).click()
                look(f'day-{day}-place', day == 2)
                turn_to('today')
            cards = page.locator('#today .card')
            for index in range(cards.count()):
                card = cards.nth(index)
                open_card(card)
                go = card.locator('.launch button.main')
                if go.count() and go.get_attribute('aria-disabled') is None:
                    look(f'day-{day}-launch', battles == 0)
                    go.click()
                    on_paper = page.locator('#sheet button >> text=On paper')
                    if on_paper.count() and battles < options.fights:
                        look(f'day-{day}-how', True)
                        fight_it()
                    elif on_paper.count():
                        on_paper.click()
                    look(f'day-{day}-outcome', battles in (0, 5))
                    battles += 1
                    break
            close_sheets()
            if has_ended():
                break
            turn_to('brigade')
            for _ in range(page.evaluate('TestCampaign.ask("picture").captives.length')):
                prisoner = page.locator('#brigade .card').first
                open_card(prisoner)
                look(f'day-{day}-prisoner', True)
                prisoner.locator('text=Talk to him').click()
                look(f'day-{day}-prisoner-asked', True)
                close_sheets()
                prisoner.locator('text=Hand over to brigade').click()
                close_sheets()
            page.click('#endDay')
            anyway = page.locator('text=End the day anyway')
            if anyway.is_visible():
                anyway.click()
            close_sheets()
        assert has_ended(), 'the campaign has not ended'
        look('end', True)
        browser.close()
    print(f'{battles} battles in {day + 1} days')
    print('\n'.join(dict.fromkeys(problems)) or 'no page errors')
    raise SystemExit(bool(problems))


if __name__ == '__main__':
    main()
