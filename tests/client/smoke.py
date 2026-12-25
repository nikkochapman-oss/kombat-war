"""Plays the 3D battle in a real browser and fails on any page error.

    python3 tests/client/smoke.py               every test
    python3 tests/client/smoke.py undo rotate   only tests whose name contains one of the words
    python3 tests/client/smoke.py --battles 5   plays five full battles instead of one, to look for leaks

Needs Playwright for Python and Google Chrome. Chrome draws in software here, which is slow, so the page asks for
reduced motion and draws at half size.
"""

import argparse
import asyncio
import functools
import http.server
import json
import sys
import threading
import time
from pathlib import Path

from playwright.async_api import async_playwright

ROOT = Path(__file__).resolve().parents[2]
CHROME = '/usr/bin/google-chrome'
CHROME_ARGS = [
    '--use-gl=angle',
    '--use-angle=swiftshader',
    '--enable-unsafe-swiftshader',
    '--ignore-gpu-blocklist',
]
PORTRAIT = {'width': 390, 'height': 760}
LANDSCAPE = {'width': 760, 'height': 390}
SAVE_KEY = 'kombat-3d-1'
TIMEOUT_MS = 90_000

# Runs in the page before anything else: finds open ground, and builds small battles on it.
SETUP_SCRIPT = """
window.Smoke = {
    // A stretch of open field, 250 m long and clear to see across, running east from the point returned.
    openField() {
        for (let z = 860; z < 1300; z += 10) for (let x = 60; x < 700; x += 10) {
            let isOpen = true;
            for (let d = -20; d <= 250 && isOpen; d += 5)
                for (const side of [-30, 0, 30]) if (kindAt(x + d, z + side) !== G.FIELD) isOpen = false;
            if (isOpen && clear({ smokes: [] }, { x, z }, 2, { x: x + 240, z }, 1)) return { x, z };
        }
        throw new Error('the map has no open field');
    },
    // units: [side, kind, metres east of the field's corner, metres south]. All of side 0 act first, together.
    battle(faction, units) {
        const field = Smoke.openField(), battle = newBattle(faction);
        battle.units = [];
        for (const [side, kind, east, south] of units) {
            const unit = addUnit(battle, side, kind, field.x + east, field.z + south);
            unit.face = side ? -Math.PI / 2 : Math.PI / 2;
        }
        battle.order = battle.units.map(({ id, side }) => ({ id, side, score: 9, why: ['Sensors +2'] }));
        battle.order.sort((a, b) => a.side - b.side);
        battle.at = 0;
        battle.side = battle.order[0].side;
        return battle;
    },
    unit: kind => KW.S.units.find(unit => unit.k === kind),
    look(x, z, distance = 300) {
        KW.cam.x = x;
        KW.cam.z = z + 20;
        KW.cam.d = distance;
        KW.cam.yaw = 0;
        KW.aimCamera();
    },
    // where on the screen a spot on the ground is, after moving the camera there
    screenOf(x, z, height = 3) {
        Smoke.look(x, z);
        return KW.onScreen(x, surface(x, z) + height, z);
    },
};
"""


class Site(http.server.SimpleHTTPRequestHandler):
    """The repository over HTTP. Under /strict/ every page is sandboxed and may load nothing from elsewhere."""

    def log_message(self, *args):
        pass

    def translate_path(self, path):
        return super().translate_path(path.replace('/strict/', '/', 1))

    def end_headers(self):
        if self.path.startswith('/strict/') and self.path.endswith('.html'):
            here = f'http://{self.headers["Host"]}'
            policy = f"default-src 'none'; script-src {here}; style-src {here}; img-src {here} data:; sandbox allow-scripts"
            self.send_header('Content-Security-Policy', policy)
        super().end_headers()


