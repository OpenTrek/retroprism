#!/bin/bash
set -eu
root=$(cd "$(dirname "$0")" && pwd)
game="$root/games/dominion-wars"
if [[ ${1:-} == --sabre ]]; then
    shift
    exec "$game/test-sabre.sh" "$@"
fi
exec "$game/launch.sh" "$@"
