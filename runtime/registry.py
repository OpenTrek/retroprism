"""Find game modules. This is the only place that knows where they live.

A module is a folder with a profile.json. RETROPRISM_GAMES lists folders to
search first, separated by ":"; each one is a module or a folder of modules.
Then come games/ inside the engine, where a package puts them, and a checkout
of retroprism-games beside it. When two modules share an id, the first wins.

Run directly, it prints "id<TAB>experimental<TAB>directory" for shell scripts.
"""
import json
import os
import pathlib
import re
import sys

ENGINE = pathlib.Path(__file__).resolve().parents[1]
SCHEMA = 1      # The shape of profile.json.
CONTRACT = 1    # What the engine offers a module: entry points, build and paths.
FACTS = ('name', 'edition', 'install', 'experimental', 'viewer', 'dump', 'options')


def folders():
    chosen = [pathlib.Path(part) for part in os.environ.get('RETROPRISM_GAMES', '').split(os.pathsep) if part]
    for folder in [*chosen, ENGINE / 'games', ENGINE.parent / 'retroprism-games']:
        folder = folder.expanduser().resolve()
        if (folder / 'profile.json').is_file():
            yield folder
        else:
            yield from sorted(path.parent for path in folder.glob('*/profile.json'))


def load(folder):
    profile = json.loads((folder / 'profile.json').read_text(encoding='utf-8'))
    if not isinstance(profile, dict):
        raise ValueError('profile.json is not an object')
    for key, supported in (('schema', SCHEMA), ('engine', CONTRACT)):
        if profile.get(key) != supported:
            raise ValueError(f'needs {key} {profile.get(key)}, and this engine supports {supported}')
    if not re.fullmatch(r'[a-z0-9][a-z0-9-]{0,63}', str(profile.get('id'))):
        raise ValueError(f"has an invalid id {profile.get('id')!r}")
    if missing := [key for key in FACTS if key not in profile]:
        raise ValueError('has no ' + ', '.join(missing))
    # Saves live there, so a module may only name a folder inside the home.
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]*', str(profile['install'])):
        raise ValueError(f"has an invalid install folder {profile['install']!r}")
    return {**profile, 'directory': folder}


def modules():
    """Every usable module by id, in a stable order. A broken one is only skipped."""
    found = {}
    for folder in folders():
        try:
            profile = load(folder)
        except (OSError, ValueError) as error:
            print(f'Skipped {folder}: {error}', file=sys.stderr)
            continue
        found.setdefault(profile['id'], profile)
    return dict(sorted(found.items()))


if __name__ == '__main__':
    for name, profile in modules().items():
        print(name, int(bool(profile['experimental'])), profile['directory'], sep='\t')