class Game:
    """One browser page with the game in it."""

    def __init__(self, browser, address):
        self.browser = browser
        self.address = address
        self.errors = []

    async def open(self, path='battlefield.html', viewport=PORTRAIT, before=''):
        context = await self.browser.new_context(
            viewport=viewport, device_scale_factor=0.5, has_touch=True, is_mobile=True, reduced_motion='reduce'
        )
        self.page = page = await context.new_page()
        page.set_default_timeout(TIMEOUT_MS)
        page.on('pageerror', lambda error: self.errors.append(str(error.stack)[:600]))
        page.on('console', self.note_console)
        await page.route('**/fonts.googleapis.com/**', lambda route: route.abort())
        await page.add_init_script(SETUP_SCRIPT + before)
        await page.goto(f'{self.address}/{path}')
        await self.ready()
        return self

    def note_console(self, message):
        is_missing_font = 'ERR_' in message.text or 'fonts.googleapis.com' in message.text
        if message.type == 'error' and not is_missing_font:
            self.errors.append(message.text[:400])

    async def ready(self):
        await self.until('window.KW && !document.getElementById("load")')

    async def close(self):
        await self.page.context.close()

    async def js(self, script, argument=None):
        return await self.page.evaluate(script, argument)

    async def begin(self, faction, units):
        await self.js(
            """([faction, units]) => {
                document.getElementById('menu').close();
                KW.begin(Smoke.battle(faction, units));
            }""",
            [faction, units],
        )
        await self.idle()

    async def reload(self):
        """Loads the page again and expects the saved battle back."""
        started = await self.js('KW.S.units.map(unit => unit.id).join()')
        await self.page.reload()
        await self.ready()
        check(not await self.js('document.getElementById("menu").open'), 'the saved battle was not taken up')
        now = set((await self.js('KW.S.units.map(unit => unit.id).join()')).split(','))
        check(now <= set(started.split(',')), 'another battle came back')

    async def until(self, condition, timeout=TIMEOUT_MS / 1000, every=0.02):
        """Waits for a JavaScript expression to hold. Asks from outside, so it also works under a strict policy."""
        end = time.time() + timeout
        while not await self.js(f'Boolean({condition})'):
            check(time.time() < end, f'gave up waiting for {condition}')
            await asyncio.sleep(every)

    async def idle(self):
        """Waits until the player may give orders again, or the battle is over."""
        await self.until('!KW.busy')

    async def start_fighting(self):
        """Leaves the units where they are and starts the first round."""
        await self.until('KW.S.started && !KW.busy')
        check(await self.js('KW.S.setup'), 'a new battle should open with the set-up phase')
        await self.page.click('#b-end')
        await self.until('!KW.S.setup')
        await self.idle()

    async def tap(self, x, z, height=3):
        at = await self.js('([x, z, height]) => Smoke.screenOf(x, z, height)', [x, z, height])
        await self.page.touchscreen.tap(at['x'], at['y'])

    async def select(self, kind):
        await self.js('kind => KW.select(Smoke.unit(kind).id)', kind)

    async def unit(self, kind):
        return await self.js('kind => Smoke.unit(kind)', kind)

    async def first_mover(self):
        """A unit that may act now, on the ground if there is one."""
        return await self.js('active(KW.S).find(unit => !KINDS[unit.k].air) || active(KW.S)[0]')

    async def pick_weapon(self, weapon):
        await self.js('id => document.querySelector(`#bar [data-w="${id}"]`).click()', weapon)

    async def press(self, name, value):
        """Presses the button in the weapon bar with data-task or data-shape."""
        await self.js('([name, value]) => document.querySelector(`#bar [data-${name}="${value}"]`).click()', [name, value])

    async def confirm(self):
        await self.page.click('#b-do')

    async def info(self):
        return ' | '.join((await self.page.inner_text('#info')).split('\n'))

    async def saved(self):
        return json.loads(await self.js(f'localStorage.getItem("{SAVE_KEY}")') or 'null')

    async def touch(self, kind, *fingers):
        """Real touch events. For 'touchEnd' list the fingers that lift, as (id, x, y)."""
        if not hasattr(self, 'devtools'):
            self.devtools = await self.page.context.new_cdp_session(self.page)
        points = [{'id': i, 'x': x, 'y': y} for i, x, y in fingers]
        await self.devtools.send('Input.dispatchTouchEvent', {'type': kind, 'touchPoints': points})

    async def heap(self):
        """Megabytes of page memory in use, after a clean-up."""
        session = await self.page.context.new_cdp_session(self.page)
        await session.send('HeapProfiler.collectGarbage')
        used = (await session.send('Runtime.getHeapUsage'))['usedSize']
        await session.detach()
        return round(used / 1e6, 1)

    async def view(self):
        return await self.js('({ x: KW.cam.x, z: KW.cam.z, d: KW.cam.d, yaw: KW.cam.yaw })')


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def near(a, b, slack):
    return abs(a - b) <= slack


TESTS = []


def test(function):
    TESTS.append(function)
    return function


# ── Orders ──


@test
async def move_and_undo(game):
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'mtlb', 0, 40], [1, 'ruSquad', 600, -700]])
    start = await game.unit('t64')
    await game.select('t64')
    await game.tap(start['x'] + 60, start['z'], 0)
    check('Move' in await game.info(), f'no path was planned: {await game.info()}')
    await game.confirm()
    await game.idle()
    moved = await game.unit('t64')
    check(moved['x'] > start['x'] + 40 and moved['left'] < start['left'], 'the tank did not move')
    check((await game.saved())['units'][0]['x'] == moved['x'], 'the move was not saved')

    await game.page.click('#b-undo')
    check(await game.unit('t64') == start, 'undo did not bring back the exact state')
    check((await game.saved())['units'][0]['x'] == start['x'], 'the undo was not saved')
    check(await game.page.is_disabled('#b-undo'), 'nothing is left to undo')

    # two moves by two units come back one at a time, and a shot closes the book on them
    other = await game.unit('mtlb')
    for kind in ('t64', 'mtlb'):
        await game.select(kind)
        at = await game.unit(kind)
        await game.tap(at['x'] + 50, at['z'], 0)
        await game.tap(at['x'] + 50, at['z'], 0)  # a second tap on the end of the path moves
        await game.idle()
    await game.page.click('#b-undo')
    check(await game.unit('mtlb') == other, 'the last move comes back first')
    check((await game.unit('t64'))['x'] > start['x'] + 30, 'the first move still stands')
    await game.select('t64')
    await game.pick_weapon('smoke')
    await game.tap(start['x'] + 60, start['z'] - 30, 0)
    await game.confirm()
    await game.idle()
    check(await game.page.is_disabled('#b-undo'), 'a move from before a shot cannot be taken back')


@test
async def no_undo_after_finding_an_enemy(game):
    await game.begin('UA', [[0, 'bohdana', -20, 0], [1, 'btr', 245, 0]])  # the howitzer sees 260 m
    check(not await game.js('seen(KW.S, 0, Smoke.unit("btr"))'), 'the enemy should start out of sight')
    howitzer = await game.unit('bohdana')
    await game.tap(howitzer['x'] + 80, howitzer['z'], 0)
    await game.confirm()
    await game.idle()
    check(await game.js('seen(KW.S, 0, Smoke.unit("btr"))'), 'the enemy should be in sight now')
    check(await game.page.is_disabled('#b-undo'), 'a move that found an enemy cannot be taken back')


