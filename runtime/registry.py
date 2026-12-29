"""Find game modules. This is the only place that knows where they live.

A module is a folder with a profile.json. The first of these that has a game
decides which copy of it is used:

  1. RETROPRISM_GAMES, folders separated by ":". Each is a module or a folder of modules.
  2. A checkout of retroprism-games beside the engine.
  3. The newest of the one that came with the engine, in games/, and the one
     downloaded to .modules/ in RETROPRISM_HOME.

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
FACTS = ('name', 'edition', 'install', 'experimental', 'viewer', 'dump', 'options', 'about')


def home():
    return pathlib.Path(os.environ.get('RETROPRISM_HOME') or ENGINE / '.local').resolve()


def downloads():
    return home() / '.modules'


def version(profile):
    return tuple(int(part) for part in profile['version'].split('.'))


def identify(profile):
    if not re.fullmatch(r'[a-z0-9][a-z0-9-]{0,63}', str(profile.get('id'))):
        raise ValueError(f"has an invalid id {profile.get('id')!r}")
    if not re.fullmatch(r'\d{1,6}\.\d{1,6}\.\d{1,6}', str(profile.get('version'))):
        raise ValueError(f"has an invalid version {profile.get('version')!r}")


def load(folder):
    profile = json.loads((folder / 'profile.json').read_text(encoding='utf-8'))
    if not isinstance(profile, dict):
        raise ValueError('profile.json is not an object')
    for key, supported in (('schema', SCHEMA), ('engine', CONTRACT)):
        if profile.get(key) != supported:
            raise ValueError(f'needs {key} {profile.get(key)}, and this engine supports {supported}')
    identify(profile)
    if missing := [key for key in FACTS if key not in profile]:
        raise ValueError('has no ' + ', '.join(missing))
    # Saves live there, so a module may only name a folder inside the home.
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._-]*', str(profile['install'])):
        raise ValueError(f"has an invalid install folder {profile['install']!r}")
    return {**profile, 'directory': folder}


def _inside(folder, source):
    """The usable modules of one folder by id. A broken one is only skipped."""
    folder = folder.expanduser().resolve()
    if (folder / 'profile.json').is_file():
        found = [folder]
    else:
        found = sorted(path.parent for path in folder.glob('*/profile.json') if not path.parent.name.startswith('.'))
    modules = {}
    for path in found:
        try:
            profile = {**load(path), 'source': source}
        except (OSError, ValueError) as error:
            print(f'Skipped {path}: {error}', file=sys.stderr)
            continue
        modules.setdefault(profile['id'], profile)
    return modules


def _delivered():
    """What came with the engine or was downloaded, whichever is newer."""
    modules = _inside(ENGINE / 'games', 'bundled')
    for name, profile in _inside(downloads(), 'downloaded').items():
        if name not in modules or version(profile) > version(modules[name]):
            modules[name] = profile
    return modules


def newest(name):
    return _delivered().get(name)


def modules():
    """Every usable module by id, in a stable order."""
    chosen = [pathlib.Path(part) for part in os.environ.get('RETROPRISM_GAMES', '').split(os.pathsep) if part]
    found = {}
    for here in [*(_inside(path, 'local') for path in [*chosen, ENGINE.parent / 'retroprism-games']), _delivered()]:
        for name, profile in here.items():
            found.setdefault(name, profile)
    return dict(sorted(found.items()))


if __name__ == '__main__':
    for name, profile in modules().items():
        print(name, int(bool(profile['experimental'])), profile['directory'], sep='\t')
