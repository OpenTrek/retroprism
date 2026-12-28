# Sourced by the CLI tests of the engine and of each game. Needs $repo and $tmp.
cli() { python3 -B "$repo/runtime/cli.py" "$@"; }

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