@test
async def every_weapon(game):
    distances = {'frag': 25, 'smokeg': 25, 'smoke': 60, 'he155': 230, 'excal': 230, 'smoke155': 200, 'he152': 230, 'krasnopol': 230}
    arsenal = await game.js(
        'Object.entries(KINDS).map(([kind, K]) => [kind, K.side, K.weapons.map(w => [w.id, !!w.clouds, w.slot, !!w.airOnly])])'
    )
    for kind, side, weapons in arsenal:
        tank = 'btr' if side == 'UA' else 'mtlb'
        for weapon, is_smoke, slot, is_air_only in weapons:
            name = f'{kind} {weapon}'
            enemy = 'leleka' if is_air_only else tank
            distance = distances.get(weapon, 120)
            await game.begin(side, [[0, kind, 0, 0], [0, 'uaSquad' if side == 'UA' else 'ruSquad', 0, 45], [1, enemy, distance, 0]])
            before = await game.unit(kind)
            await game.select(kind)
            await game.pick_weapon(weapon)
            await game.tap(before['x'] + distance, before['z'], 0 if is_smoke else 3)
            check(await game.page.query_selector('#b-do'), f'{name} cannot fire: {await game.info()}')
            await game.confirm()
            await game.idle()
            after = await game.unit(kind)
            if weapon == 'dive':
                check(after is None, f'{name}: the drone should be gone')
                continue
            check(after[slot] == 0, f'{name}: firing should cost the {slot} action')
            if weapon in before['ammo']:
                check(after['ammo'][weapon] == before['ammo'][weapon] - 1, f'{name}: no round was spent')
            if is_smoke:
                check(await game.js('KW.S.smokes.length') > 0, f'{name}: no smoke')


@test
async def squad_shapes(game):
    await game.begin('UA', [[0, 'uaSquad', 0, 0], [1, 'ruSquad', 600, -700]])
    squad = await game.unit('uaSquad')
    spread = '(squad => Math.max(...squad.men.map(man => Math.hypot(man.x, man.z))))(Smoke.unit("uaSquad"))'
    await game.press('task', 'form')
    await game.press('shape', 'stack')
    check('Stack up' in await game.info(), f'no word of the shape: {await game.info()}')
    await game.confirm()
    await game.idle()
    tight = await game.js(spread)
    check((await game.unit('uaSquad'))['left'] == squad['left'] - 10, 'changing shape costs 10 m')

    # a planned move offers the shapes too, at no cost; undo brings the old one back
    await game.tap(squad['x'] + 60, squad['z'], 0)
    await game.press('shape', 'spread')
    await game.confirm()
    await game.idle()
    moved = await game.unit('uaSquad')
    check(moved['shape'] == 'spread' and await game.js(spread) > tight * 2, 'the squad did not spread out')
    await game.page.click('#b-undo')
    check((await game.unit('uaSquad'))['shape'] == 'stack', 'undo did not bring back the shape')


@test
async def ride_in_a_vehicle(game):
    await game.begin('UA', [[0, 'uaSquad', 0, 0], [0, 'mtlb', 60, 0], [1, 'ruSquad', 600, -700]])
    await game.select('uaSquad')
    await game.press('task', 'board')
    check('Board MT-LB' in await game.info(), f'no vehicle was offered: {await game.info()}')
    await game.confirm()
    await game.idle()
    check(await game.unit('uaSquad') is None, 'the squad should be inside')
    check((await game.saved())['units'][0]['riders'][0]['k'] == 'uaSquad', 'the ride was not saved')
    await game.reload()
    await game.idle()
    await game.select('mtlb')
    check('6 soldiers' in await game.info(), f'no word of the squad inside: {await game.info()}')
    vehicle = await game.unit('mtlb')
    await game.press('task', 'unload')
    await game.tap(vehicle['x'], vehicle['z'] + 16, 0)
    await game.confirm()
    await game.idle()
    check((await game.unit('uaSquad')) is not None, 'the squad did not get out')
    is_shown = await game.js('[...KW.looks].find(view => view.kind === "uaSquad").shown')
    check(is_shown, 'the squad is not drawn')


@test
async def sound_after_another_tab(game):
    """A phone takes the speaker away from a hidden page. The next tap has to build the sound afresh."""
    await game.begin('UA', [[0, 't64', 0, 0], [1, 'ruSquad', 600, -700]])
    await game.page.touchscreen.tap(195, 300)
    await game.until('Sound.state === "running"')
    await game.js("""() => {
        Object.defineProperty(document, 'hidden', { configurable: true, get: () => window.isAway });
        window.isAway = true;
        document.dispatchEvent(new Event('visibilitychange'));
    }""")
    check(await game.js('Sound.state') == 'stale', 'the old sound should be given up')
    await game.js("""() => {
        window.isAway = false;
        document.dispatchEvent(new Event('visibilitychange'));
    }""")
    await game.page.touchscreen.tap(195, 300)
    await game.until('Sound.state === "running"')
    await game.js('Sound.play("tank_gun")')
    check(await game.js('Sound.voices') >= 2, 'the wind or the gun is missing after the return')


@test
async def every_map(game):
    """Starts a single battle on each map from the menu, moves a unit, and comes back to it after a reload."""
    counts = []
    for map_id in await game.js('Object.keys(MAPS).reverse()'):
        if not await game.js('document.getElementById("menu").open'):
            await game.js('document.getElementById("b-menu").click()')
        await game.page.click(f'[data-map="{map_id}"]')
        await game.page.click('#b-start')
        await game.until(f'KW.S.map === "{map_id}" && KW.S.started && !KW.busy && document.getElementById("loading").hidden')
        await game.start_fighting()
        check(await game.js('MAP.id') == map_id, f'the rules are not on {map_id}')
        check(await game.page.inner_text('#goal') == f"Hold {await game.js('MAP.goal.n')}", f'the goal of {map_id} is not named')
        unit = await game.first_mover()
        await game.js('id => KW.select(id)', unit['id'])
        await game.tap(unit['x'] + 12, unit['z'] - 45, 0)
        if await game.page.query_selector('#b-do'):
            await game.confirm()
            await game.idle()
        counts.append(await in_use(game))
    check(counts[-1]['geometries'] <= counts[0]['geometries'] + 12, f'maps pile up in memory: {counts}')
    await game.js('document.getElementById("b-menu").click()')
    await game.page.click('[data-map="town"]')
    await game.page.click('#b-start')
    await game.until('KW.S.map === "town" && KW.S.started && !KW.busy')
    await game.start_fighting()
    await game.reload()
    check(await game.js('MAP.id') == 'town', 'the battle should come back on its own map')


