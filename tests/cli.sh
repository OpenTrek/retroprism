#!/bin/bash
# Exercise the launcher-facing CLI without a disc image, a build or a display.
set -eu
repo=$(cd -- "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export RETROPRISM_HOME="$tmp/home"
cli() { python3 "$repo/runtime/cli.py" "$@"; }

expect() {                      # expect CODE command...
    local want=$1 got=0; shift
    "$@" >"$tmp/out" 2>"$tmp/err" || got=$?
    if [[ $got != "$want" ]]; then
        echo "Expected exit $want from: $* (got $got)" >&2; cat "$tmp/out" "$tmp/err" >&2; exit 1
    fi
    python3 -c "
import json, sys
for line in open(sys.argv[1]):
    json.loads(line)
" "$tmp/out"
}

expect 0 cli list
python3 - "$repo" <<'PY'
import json, pathlib, subprocess, sys
repo = pathlib.Path(sys.argv[1])
answer = json.loads(subprocess.run([sys.executable, str(repo / 'runtime/cli.py'), 'list'],
                                   capture_output=True, text=True, check=True).stdout)
games = {game['id']: game for game in answer['games']}
assert {'dominion-wars', 'star-trek-legacy'} <= set(games), games
for identifier, game in games.items():
    for key in ('name', 'edition', 'experimental', 'viewer', 'dump', 'options'):
        assert key in game, f'{identifier} has no {key}'
    assert game['dump']['extensions'] and game['dump']['hint'], identifier
    profile = repo / 'games' / identifier
    assert (profile / 'runtime.py').is_file(), f'{identifier} has no runtime.py'
    source = (profile / 'runtime.py').read_text()
    for entry in ('def status', 'def prepare', 'def play', 'def view'):
        assert entry in source, f'{identifier} is missing {entry}'
    # A profile marked experimental is the one the shell shortcuts skip.
    assert (profile / 'EXPERIMENTAL').is_file() == game['experimental'], identifier
print('profiles', ', '.join(sorted(games)))
PY

expect 0 cli status --game dominion-wars
grep -q '"installed": false' "$tmp/out"
grep -q '"needs_dump": true' "$tmp/out"
expect 3 cli status --game not-a-game
expect 2 cli play --game dominion-wars --option not-an-option
expect 10 cli prepare --game dominion-wars
expect 4 cli play --game dominion-wars
expect 4 cli view --game star-trek-legacy

# An image that is not the supported release must be refused before any work.
head -c 1048576 /dev/urandom > "$tmp/wrong.bin"
missing=$(python3 -c "
import json, shutil, sys
needs = json.load(open(sys.argv[1]))['requires']['commands']
print(' '.join(name for name in needs if not shutil.which(name)))" "$repo/games/dominion-wars/profile.json")
if [[ -z $missing ]]; then
    expect 11 cli prepare --game dominion-wars --dump "$tmp/wrong.bin"
    [[ ! -e "$RETROPRISM_HOME/dominion-wars-usa" ]]
else
    expect 12 cli prepare --game dominion-wars --dump "$tmp/wrong.bin"
    echo "skipped the disc check: this system has no $missing"
fi
echo 'Game CLI OK'
