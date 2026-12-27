"""Plays the test battle in a real browser, fails on any page error and takes pictures. Run build.sh first.

    python3 pc/test-battle/smoke.py [folder for pictures] [--phone] [--rounds 10]

Needs Playwright for Python and Google Chrome. Chrome draws in software here, which is slow, so it asks for reduced motion.
"""

import argparse
import functools
import http.server
import threading
import time
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[2]
PAGE = ROOT / 'build' / 'test-battle'
CHROME_ARGS = ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist']
MISSIONS = ['assault', 'hold', 'raid', 'contact']  # in the order of the briefing
IDLE = 'TestBattle.isBusy === false'

# The first order that every one of the player's people can carry out, tried in this order.
ORDERS = """() => {
    const { rules, state } = TestBattle, orders = [];
    const foes = state.units.filter(unit => unit.side === 1);
    for (const unit of state.units.filter(unit => unit.side === 0 && !unit.allied)) {
        const options = rules.ask(`options ${unit.id}`);
        const aid = options.aid.find(casualty => !casualty.treat);
        if (aid) { orders.push(`treat ${unit.id} ${aid.id}`); continue; }
        let best = null;
        for (const { id, why } of options.weapons) if (!why && id !== 'frag' && id !== 'smokeg') for (const foe of foes) {
            const aim = rules.ask(`aim ${unit.id} ${id} ${foe.id}`);
            if (!aim.why && aim.p > (best?.p ?? .15)) best = { p: aim.p, order: `fire ${unit.id} ${id} ${foe.id}` };
        }
        if (best) orders.push(best.order);
        else if (!options.launch && unit.drones) orders.push(`launch ${unit.id}`);
        else if (!options.weapons[0].sector && !unit.sector) orders.push(`sector ${unit.id} ${options.weapons[0].id} ${unit.x} ${unit.z - 90}`);
    }
    return orders;
}"""


def serve():
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *_):
            pass

    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Quiet, directory=PAGE))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return f'http://127.0.0.1:{server.server_port}'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('pictures', nargs='?', default='/tmp/test-battle', type=Path)
    parser.add_argument('--phone', action='store_true')
    parser.add_argument('--rounds', type=int, default=10)
    parser.add_argument('--seed', type=int, default=5)
    parser.add_argument('--mission', choices=MISSIONS, default='assault')
    options = parser.parse_args()
    options.pictures.mkdir(parents=True, exist_ok=True)
    look = f"{'phone' if options.phone else 'pc'}-{options.mission}"
    size = {'width': 390, 'height': 780} if options.phone else {'width': 1280, 'height': 760}
    problems = []

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path='/usr/bin/google-chrome', args=CHROME_ARGS)
        page = browser.new_context(viewport=size, reduced_motion='reduce', has_touch=options.phone, is_mobile=options.phone).new_page()
        page.set_default_timeout(180_000)
        page.on('pageerror', lambda error: problems.append(str(error)))
        page.on('response', lambda answer: answer.status >= 400 and 'favicon' not in answer.url and problems.append(f'{answer.status} {answer.url}'))
        picture = lambda name: page.screenshot(path=options.pictures / f'{look}-{name}.png')
        page.goto(f'{serve()}/index.html?seed={options.seed}')
        page.wait_for_selector('text=Begin >> nth=0')
        picture('briefing')
        page.click(f"text=Begin >> nth={MISSIONS.index(options.mission)}")
        page.wait_for_timeout(1500)
        picture('start')
        tap = page.touchscreen.tap if options.phone else page.mouse.click
        middle = size['width'] / 2
        if not options.phone:
            page.mouse.move(middle, size['height'] * .42)
            page.wait_for_timeout(500)
            picture('hover')
        tap(middle, size['height'] * .42)
        page.wait_for_timeout(700)
        if options.phone:
            picture('preview')
            tap(middle, size['height'] * .42)
        page.wait_for_function(IDLE)
        assert page.evaluate('!(TestBattle.state.units.find(unit => unit.uid === 1)?.points >= 12)'), 'the leader has not moved'

        start = time.time()
        for _ in range(options.rounds):
            round_now = page.evaluate('TestBattle.state.turn')
            for order in page.evaluate(ORDERS):
                page.evaluate('order => TestBattle.give(order)', order)
                page.wait_for_function(IDLE)
                if page.evaluate('Boolean(TestBattle.state.over)'):
                    break
            picture(f'round-{round_now}')
            if page.evaluate('Boolean(TestBattle.state.over)'):
                break
            page.click('#end')
            page.wait_for_function(f'{IDLE} && (TestBattle.state.over || TestBattle.state.turn > {round_now})', timeout=90_000)
            state = page.evaluate('({ mine: TestBattle.state.units.filter(u => u.uid).length, foes: TestBattle.state.units.filter(u => u.side).length, down: TestBattle.state.casualties.map(c => `${c.name}/${c.uid}`) })')
            print(f'round {round_now}: {time.time() - start:.0f} s', state, flush=True)
            if page.evaluate('Boolean(TestBattle.state.over)'):
                break
        if page.evaluate('Boolean(TestBattle.state.over)'):
            page.wait_for_selector('text=Play again')
            picture('end')
        browser.close()
    print('\n'.join(problems) or 'no page errors')
    raise SystemExit(bool(problems))


if __name__ == '__main__':
    main()