@test
async def campaign(game):
    await game.page.click('#b-campaign')
    check('Battle 1 of 8' in await game.page.inner_text('#hq'), 'headquarters should show the first battle')
    await game.page.click('.face')  # the card of an enemy opens on top and closes again
    check(await game.js('document.getElementById("sheet").open'), 'a picture should open the card')
    await game.page.click('#b-close')
    await game.page.click('[data-recruit="uaSquad"]')
    check(await game.page.inner_text('#points') == '2 points', 'the squad was not paid for')
    check(await game.page.is_disabled('[data-recruit="uaSquad"]'), 'a second one is too dear')
    await game.page.reload()
    await game.ready()
    check(await game.page.inner_text('#points') == '2 points', 'headquarters should come back after a reload')

    await game.page.click('#b-march')
    await game.idle()
    check(await game.js('KW.S.plan.stage === 0 && KW.S.units.filter(unit => unit.side === 0).length') == 6, 'the army is not on the field')
    check(await game.page.inner_text('#goal') == 'Defend the farm', 'the goal should be named')
    seed = await game.js('KW.S.seed')
    await game.page.reload()
    await game.ready()
    check(await game.js('KW.S.seed') == seed, 'the campaign battle was not taken up again')
    await game.idle()

    # The tank is lost and the battle won. The page closes before the army is home.
    await game.js("""() => {
        const { units } = KW.S;
        units.splice(units.indexOf(Smoke.unit('t64')), 1);
        Smoke.unit('mtlb').hp = 20;
        KW.S.over = { winner: 0, why: 'time' };
        localStorage.setItem('kombat-3d-campaign-battle', JSON.stringify(KW.S));
    }""")
    await game.page.reload()
    await game.ready()
    text = await game.page.inner_text('#hq')
    check('Won: First contact' in text and 'T-64BV cannot be replaced' in text, f'the report is wrong: {text[:200]}')
    check('Petro Lysenko' in text, 'the army should have names')
    check('Battle 2 of 8' in text, 'the next battle should be up')
    check(not await game.page.query_selector('[data-recruit="t64"]'), 'a lost vehicle must not be on offer')
    await game.page.click('[data-repair]')
    check(not await game.page.query_selector('[data-repair]'), 'the MT-LB was not repaired')

    # a single battle in between leaves the campaign alone
    await game.page.click('#b-hq-menu')
    check('Battle 2 of 8' in await game.page.inner_text('#b-campaign'), 'the menu should show the campaign')
    await game.page.click('#b-start')
    await game.idle()
    check(await game.js('KW.S.plan') is None, 'this should be a single battle')
    await game.js('document.getElementById("b-menu").click()')
    await game.page.click('#b-campaign')
    await game.page.click('#b-march')
    await game.idle()
    await game.js('document.getElementById("b-menu").click()')
    await game.page.click('#b-retreat')
    check(not await game.js('document.getElementById("hq").open'), 'retreat should ask first')
    await game.page.click('#b-retreat')
    text = await game.page.inner_text('#hq')
    check('Withdrawn from: The west bridge' in text and 'campaign is over' in text, f'the retreat is not reported: {text[:200]}')


@test
async def damaged_campaign(game):
    whole = await game.js('JSON.stringify(newCampaign(1))')
    strange = json.loads(whole)
    strange['army'][0]['k'] = 'unknown'
    for text in ('not json', 'null', '{"v":1}', json.dumps({**json.loads(whole), 'v': 0}), json.dumps(strange)):
        await game.js(
            """text => {
                localStorage.setItem('kombat-3d-campaign', text);
                localStorage.setItem('kombat-3d-prefs', JSON.stringify({ isCampaign: true }));
            }""",
            text,
        )
        await game.page.reload()
        await game.ready()
        check(await game.js('document.getElementById("menu").open'), f'the menu should open for {text[:40]}')
        check('Eight linked battles' in await game.page.inner_text('#b-campaign'), 'the campaign should start anew')


@test
async def smoke_blocks_sight(game):
    await game.begin('UA', [[0, 't64', 0, 0], [1, 't90', 200, 0]])
    tank = await game.unit('t64')
    await game.select('t64')
    await game.pick_weapon('smoke')
    await game.tap(tank['x'] + 60, tank['z'], 0)
    await game.confirm()
    await game.idle()
    check(not await game.js('seen(KW.S, 0, Smoke.unit("t90"))'), 'the smoke should hide the tank')
    is_shown = await game.js('[...KW.looks].find(view => view.kind === "t90").shown')
    check(not is_shown, 'a unit behind smoke should not be drawn')


@test
async def shared_sight(game):
    """A squad at the front finds a target for the howitzer behind it."""
    await game.begin('UA', [[0, 'bohdana', -80, 0], [0, 'uaSquad', 100, 0], [1, 'btr', 210, 0]])
    target = await game.unit('btr')
    await game.select('bohdana')
    await game.pick_weapon('excal')
    await game.tap(target['x'], target['z'])
    check('Spotted by Ukrainian rifle squad' in await game.info(), f'no word of the spotter: {await game.info()}')
    await game.js('id => document.querySelector(`#team [data-id="${id}"]`).click()', target['id'])
    check('Seen by Ukrainian squad' in await game.info(), f'no word of who sees it: {await game.info()}')


@test
async def drone_strike_empties_the_group(game):
    await game.begin('UA', [[0, 'fpv', 0, 0], [1, 'btr', 150, 0], [0, 't64', 0, 60]])
    # make the drone a group of its own: drone, enemy, tank
    await game.js(
        """() => {
            const battle = JSON.parse(JSON.stringify(KW.S)), entry = kind => battle.order.find(
                o => battle.units.find(unit => unit.id === o.id).k === kind);
            battle.order = ['fpv', 'btr', 't64'].map(entry);
            KW.begin(battle);
        }"""
    )
    await game.idle()
    target = await game.unit('btr')
    await game.select('fpv')
    await game.pick_weapon('dive')
    await game.tap(target['x'], target['z'])
    await game.confirm()
    saved = await game.saved()
    check(not any(unit['k'] == 'fpv' for unit in saved['units']), 'the strike should be saved before it is shown')
    await game.idle()
    state = await game.js('({ over: KW.S.over, side: KW.S.side, active: active(KW.S).length })')
    check(state['over'] or (state['side'] == 0 and state['active']), f'the turn should have passed on: {state}')

    # the same moment again, but from a reload: nobody is left to act, so the turn has to pass on by itself
    await game.js(f'text => localStorage.setItem("{SAVE_KEY}", text)', json.dumps(saved))
    await game.reload()
    await game.idle()
    state = await game.js('({ over: KW.S.over, side: KW.S.side, active: active(KW.S).length })')
    check(state['over'] or (state['side'] == 0 and state['active']), f'stuck after a reload: {state}')


