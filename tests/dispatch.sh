#!/bin/bash
# Exercise the real shortcuts with fixture games only.
set -eu
repo=$(cd -- "$(dirname "$0")/.." && pwd)
unset RETROPRISM_ENGINE RETROPRISM_GAMES RETROPRISM_HOME
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
root="$tmp/RetroPrism test"
mkdir -p "$root/games" "$root/runtime"
cp "$repo"/{launch,viewer}.sh "$root/"
cp "$repo"/runtime/{dispatch.sh,registry.py} "$root/runtime/"
cd "$tmp"

reject() {
    if "$@" >/dev/null 2>&1; then
        echo "Unexpected success: $*" >&2
        exit 1
    fi
}
# game FOLDER ID: a game whose launcher tells what it was given.
game() {
    mkdir -p "$1"
    sed "s/\"demo-game\"/\"$2\"/" "$repo/tests/fixtures/demo-game/profile.json" >"$1/profile.json"
    cat > "$1/launch.sh" <<'STUB'
#!/bin/bash
printf '%s|%s|%s\n' "${0%/*}" "$PWD" "${1:-}"
exit 17
STUB
    chmod +x "$1/launch.sh"
}
# answers TEXT command...: exits 17 after printing exactly TEXT.
answers() {
    local want=$1 status=0 result; shift
    result=$("$@") || status=$?
    [[ $status == 17 && $result == "$want" ]] || { echo "Got $status, $result from: $*" >&2; exit 1; }
}

[[ -z $("$root/launch.sh" --list) ]]
reject "$root/launch.sh"

one="$root/games/one"
game "$one" one
[[ $("$root/launch.sh" --list) == one ]]
answers "$one|$tmp|my game.bin" "$root/launch.sh" "my game.bin"
answers "$one|$tmp|--list" "$root/launch.sh" --game one -- --list
reject "$root/viewer.sh"
cat > "$one/viewer.sh" <<'STUB'
#!/bin/bash
printf '%s|%s|%s\n' "$#" "$1" "${2:-}"
STUB
chmod +x "$one/viewer.sh"
[[ $("$root/viewer.sh" --check "two words") == '2|--check|two words' ]]

# A second stable game, in a folder of its own, makes the choice explicit.
two="$tmp/other modules/second-folder"
game "$two" two
export RETROPRISM_GAMES="$tmp/other modules"
[[ $("$root/launch.sh" --list) == $'one\ntwo' ]]
reject "$root/launch.sh"
reject "$root/viewer.sh" --game two
reject "$root/launch.sh" --game
reject "$root/launch.sh" --game ../games/one
reject "$root/launch.sh" --game second-folder
reject "$root/launch.sh" --game unknown
answers "$two|$tmp|my game.iso" "$root/launch.sh" --game two "my game.iso"

# A preview remains discoverable without taking over the default shortcuts.
sed -i 's/"experimental": false/"experimental": true/' "$two/profile.json"
[[ $("$root/launch.sh" --list) == $'one\ntwo' ]]
answers "$one|$tmp|" "$root/launch.sh"
answers "$two|$tmp|" "$root/launch.sh" --game two

# A checkout of the games beside the engine needs no setting.
unset RETROPRISM_GAMES
game "$tmp/retroprism-games/three" three
[[ $("$root/launch.sh" --list) == $'one\nthree' ]]
export RETROPRISM_GAMES="$tmp/other modules"
[[ $("$root/launch.sh" --list) == $'one\nthree\ntwo' ]]

# Without a launcher a folder is not a playable game.
chmod -x "$two/launch.sh"
[[ $("$root/launch.sh" --list) == $'one\nthree' ]]
echo 'Game dispatch OK'
