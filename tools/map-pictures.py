"""Takes the overview picture of every map for the menu, from the drawn battlefield itself.

    python3 tools/map-pictures.py                    writes photos/maps/<id>.jpg
    python3 tools/map-pictures.py --look town 470 760 140 0.4 /tmp/town.jpg     one view: map, x, z, distance, yaw, file

Run it again whenever maps.js or terrain.js has changed. Needs Playwright for Python and Google Chrome.
"""

import asyncio
import functools
import http.server
import io
import sys
import threading
from pathlib import Path

from PIL import Image
from playwright.async_api import async_playwright

ROOT = Path(__file__).resolve().parents[1]
CHROME_ARGS = ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist']


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


async def picture(page, map_id, x, z, distance, yaw):
    """The field alone, without units, fog or panels."""
    await page.evaluate(
        """async ([map, x, z, distance, yaw]) => {
            document.querySelectorAll('dialog[open]').forEach(dialog => dialog.close());
            const battle = newBattle('UA', 1, 'full', null, map);
            battle.units = battle.units.filter(unit => KINDS[unit.k].air).slice(0, 1);
            battle.goal = { ...battle.goal, r: 0 };
            KW.begin(battle);
            const pause = ms => new Promise(done => setTimeout(done, ms));
            await pause(500);
            while (KW.busy) await pause(100);
            await pause(1500); // the game first turns to its own unit
            for (const { model, rings } of KW.looks) model.visible = rings.visible = false;
            KW.showAll();
            Object.assign(KW.cam, { x, z, d: distance, yaw });
            KW.aimCamera();
        }""",
        [map_id, x, z, distance, yaw],
    )
    await page.add_style_tag(content='header, #tools, #dock, #tags, #banner, #hq, #menu { display: none !important } dialog::backdrop { display: none }')
    await page.wait_for_timeout(2500)
    return Image.open(io.BytesIO(await page.screenshot())).convert('RGB')


async def main():
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Quiet, directory=str(ROOT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    async with async_playwright() as playwright:
        browser = await playwright.chromium.launch(executable_path='/usr/bin/google-chrome', args=CHROME_ARGS)
        page = await browser.new_page(viewport={'width': 960, 'height': 640})
        page.on('pageerror', lambda error: print('page error:', error.stack[:600]))
        await page.route('**/fonts.googleapis.com/**', lambda route: route.abort())
        await page.goto(f'http://127.0.0.1:{server.server_port}/battlefield.html')
        await page.wait_for_function('window.KW && !document.getElementById("load")', timeout=120_000)
        if '--look' in sys.argv:
            map_id, x, z, distance, yaw, target = sys.argv[sys.argv.index('--look') + 1 :]
            (await picture(page, map_id, float(x), float(z), float(distance), float(yaw))).save(target, quality=90)
        else:
            for map_id in await page.evaluate('Object.keys(MAPS)'):
                goal = await page.evaluate('id => MAPS[id].goal', map_id)
                view = await picture(page, map_id, goal['x'], goal['z'] + 25, 330, 0.35)
                view.resize((540, 360), Image.LANCZOS).save(ROOT / 'photos' / 'maps' / f'{map_id}.jpg', quality=82)
        await browser.close()


asyncio.run(main())