@test
async def set_up(game):
    await game.page.click('[data-map="treelines"]')
    await game.page.click('#b-start')
    await game.until('KW.S.map === "treelines" && KW.S.started && !KW.busy && document.getElementById("loading").hidden')
    check(not await game.js('document.getElementById("menu").open'), 'the menu came back over the battle')
    check('Flank 0 of 2' in await game.info(), f'the flank should be explained: {await game.info()}')
    check(await game.page.inner_text('#b-end') == 'Start battle', 'the big button should start the battle')
    check(await game.js('KW.looks.every(view => view.side === 0 || !view.shown)'), 'the enemy shows before the battle')
    await check_buttons(game, 'set-up')

    flank = await game.js('flankOf(0)')
    await game.press('task', 'flank')
    await game.until(f'Math.abs(KW.cam.x - {flank["x"]}) < 3 && Math.abs(KW.cam.z - {flank["z"]}) < 3')
    await game.press('task', 'flank')
    await game.until('KW.cam.x === 500 && KW.cam.z > 1300')
    await game.select('t64')
    check(not await game.page.query_selector('#bar [data-w]'), 'no weapons before the battle')
    await game.tap(flank['x'], flank['z'], 0)
    await game.idle()
    tank = await game.unit('t64')
    check(near(tank['x'], flank['x'], 45) and near(tank['z'], flank['z'], 45), f'the tank is not on the flank: {tank}')
    check('on the flank' in await game.info(), f'the panel should say so: {await game.info()}')
    await game.tap(500, 900, 0)  # far outside
    check((await game.unit('t64'))['x'] == tank['x'], 'a tap outside the area must not move it')
    await game.page.click('#b-undo')
    check((await game.unit('t64'))['z'] > 1200, 'undo should bring it back')

    await game.select('uaSquad')
    await game.press('task', 'form')
    await game.press('shape', 'line')
    await game.confirm()
    await game.idle()
    check((await game.unit('uaSquad'))['shape'] == 'line', 'the squad did not take shape')
    await game.press('task', 'board')
    await game.confirm()
    await game.idle()
    check(await game.js('KW.S.units.some(unit => unit.riders?.length)'), 'the squad did not get in')

    before = await game.js('JSON.stringify(KW.S)')
    await game.reload()
    await game.idle()
    check(await game.js('JSON.stringify(KW.S)') == before, 'the set-up should come back after a reload')
    await game.start_fighting()
    check(await game.page.inner_text('#b-end') == 'End turn', 'the battle should be on')
    check(await game.js('KW.S.over || (KW.S.side === 0 && active(KW.S).length > 0)'), 'the player should have a group')


@test
async def older_save(game):
    """A battle from before there was a set-up phase, or crews and pilots, goes on; its drone gets a pilot."""
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'fpv', 0, 60], [1, 't90', 200, 0]])
    await game.js("""key => {
        const { setup, fallen, escaped, ...battle } = JSON.parse(JSON.stringify(KW.S));
        for (const unit of battle.units) delete unit.crew;
        localStorage.setItem(key, JSON.stringify({ ...battle, v: 6 }));
    }""", SAVE_KEY)
    await game.page.reload()  # not game.reload(): the pilot is a unit more than before
    await game.ready()
    await game.idle()
    check(await game.js('KW.S.v === 8 && KW.S.setup === false && KW.S.units.length === 4'), 'the older battle did not come back')
    check(await game.js('pilotOf(KW.S, Smoke.unit("fpv")).drones === 3 && Smoke.unit("t64").crew.length === 3'), 'nobody flies the drone')


@test
async def older_campaign(game):
    """An army from before there were crews and pilots is still there, with names."""
    await game.js("""() => {
        const { crews, wall, named, hunter, ...campaign } = JSON.parse(JSON.stringify(newCampaign(1)));
        campaign.army = campaign.army.map(({ id, k, hp }) => ({ id, k: k === 'fpvTeam' ? 'fpv' : k, hp: k === 'uaSquad' ? 0 : hp, men: k === 'uaSquad' ? 4 : 0, xp: 5 }));
        localStorage.setItem('kombat-3d-campaign', JSON.stringify({ ...campaign, v: 1, stage: 2, points: 17 }));
        localStorage.setItem('kombat-3d-prefs', JSON.stringify({ isCampaign: true }));
    }""")
    await game.page.reload()
    await game.ready()
    text = await game.page.inner_text('#hq')
    check('Battle 3 of 8' in text and '17 points' in text, f'the campaign did not come back: {text[:200]}')
    check('Marko Hrytsenko' in text and 'Nadia Kravets' in text and '4 of 6 soldiers' in text, f'the army has no names: {text[:900]}')


