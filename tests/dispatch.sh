#!/bin/bash
# Exercise the real shortcuts without a disc, graphics context or user settings.
set -eu
repo=$(cd -- "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
root="$tmp/RetroPrism test"
mkdir -p "$root/games"
cp "$repo"/{launch,viewer}.sh "$root/"
cp "$repo/games/dispatch.sh" "$root/games/"
cd "$tmp"

reject() {
    if "$@" >/dev/null 2>&1; then
        echo "Unexpected success: $*" >&2
        exit 1
    fi
}

[[ -z $("$root/launch.sh" --list) ]]
reject "$root/launch.sh"
game="$root/games/dominion-wars"
run="$root/.local/dominion-wars-usa"
mkdir -p "$game" "$run/rs/bolts"
cp "$repo/games/dominion-wars/"{launch,viewer,test-sabre,runtime}.sh "$game/"
touch "$run/rs/bolts/ds9blt.blt"
cat > "$run/dominion" <<'STUB'
#!/bin/bash
printf '%s\n' "$DW_MODS"
if [[ -n ${SHOW_LANG:-} ]]; then printf '%s\n' "${RETROPRISM_LANG:-}"; fi
if [[ ${DW_HD_ALL:-0} == 1 ]]; then
    printf '%s\n' "$DW_HUD_HD|$DW_COMBAT_DAMAGE"
fi
STUB
cat > "$run/model-viewer" <<'STUB'
#!/bin/bash
printf '%s|%s|%s\n' "$#" "$1" "${2:-}"
STUB
chmod +x "$run/dominion" "$run/model-viewer"
cp "$run/model-viewer" "$run/renderer"
unset DW_MODS DW_HD_ALL
[[ $("$root/launch.sh") == "$game/mods" ]]
[[ $("$root/launch.sh" --sabre) == "$game/sabre-test" ]]
hd=$(DW_HUD_HD=0 DW_COMBAT_DAMAGE=0 "$root/launch.sh" --game dominion-wars --hd-all)
[[ $hd == "1|--bake-materials|
$game/mods
1|1" ]]
[[ $("$root/launch.sh") == "$game/mods" ]]
[[ $(SHOW_LANG=1 RETROPRISM_LANG=en "$root/launch.sh" --lang es --sabre) == "$game/sabre-test
es" ]]
reject "$root/launch.sh" --lang
reject "$root/launch.sh" --lang fr
[[ $("$game/test-sabre.sh") == "$game/sabre-test" ]]
[[ $(DW_MODS="$tmp/my pack" "$game/launch.sh") == "$tmp/my pack" ]]
[[ $("$root/viewer.sh" --check "two words") == '2|--check|two words' ]]

# Older profiles need the new adapter without re-extracting the installation.
mkdir -p "$game/src" "$run/saves"
echo existing >"$run/saves/campaign.sav"
touch "$tmp/USA disc.bin"
touch -d '2002-01-01' "$game/src/save.h"
touch -d '2001-01-01' "$run/dominion"
cat > "$game/prepare.py" <<'STUB'
from pathlib import Path
import sys
_, image, run, flag = sys.argv
assert Path(image).name == 'USA disc.bin' and flag == '--update-runtime'
assert (Path(run)/'saves/campaign.sav').read_text() == 'existing\n'
(Path(run)/'dominion').touch()
STUB
[[ $(DW_BIN="$tmp/unavailable" "$root/launch.sh" 2>/dev/null) == "$game/mods" ]]
[[ "$game/src/save.h" -nt "$run/dominion" ]]
[[ $(DW_BIN="$tmp/USA disc.bin" "$root/launch.sh") == "$game/mods" ]]
[[ ! "$game/src/save.h" -nt "$run/dominion" ]]

mkdir "$root/games/second"
cat > "$root/games/second/launch.sh" <<'STUB'
#!/bin/bash
printf '%s|%s\n' "$PWD" "$1"
exit 17
STUB
chmod +x "$root/games/second/launch.sh"
[[ $("$root/launch.sh" --list) == $'dominion-wars\nsecond' ]]
reject "$root/launch.sh"
reject "$root/viewer.sh" --game second
reject "$root/launch.sh" --game
reject "$root/launch.sh" --game ../games/dominion-wars
reject "$root/launch.sh" --game unknown
[[ $("$root/viewer.sh" --game dominion-wars -- --check "two words") == '2|--check|two words' ]]
status=0
result=$("$root/launch.sh" --game second "my game.bin") || status=$?
[[ $status == 17 && $result == "$tmp|my game.bin" ]]

# A preview remains discoverable without taking over the default shortcuts.
touch "$root/games/second/EXPERIMENTAL"
[[ $("$root/launch.sh" --list) == $'dominion-wars\nsecond' ]]
[[ $("$root/launch.sh") == "$game/mods" ]]
[[ $("$root/viewer.sh" --check "two words") == '2|--check|two words' ]]
status=0
result=$("$root/launch.sh" --game second "my game.iso") || status=$?
[[ $status == 17 && $result == "$tmp|my game.iso" ]]
