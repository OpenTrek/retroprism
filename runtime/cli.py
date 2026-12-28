"""Machine-readable entry point for every RetroPrism game profile.

  cli.py list
  cli.py status  --game ID
  cli.py prepare --game ID --dump PATH [--option ID]...
  cli.py play    --game ID [--option ID]...
  cli.py view    --game ID [--option ID]...

Each answer is one JSON object per line on stdout. Anything a game or a build
writes stays on stderr, so a caller can read progress while the work runs.

Exit codes
  0   done                      10  no disc image was given
  2   the request is malformed  11  the disc image is not the supported release
  3   no such game profile      12  a dependency is missing
  4   the game is not prepared  13  the disc is needed to update this install
  5   the game failed to start  14  the work failed
"""
import argparse
import importlib.util
import json
import os
import pathlib
import signal
import sys

import registry

OK, USAGE, NO_PROFILE, NOT_PREPARED, LAUNCH_FAILED = 0, 2, 3, 4, 5
NO_DUMP, WRONG_DUMP, MISSING_DEPENDENCY, DUMP_NEEDED, FAILED = 10, 11, 12, 13, 14

ROOT = registry.ENGINE
# A module can live anywhere, so its scripts are told where the engine is.
os.environ['RETROPRISM_ENGINE'] = str(ROOT)
# Answers go to the caller's stdout; everything a build, a disc reader or a game
# writes is moved to stderr, so one stream stays pure JSON Lines.
ANSWERS = os.fdopen(os.dup(1), 'w')
os.dup2(2, 1)


class Failure(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(event, **fields):
    print(json.dumps({'event': event, **fields}, ensure_ascii=False), file=ANSWERS, flush=True)


class Context:
    """What a profile may rely on. Paths are absolute and already created."""

    def __init__(self, profile, home, options, dump=None):
        self.profile = profile
        self.directory = profile['directory']
        self.home = home
        self.install = home / profile['install']
        self.runtime = pathlib.Path(os.environ.get('RETROPRISM_RUNTIME', ROOT))
        self.root = ROOT
        self.options = options
        self.dump = dump

    def dependency(self, name):
        """Where another game is installed, or None without its module."""
        other = registry.modules().get(name)
        return other and self.home / other['install']

    def stage(self, name, progress=None):
        say('stage', name=name, **({} if progress is None else {'progress': round(progress, 4)}))

    def note(self, message):
        say('note', message=message)

    def fail(self, code, message):
        raise Failure(code, message)


def implementation(profile):
    path = profile['directory'] / 'runtime.py'
    if not path.is_file():
        raise Failure(NO_PROFILE, f"{profile['id']} has no runtime.py")
    spec = importlib.util.spec_from_file_location(f"retroprism.{profile['id']}", path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def home():
    return pathlib.Path(os.environ.get('RETROPRISM_HOME', ROOT / '.local')).resolve()


def describe(profile, available):
    facts = {key: profile[key] for key in ('id', 'name', 'title', 'series', 'edition', 'experimental', 'viewer', 'dump', 'options')
             if key in profile}
    # Art travels with the profile, so a launcher needs no release of its own for a new game.
    art = {kind: profile['directory'] / path for kind, path in profile.get('art', {}).items()}
    # An option that borrows from another game means nothing without that game.
    facts['options'] = [option for option in facts['options']
                        if 'requires' not in option or option['requires'] in available]
    return {**facts, 'art': {kind: str(path) for kind, path in art.items() if path.is_file()}}


def selected(profile, chosen):
    known = {option['id'] for option in profile['options']}
    unknown = sorted(set(chosen) - known)
    if unknown:
        raise Failure(USAGE, f"{profile['id']} has no option {', '.join(unknown)}")
    return {option['id']: option['id'] in chosen for option in profile['options']}


def context(name, chosen=(), dump=None):
    available = registry.modules()
    if name not in available:
        raise Failure(NO_PROFILE, f'No game profile {name}. Available: {", ".join(available) or "none"}')
    profile = available[name]
    return profile, Context(profile, home(), selected(profile, chosen), dump)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('list')
    for name in ('status', 'prepare', 'play', 'view'):
        command = commands.add_parser(name)
        command.add_argument('--game', required=True)
        command.add_argument('--option', action='append', default=[], dest='options')
        if name == 'prepare':
            command.add_argument('--dump', type=pathlib.Path)
    arguments = parser.parse_args(argv)

    if arguments.command == 'list':
        available = registry.modules()
        say('games', games=[describe(profile, available) for profile in available.values()], home=str(home()))
        return OK
    profile, ctx = context(arguments.game, arguments.options, getattr(arguments, 'dump', None))
    module = implementation(profile)
    if arguments.command == 'status':
        say('status', id=profile['id'], home=str(ctx.install), **module.status(ctx))
        return OK
    if arguments.command == 'prepare':
        if ctx.dump is not None:
            ctx.dump = ctx.dump.expanduser()
            if not ctx.dump.is_file():
                raise Failure(NO_DUMP, f'No disc image at {ctx.dump}')
            ctx.dump = ctx.dump.resolve()
        ctx.install.parent.mkdir(parents=True, exist_ok=True)
        module.prepare(ctx)
        say('ready', id=profile['id'], home=str(ctx.install))
        return OK
    command = module.play(ctx) if arguments.command == 'play' else module.view(ctx)
    say('starting', id=profile['id'], command=[str(part) for part in command['argv']])
    os.chdir(command.get('directory', ctx.install))
    os.execve(str(command['argv'][0]), [str(part) for part in command['argv']], {**os.environ, **command.get('environment', {})})


def stop(number, _frame):
    """Take the whole job down, then leave by the ordinary route.

    A preparation runs a disc reader, a linker and a compiler. Ending only this
    process would leave those writing into a directory nobody is waiting for, so
    the group goes first; the cleanup then runs as it would after any failure.
    """
    signal.signal(number, signal.SIG_IGN)
    try:
        os.killpg(os.getpgrp(), number)
    except (OSError, AttributeError):
        pass
    raise SystemExit(128 + number)


if __name__ == '__main__':
    os.umask(0o077)
    # Children join this group, so stopping the work stops all of it.
    try:
        os.setpgrp()
    except (OSError, AttributeError):
        pass
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    try:
        raise SystemExit(main())
    except Failure as failure:
        say('error', code=failure.code, message=str(failure))
        raise SystemExit(failure.code)