@test
async def drone_pilot(game):
    """Launches a drone, flies it home, launches again and strikes."""
    await game.begin('UA', [[0, 'fpvTeam', 0, 0], [0, 't64', 0, 60], [1, 'btr', 150, 0]])
    await game.select('fpvTeam')
    check('4 of 4 drones' in await game.info(), f'no word of the drones: {await game.info()}')
    await game.press('task', 'launch')
    await game.until('Smoke.unit("fpv") && !KW.busy')
    drone = await game.unit('fpv')
    check(await game.js('document.querySelector("#team [aria-pressed=true]").dataset.id') == str(drone['id']), 'the drone should be picked at once')
    await game.select('fpvTeam')
    check('Flying the' in await game.info(), f'the pilot should be busy: {await game.info()}')
    check(await game.page.is_disabled('[data-task="launch"]'), 'one drone at a time')
    await game.select('fpv')
    await game.press('task', 'recall')
    await game.until('!Smoke.unit("fpv") && !KW.busy')
    check((await game.unit('fpvTeam'))['drones'] == 4, 'the drone should be back in the pack')

    await game.js('Smoke.unit("fpvTeam").main = 1')
    await game.select('fpvTeam')
    await game.press('task', 'launch')
    await game.until('Smoke.unit("fpv") && !KW.busy')
    target = await game.unit('btr')
    await game.pick_weapon('dive')
    await game.tap(target['x'], target['z'])
    await game.confirm()
    await game.idle()
    check(await game.js('!Smoke.unit("fpv") && Smoke.unit("fpvTeam").drones === 3'), 'one drone should be used up')


@test
async def enemy_group(game):
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'uaSquad', 0, 45], [1, 't90', 200, 0], [1, 'ruSquad', 200, 40]])
    before = await game.js('[KW.S.turn, KW.S.at]')
    await game.page.click('#b-end')
    check(await game.js('KW.busy'), 'the enemy should be moving')
    check(await game.page.is_disabled('#b-end'), 'no orders during the enemy turn')
    await game.idle()
    check(await game.js('[KW.S.turn, KW.S.at]') != before, 'the turn did not pass on')
    check(await game.js('!!KW.S.over || KW.S.side === 0'), 'the player should be next')


# ── Saving ──


@test
async def save_and_reload(game):
    await game.page.click('#b-start')
    await game.start_fighting()
    unit = await game.first_mover()
    await game.js('id => KW.select(id)', unit['id'])
    await game.tap(unit['x'], unit['z'] - 40, 0)
    if await game.page.query_selector('#b-do'):
        await game.confirm()
        await game.idle()
    before = await game.js('JSON.stringify(KW.S)')
    await game.reload()
    await game.idle()
    check(await game.js('JSON.stringify(KW.S)') == before, 'the battle came back changed')


@test
async def reload_during_the_enemy_turn(game):
    await game.begin('UA', [[0, 't64', 0, 0], [1, 't90', 240, 0], [1, 'ruSquad', 240, 40], [1, 'btr', 240, 80], [0, 'mtlb', 0, 60]])
    await game.js('localStorage.removeItem("%s")' % SAVE_KEY)
    await game.page.click('#b-end')
    # stop at the first save in which an enemy has already acted
    await game.page.wait_for_function(
        """key => {
            const battle = JSON.parse(localStorage.getItem(key));
            return battle && battle.side === 1 && battle.units.some(unit => unit.side && (!unit.main || unit.moved));
        }""",
        arg=SAVE_KEY,
        polling=5,
    )
    saved = await game.saved()
    spent = [unit['id'] for unit in saved['units'] if unit['side'] and not unit['main']]
    await game.reload()
    check(await game.js('KW.S.turn') >= saved['turn'], 'the battle went back in time')
    now = {unit['id']: unit for unit in await game.js('KW.S.units')}
    for number in spent:
        if number in now and await game.js('KW.S.side') == 1:
            check(now[number]['main'] == 0, 'an enemy got its action back through the reload')
    await game.idle()
    check(await game.js('!!KW.S.over || KW.S.side === 0'), 'the enemy turn did not finish after the reload')


@test
async def damaged_saves(game):
    whole = await game.js('JSON.stringify({ ...newBattle("UA"), started: true })')
    old = {**json.loads(whole)}
    del old['order']
    other_rules = {**json.loads(whole), 'v': 0}
    strange = json.loads(whole)
    strange['units'][0]['k'] = 'unknown'
    for text in ('not json', 'null', '{"v":1,"started":true}', json.dumps(old), json.dumps(other_rules), json.dumps(strange)):
        await game.js(f'text => localStorage.setItem("{SAVE_KEY}", text)', text)
        await game.page.reload()
        await game.ready()
        check(await game.js('document.getElementById("menu").open'), f'the menu should open for {text[:40]}')


@test
async def storage_blocked(game):
    await game.close()
    blocked = 'Object.defineProperty(window, "localStorage", { get() { throw new DOMException("blocked", "SecurityError"); } });'
    await game.open(before=blocked)
    await game.page.click('#b-start')
    await game.idle()
    check(await game.js('KW.S.started'), 'the battle should start without storage')


@test
async def sandboxed_frame(game):
    await game.close()
    await game.open('strict/battlefield.html')
    check(await game.js('origin') == 'null', 'the page should be sandboxed')
    await game.begin('UA', [[0, 't64', 0, 0], [1, 't90', 200, 0]])
    target = await game.unit('t90')
    await game.tap(target['x'], target['z'])
    await game.confirm()
    await game.idle()
    await game.select('t64')
    await game.page.click('#b-card')
    check('T-64BV' in await game.page.inner_text('#sheet'), 'the card should open')


# ── Screen and controls ──

BUTTON_REPORT = """() => {
    const seen = [];
    for (const button of document.querySelectorAll('button')) {
        const box = button.getBoundingClientRect();
        const dialog = document.querySelector('dialog[open]');
        if (!box.width || button.closest('dialog') !== dialog) continue; // hidden, or behind a dialog
        const row = button.closest('#team, #bar, dialog'); // these scroll
        seen.push({
            name: button.id || button.dataset.w || button.dataset.id || button.textContent,
            isSmall: box.width < 44 || box.height < 44,
            isOutside: !row && (box.left < 0 || box.top < 0 || box.right > innerWidth || box.bottom > innerHeight),
            isCovered: !row && !button.contains(document.elementFromPoint(box.x + box.width / 2, box.y + box.height / 2)),
        });
    }
    return seen;
}"""


