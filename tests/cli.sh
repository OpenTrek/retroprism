#!/bin/bash
# Exercise the launcher-facing CLI without a disc image, a build or a display.
# The game here is a fixture kept outside games/, as any module can be.
set -eu
repo=$(cd -- "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export RETROPRISM_HOME="$tmp/home"
mkdir "$tmp/my modules"
cp -r "$repo/tests/fixtures/demo-game" "$tmp/my modules/"
export RETROPRISM_GAMES="$tmp/my modules"
source "$repo/tests/expect.sh"

expect 0 cli list
python3 - "$tmp/out" <<'PY'
import json, pathlib, sys
games = {game['id']: game for game in json.loads(pathlib.Path(sys.argv[1]).read_text())['games']}
assert 'demo-game' in games, games
# An option that borrows from a game nobody has is not offered.
assert [option['id'] for option in games['demo-game']['options']] == ['loud'], games['demo-game']
for identifier, game in games.items():
    for key in ('name', 'edition', 'experimental', 'viewer', 'dump', 'options'):
        assert key in game, f'{identifier} has no {key}'
    assert game['dump']['extensions'] and game['dump']['hint'], identifier
print('profiles', ', '.join(games))
PY
# Whatever modules are here, each one must answer the four entry points.
python3 -B - "$repo" <<'PY'
import sys
sys.path.insert(0, sys.argv[1] + '/runtime')
import registry
for identifier, profile in registry.modules().items():
    source = (profile['directory'] / 'runtime.py').read_text()
    for entry in ('def status', 'def prepare', 'def play', 'def view'):
        assert entry in source, f'{identifier} is missing {entry}'
PY

expect 0 cli status --game demo-game
grep -q '"installed": false' "$tmp/out"
expect 3 cli status --game not-a-game
expect 2 cli play --game demo-game --option not-an-option
expect 10 cli prepare --game demo-game
expect 4 cli play --game demo-game
expect 4 cli view --game demo-game
echo other >"$tmp/wrong.bin"; echo demo >"$tmp/right.bin"
expect 11 cli prepare --game demo-game --dump "$tmp/wrong.bin"
[[ ! -e "$RETROPRISM_HOME/demo-game-test" ]]
expect 0 cli prepare --game demo-game --dump "$tmp/right.bin"
expect 0 cli play --game demo-game --option loud
grep -qxF "$RETROPRISM_HOME/demo-game-test|$repo|loud" "$tmp/err"

# RETROPRISM_GAMES may name one module, and the first of two with one id wins.
mkdir "$tmp/first"; cp -r "$repo/tests/fixtures/demo-game" "$tmp/first/other-folder"
sed -i 's/"Demo Game"/"First Demo"/' "$tmp/first/other-folder/profile.json"
RETROPRISM_GAMES="$tmp/first/other-folder:$tmp/my modules" expect 0 cli list
grep -q 'First Demo' "$tmp/out"; if grep -q '"Demo Game"' "$tmp/out"; then exit 1; fi

# A module this engine cannot use is skipped aloud and hides nothing else.
bad() {                         # bad NAME SED-EXPRESSION
    mkdir "$tmp/my modules/$1"
    sed -e 's/"demo-game"/"bad-game"/' -e "$2" "$repo/tests/fixtures/demo-game/profile.json" >"$tmp/my modules/$1/profile.json"
}
bad newer 's/"engine": 1/"engine": 2/'
bad older 's/"schema": 1/"schema": 0/'
bad escape 's/"demo-game-test"/"..\/outside"/'
bad broken 's/{/[/'
bad partial '/"edition"/d'
bad unnumbered '/"version"/d'
expect 0 cli list
[[ $(grep -cF "Skipped $tmp/" "$tmp/err") == 6 ]]
grep -q '"demo-game"' "$tmp/out"; if grep -q 'bad-game' "$tmp/out"; then exit 1; fi
echo 'Game CLI OK'
