#!/bin/sh
# Builds the test battle for a browser into build/test-battle. Needs Python with the package ziglang (pip install ziglang).
#   sh pc/test-battle/build.sh
# The campaign builds it a second time for itself, into another folder and with more maps:
#   sh pc/test-battle/build.sh build/test-campaign/battle village river treelines town mine
set -e
cd "$(dirname "$0")/../.."
OUT=${1:-build/test-battle}
[ $# -gt 1 ] && shift && MAPS=$* || MAPS=village
RULES=pc/KombatWar/Source/KombatRules
mkdir -p "$OUT/client"
python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++20 -O2 -s -fno-exceptions -Wall -Wextra \
    -DKOMBATRULES_API= -I$RULES/Public -I$RULES/Private \
    pc/test-battle/bridge.cpp $(find $RULES/Private -name '*.cpp' ! -name KombatRulesModule.cpp) -o "$OUT/rules.wasm"
python3 - "$OUT" $MAPS <<'PY'
import base64, pathlib, shutil, sys
out = pathlib.Path(sys.argv[1])
def packed(path): return base64.b64encode(pathlib.Path(path).read_bytes()).decode()
# A page may not fetch every kind of file, so the rules and the maps travel as text in a script.
(out / 'rules.js').write_text(f"window.RULES_WASM = '{packed(out / 'rules.wasm')}';\nwindow.KMAPS = {[packed(f'pc/KombatWar/Content/MapData/{name}.kmap') for name in sys.argv[2:]]};\n")
(out / 'rules.wasm').unlink()
(out / 'words.js').write_text(f"window.RADIO = {pathlib.Path('pc/words/radio.json').read_text(encoding='utf-8')};", encoding='utf-8')
for name in ['three.min.js', 'terrain.js', 'vehicles.js', 'infantry.js', 'effects.js', 'sound.js']: shutil.copy(f'bf/{name}', out / name)
for name in ['core.js', 'timeline.js', 'frameLoop.js', 'stage.js', 'camera.js', 'groundMarks.js', 'labels.js', 'audio.js', 'input.js']: shutil.copy(f'bf/client/{name}', out / 'client' / name)
for name in ['map.js', 'maps.js']: shutil.copy(f'bf/core/{name}', out / name)
for name in ['index.html', 'style.css', 'wasm-link.js', 'rules-link.js', 'operation.js', 'light.js', 'figures.js', 'playback.js', 'aiming.js', 'radio.js', 'loadout.js', 'pictures.js', 'panel.js', 'screen.js', 'main.js']: shutil.copy(f'pc/test-battle/{name}', out / name)
PY
ls -la "$OUT"