async def check_buttons(game, where):
    for button in await game.js(BUTTON_REPORT):
        for fault in ('isSmall', 'isOutside', 'isCovered'):
            check(not button[fault], f'{where}: button "{button["name"]}" {fault[2:].lower()}')


@test
async def rotate_the_screen(game):
    await check_buttons(game, 'menu')
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'uaSquad', 0, 45], [1, 't90', 150, 0]])
    await game.select('t64')
    await check_buttons(game, 'portrait')
    for size in (LANDSCAPE, {'width': 667, 'height': 375}, {'width': 1280, 'height': 720}, {'width': 360, 'height': 640}, PORTRAIT):
        await game.page.set_viewport_size(size)
        await game.page.wait_for_function(
            """({ width, height }) => {
                const view = document.getElementById('view');
                return view.clientWidth === width && Math.abs(view.width / view.height - width / height) < .02;
            }""",
            arg=size,
        )
        name = f'{size["width"]} x {size["height"]}'
        await check_buttons(game, name)
        dock = await game.js('document.getElementById("dock").offsetHeight')
        check(dock < size['height'] * 0.5, f'{name}: the dock covers {dock} pixels')
        target = await game.unit('t90')
        await game.tap(target['x'], target['z'])  # a tap still finds the unit under it
        check('T-90M' in await game.info(), f'{name}: the tap missed: {await game.info()}')
        await game.select('t64')


@test
async def gestures(game):
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'uaSquad', 0, 45], [1, 't90', 200, 0]])
    tank = await game.unit('t64')
    look = f'Smoke.look({tank["x"]}, {tank["z"]})'

    # a finger that wanders is a drag, and the ground follows it
    await game.js(look)
    choice = await game.info()
    start = await game.view()
    await game.touch('touchStart', (1, 200, 200))
    for step in range(1, 6):
        await game.touch('touchMove', (1, 200, 200 + step * 15))
    await game.touch('touchEnd', (1, 200, 275))
    dragged = await game.view()
    check(dragged['z'] < start['z'] - 5, 'dragging down should show more of the north')
    check(await game.info() == choice, 'a drag must not tap')

    # pinch, lift one finger, go on with the other
    await game.touch('touchStart', (1, 150, 250))
    await game.touch('touchStart', (1, 150, 250), (2, 250, 250))
    for step in range(1, 6):
        await game.touch('touchMove', (1, 150 - step * 8, 250), (2, 250 + step * 8, 250))
    # browsers hold touch moves back until the next frame, and software rendering makes frames slow
    await game.page.wait_for_timeout(400)
    pinched = await game.view()
    check(pinched['d'] < dragged['d'] * 0.8, 'spreading two fingers should zoom in')
    await game.touch('touchEnd', (2, 290, 250))
    for step in range(1, 6):
        await game.touch('touchMove', (1, 110, 250 + step * 15))
    after = await game.view()
    check(near(after['d'], pinched['d'], 0.01), 'one finger must not zoom')
    check(after['z'] < pinched['z'] - 3, 'the finger that is left should go on dragging')
    await game.touch('touchStart', (1, 110, 325), (2, 260, 325))
    await game.touch('touchMove', (1, 110, 326), (2, 260, 326))
    again = await game.view()
    check(near(again['d'], after['d'], 1) and near(again['yaw'], after['yaw'], 0.02), 'the view jumped at the second pinch')
    await game.touch('touchEnd', (2, 260, 326))
    await game.touch('touchEnd', (1, 110, 326))
    check(await game.info() == choice, 'the end of a pinch must not tap')

    # press and hold opens the card, which stays open, and the next drag works as usual
    await game.js(look)
    at = await game.js(f'Smoke.screenOf({tank["x"]}, {tank["z"]})')
    await game.touch('touchStart', (1, at['x'], at['y']))
    await game.page.wait_for_function('document.getElementById("sheet").open')
    await game.touch('touchEnd', (1, at['x'], at['y']))
    await game.page.wait_for_timeout(400)
    check(await game.js('document.getElementById("sheet").open'), 'lifting the finger must not close the card')
    await game.page.click('#b-close')
    start = await game.view()
    await game.touch('touchStart', (1, 200, 200))
    for step in range(1, 6):
        await game.touch('touchMove', (1, 200, 200 + step * 15))
    await game.touch('touchEnd', (1, 200, 275))
    end = await game.view()
    check(end['z'] < start['z'] - 5 and near(end['d'], start['d'], 0.01), 'dragging broke after a long press')

    # a touch that the system takes away is no tap
    await game.touch('touchStart', (1, at['x'], at['y'] + 60))
    await game.touch('touchCancel')
    check(await game.info() == choice, 'a cancelled touch must not tap')


@test
async def tap_beside_the_dock(game):
    """A tap that makes the dock grow must not press the button that turns up under the finger."""
    await game.begin('UA', [[0, 't64', 0, 0], [1, 't90', 200, 0]])
    tank = await game.unit('t64')
    await game.page.keyboard.press('Escape')
    dock = await game.js('document.getElementById("dock").getBoundingClientRect().top')
    at = await game.js(
        """([x, z, wanted]) => {
            let south = z, at;
            for (let i = 0; i < 40; i++) {
                Smoke.look(x, south);
                at = KW.onScreen(x, surface(x, z) + 3, z);
                south += (at.y - wanted) * .2;
            }
            window.clicks = [];
            document.addEventListener('click', event => clicks.push(event.target.tagName), true);
            return at;
        }""",
        [tank['x'], tank['z'], dock - 18],
    )
    await game.page.touchscreen.tap(at['x'], at['y'])
    await game.page.wait_for_function('document.querySelector("#bar button")')
    top = await game.js('document.getElementById("dock").getBoundingClientRect().top')
    check(top < at['y'], 'this test needs a dock that grows over the finger')
    await game.page.wait_for_timeout(400)
    check(await game.js('clicks') == [], 'a tap on the map also clicked on a panel')


