"""Plays the test battle in a real browser, fails on any page error and takes pictures. Run build.sh first.

    python3 pc/test-battle/smoke.py [folder for pictures] [--phone] [--rounds 10] [--mission hold]
    python3 pc/test-battle/smoke.py [folder for pictures] --kits [--phone]       chooses the loadout for Hold and uses what is new in it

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
MISSIONS = ['assault', 'hold', 'raid', 'contact', 'drones']  # in the order of the briefing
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
        else if (options.weapons.length && !options.weapons[0].sector && !unit.sector) orders.push(`sector ${unit.id} ${options.weapons[0].id} ${unit.x} ${unit.z - 90}`);
    }
    return orders;
}"""

# Names of the player's people who cannot be seen: outside the picture, or under a panel.
HIDDEN = """() => {
    const { state, camera } = TestBattle;
    const panels = ['bar', 'dock', ...(innerWidth > 760 ? [] : ['group'])].map(id => document.getElementById(id).getBoundingClientRect());
    panels.push(...[...document.querySelectorAll('#group button')].map(button => button.getBoundingClientRect()));
    const isUnder = ({ x, y }) => panels.some(({ left, right, top, bottom }) => x > left - 5 && x < right + 5 && y > top - 5 && y < bottom + 5);
    return state.units.filter(unit => unit.uid).filter(({ x, z }) => {
        const at = camera.project(x, surface(x, z) + 1, z);
        return at.x < 5 || at.x > innerWidth - 5 || at.y < 5 || at.y > innerHeight - 5 || isUnder(at);
    }).map(unit => unit.name);
}"""

# A spot in the picture to which the leader can go, away from everybody's figure and from the panels.
FREE_SPOT = """() => {
    const { rules, state, camera, figures } = TestBattle;
    const leader = state.units.find(unit => unit.uid === 1);
    for (const distance of [14, 20, 26]) for (let turn = 0; turn < 6.2; turn += .4) {
        const x = leader.x + Math.sin(turn) * distance, z = leader.z - Math.cos(turn) * distance;
        const at = { ...camera.project(x, surface(x, z), z) };
        const isOpen = document.elementFromPoint(at.x, at.y)?.id === 'view' && !figures.pick(at.x, at.y);
        if (isOpen && rules.ask(`route ${leader.id} ${x} ${z}`).path.length) return at;
    }
}"""


def begin(page, picture, tap, options):
    """Begins with what is suggested, looks whether everybody can be seen, and sends the leader somewhere."""
    page.click(f"text=Begin >> nth={MISSIONS.index(options.mission)}")
    page.wait_for_timeout(1500)
    picture('start')
    hidden = page.evaluate(HIDDEN)
    assert not hidden, f'cannot be seen at the start: {hidden}'
    spot = page.evaluate(FREE_SPOT)
    if not options.phone:
        page.mouse.move(spot['x'], spot['y'])
        page.wait_for_timeout(500)
        picture('hover')
    tap(spot['x'], spot['y'])
    page.wait_for_timeout(700)
    if options.phone:
        picture('preview')
        assert page.evaluate("document.getElementById('dock').classList.contains('folded')"), 'the panel is in the way of the map'
        tap(spot['x'], spot['y'])
    page.wait_for_function(IDLE)
    assert page.evaluate('!(TestBattle.state.units.find(unit => unit.uid === 1)?.points >= 12)'), 'the leader has not moved'


def use_new_kit(page, picture, press, is_phone):
    """Packs a mortar, bombs, a quadcopter, a shotgun and a jammer in Hold, and uses all of it by the buttons."""
    def idle():
        page.wait_for_function(IDLE)

    def choose(uid):
        page.evaluate('uid => TestBattle.choose(TestBattle.state.units.find(unit => unit.uid === uid))', uid)

    def order(name):
        page.get_by_role('button', name=name, exact=True).click()

    def order_at(x, z, name):
        """Taps the field, and on a phone a second time, after the plan has been shown."""
        page.evaluate('([x, z]) => { Object.assign(TestBattle.camera.pose, { x, z }); TestBattle.camera.apply(); }', [x, z])
        at = page.evaluate('([x, z]) => ({ ...TestBattle.camera.project(x, surface(x, z), z) })', [x, z])
        if is_phone:
            press(at['x'], at['y'])
        else:
            page.mouse.move(at['x'], at['y'])
        page.wait_for_timeout(300)
        picture(name)
        press(at['x'], at['y'])

    page.click(f"text=Who carries what >> nth={MISSIONS.index('hold')}")
    picture('loadout')
    for name, loads in {'Taras': [('One less', 'NLAWs'), ('One more', '60 mm mortar')], 'Petro': [('One less', 'M72s'), ('One more', 'mortar bombs'), ('One more', 'mortar bombs')], 'Nadia': [('One more', 'quadcopters')],
                        'Olena': [('One more', 'jammer')], 'Bohdan': [('One less', 'NLAWs'), ('One more', 'FPVs on radio')], 'Iryna': [('One more', 'shotgun')]}.items():
        card = page.locator('.kits section', has_text=name)
        card.get_by_role('button', name='Change').click()
        for step, load in loads:
            card.get_by_role('button', name=f'{step}: {load}', exact=True).click()
        picture(f'loadout-{name}')
        card.get_by_role('button', name='Done').click()
    page.click('.go >> text=Begin')
    page.wait_for_timeout(1500)
    picture('packed')

    choose(5)
    order('Launch Quadcopter')
    idle()
    picture('quadcopter')
    assert page.evaluate("TestBattle.state.units.some(unit => unit.kind === 'quad')"), 'the quadcopter is not in the air'

    choose(1)
    order('Jammer on')
    idle()
    picture('jammer')
    order('Jammer off')
    idle()
    order('Call for fire')
    picture('call')
    page.click('#radio-set button >> nth=0')
    order_at(500, 770, 'call-place')
    page.wait_for_selector('text=Yes, fire')
    picture('confirm')
    order('Yes, fire')
    idle()
    picture('called')
    assert page.evaluate('TestBattle.state.fires.length') == 1, 'no fire has been called'

    choose(3)
    order('60 mm mortar')
    order_at(500, 660, 'mortar')
    idle()
    picture('mortar-fired')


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
    parser.add_argument('--kits', action='store_true')
    parser.add_argument('--mission', choices=MISSIONS, default='assault')
    options = parser.parse_args()
    options.pictures.mkdir(parents=True, exist_ok=True)
    look = f"{'phone' if options.phone else 'pc'}-{'kits' if options.kits else options.mission}"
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
        tap = page.touchscreen.tap if options.phone else page.mouse.click
        if options.kits:
            use_new_kit(page, picture, tap, options.phone)
        else:
            begin(page, picture, tap, options)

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
            if page.is_visible('text=still wait for your call'):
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
