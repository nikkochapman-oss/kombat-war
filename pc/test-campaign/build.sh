#!/bin/sh
# Builds the campaign for a browser into build/test-campaign, with the page for its battles in the folder battle. Needs Python with the package ziglang (pip install ziglang).
#   sh pc/test-campaign/build.sh
set -e
cd "$(dirname "$0")/../.."
OUT=build/test-campaign
RULES=pc/KombatWar/Source/KombatRules
mkdir -p "$OUT"
python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -std=c++20 -O2 -s -fno-exceptions -Wall -Wextra \
    -DKOMBATRULES_API= -I$RULES/Public -I$RULES/Private \
    pc/test-campaign/bridge.cpp pc/tests/PaperBattle.cpp $(find $RULES/Private -name '*.cpp' ! -name KombatRulesModule.cpp) -o "$OUT/rules.wasm"
python3 - "$OUT" <<'PY'
import base64, json, pathlib, shutil, sys
out = pathlib.Path(sys.argv[1])
def words(name): return json.loads(pathlib.Path(f'pc/words/{name}.json').read_text('utf-8'))
morning, prisoners = words('first_morning'), words('prisoners')
told = {
    'campaign': words('campaign'),
    'people': {key: {part: person[part] for part in ('gender', 'lines')} for key, person in words('people').items()},
    'toTheEast': morning['toTheEast'],
    'firstMorningTown': morning['place']['town'],
    'whatTheySay': morning['whatTheySayAboutYou'],
    'handOver': prisoners['ours']['handOver']['lines'],
}
# A page may not fetch every kind of file, so the rules and the words travel as text in a script.
packed = base64.b64encode((out / 'rules.wasm').read_bytes()).decode()
(out / 'rules.js').write_text(f"window.RULES_WASM = '{packed}';\nwindow.WORDS = {json.dumps(told, ensure_ascii=False)};\n", 'utf-8')
(out / 'rules.wasm').unlink()
shutil.copy('pc/test-battle/wasm-link.js', out)
shutil.copy('bf/client/core.js', out)
for name in ['index.html', 'style.css', 'teller.js', 'battle-door.js', 'map.js', 'panels.js', 'sheets.js', 'main.js']: shutil.copy(f'pc/test-campaign/{name}', out)
PY
sh pc/test-battle/build.sh "$OUT/battle" village river treelines town mine > /dev/null
ls -la "$OUT"