@test
async def menu_and_cards(game):
    # without a battle the menu stays, even when the browser insists on closing it
    for _ in range(3):
        await game.page.keyboard.press('Escape')
    await game.page.wait_for_timeout(200)
    check(await game.js('document.getElementById("menu").open'), 'the first menu must not close')
    await game.begin('RU', [[0, 'ruSquad', 0, 0], [1, 't64', 200, 0]])
    await game.page.click('#b-menu')
    check(await game.page.is_visible('#b-back'), 'a running battle can be gone back to')
    await game.page.click('#b-mute')
    check(await game.page.inner_text('#b-mute') == 'Sound: off', 'the sound button should show the change')
    await game.page.touchscreen.tap(200, 20)  # beside the dialog
    await game.page.wait_for_function('!document.getElementById("menu").open')

    # names come from data files, so markup in them must show as text
    await game.js(
        """() => {
            const { info, weapons } = KINDS.ruSquad, nasty = '<img src=x onerror="throw new Error(1)">';
            info.name += nasty;
            weapons[0].n += nasty;
            info.description += nasty;
            KW.select(Smoke.unit('ruSquad').id);
        }"""
    )
    check('<img src=x' in await game.info(), 'the name should show as plain text')
    await game.pick_weapon('rifle')
    check('<img src=x' in await game.info(), 'the weapon should show as plain text')
    await game.page.click('#b-cancel')
    await game.page.click('#b-card')
    card = await game.page.inner_text('#sheet')
    check(card.count('<img src=x') == 3, 'the card should show names as plain text')
    await game.page.click('#b-close')


@test
async def sleeps_when_idle(game):
    await game.close()
    count_frames = """
        window.frames3d = 0;
        const request = window.requestAnimationFrame.bind(window);
        window.requestAnimationFrame = callback => { window.frames3d++; return request(callback); };
    """
    await game.open(before=count_frames)
    await game.begin('UA', [[0, 't64', 0, 0], [0, 'uaSquad', 0, 45], [1, 't90', 200, 0]])
    await game.page.wait_for_timeout(24_000)
    before = await game.js('frames3d')
    await game.page.wait_for_timeout(2_000)
    frames = await game.js('frames3d') - before
    check(frames == 0, f'{frames} frames were drawn with nobody playing')
    await game.touch('touchStart', (1, 200, 200))
    await game.touch('touchEnd', (1, 200, 200))
    await game.page.wait_for_function('before => frames3d > before + 3', arg=before)


# ── Long runs ──


async def in_use(game):
    return await game.js('KW.memory()')


@test
async def five_restarts(game):
    counts = []
    for round_number in range(5):
        await game.js('document.getElementById("b-menu").click()') if round_number else None
        await game.page.click('#b-start')
        await game.start_fighting()
        unit = await game.first_mover()
        await game.js('id => KW.select(id)', unit['id'])
        await game.tap(unit['x'], unit['z'] - 60, 0)
        if await game.page.query_selector('#b-do'):
            await game.confirm()  # and restart while the unit is still on its way
        await game.page.wait_for_timeout(30)
        counts.append(await in_use(game))
    # The kinds of units on the field are the same each time, so nothing may add up.
    for name in ('geometries', 'textures'):
        values = [count[name] for count in counts]
        check(max(values[2:]) <= max(values[:2]) + 4, f'{name} pile up over restarts: {values}')
    labels = await game.js('[document.querySelectorAll("#tags .hp").length, KW.S.units.length]')
    check(labels[0] == labels[1], f'health bars were left behind: {labels}')


AUTOPLAY = """() => {
    window.autoplay = (async () => {
        while (!KW.S.over) {
            if (KW.busy) { await new Promise(done => setTimeout(done, 20)); continue; }
            if (KW.S.side !== 0) throw new Error('waiting for orders in the enemy turn');
            const events = aiStep(KW.S);
            await (events ? KW.act(events) : KW.next());
        }
    })().then(() => { window.autoplayDone = true; });
}"""


@test
async def full_battle(game):
    counts = []
    for number in range(game.battles):
        await game.js('() => { window.autoplayDone = false; }')
        await game.page.click('#b-start')
        await game.start_fighting()
        await game.js(AUTOPLAY)
        await game.page.wait_for_function('window.autoplayDone', timeout=900_000, polling=500)
        check(await game.js('document.getElementById("menu").open'), 'the result should be shown')
        title = await game.page.inner_text('#menu-title')
        check('Victory' in title or 'Defeat' in title, f'unexpected title: {title}')
        counts.append({**await in_use(game), 'heap': await game.heap()})
        print(f'      battle {number + 1}: {title}, {counts[-1]}')
    if len(counts) > 2:
        check(counts[-1]['geometries'] <= counts[1]['geometries'] + 20, f'geometries pile up: {counts}')
        check(counts[-1]['textures'] <= counts[1]['textures'] + 20, f'textures pile up: {counts}')


# ── Running ──


async def run(words, battles):
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Site, directory=str(ROOT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    address = f'http://127.0.0.1:{server.server_port}'
    chosen = [t for t in TESTS if not words or any(word in t.__name__ for word in words)]
    failed = 0
    async with async_playwright() as playwright:
        browser = await playwright.chromium.launch(executable_path=CHROME, args=CHROME_ARGS)
        for one in chosen:
            started = time.time()
            game = Game(browser, address)
            game.battles = battles
            problem = ''
            try:
                await game.open()
                await one(game)
            except Exception as error:  # a failed test must not stop the others
                problem = f'{type(error).__name__}: {error}'
            if game.errors:
                problem += '\n      page errors: ' + '\n        '.join(game.errors[:4])
            failed += bool(problem)
            print(f'{"FAIL" if problem else "ok  "}  {one.__name__}  {time.time() - started:.0f} s')
            if problem:
                print(f'      {problem}')
            await game.close()
        await browser.close()
    print(f'{len(chosen) - failed} of {len(chosen)} passed')
    return failed


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('words', nargs='*')
    parser.add_argument('--battles', type=int, default=1)
    arguments = parser.parse_args()
    sys.exit(1 if asyncio.run(run(arguments.words, arguments.battles)) else 0)
