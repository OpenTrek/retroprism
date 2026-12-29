"""Turn module folders into packages, and packages into the catalog's index.

  pack.py pack   MODULE OUTPUT             write OUTPUT/<id>-<version>.tar.xz
  pack.py index  PACKAGES OUTPUT [--previous INDEX] [--url PATTERN]
  pack.py unpack PACKAGE FOLDER            write FOLDER/<id>, as an install would

The same folder always gives the same package. An index keeps the games of the
previous one, and refuses a changed package that kept its version number.
"""
import argparse
import hashlib
import json
import os
import pathlib
import sys
import tarfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import catalog  # noqa: E402
import registry  # noqa: E402


def pack(module, output):
    module = module.resolve()
    profile = registry.load(module)
    path = output / f"{profile['id']}-{profile['version']}.tar.xz"
    output.mkdir(parents=True, exist_ok=True)
    with tarfile.open(path, 'x:xz', format=tarfile.PAX_FORMAT) as archive:
        for file in sorted(module.rglob('*')):
            relative = file.relative_to(module)
            if '__pycache__' in relative.parts or file.is_dir():
                continue
            if file.is_symlink() or not file.is_file():
                raise SystemExit(f'{file} is not a plain file')
            entry = tarfile.TarInfo(f"{profile['id']}/{relative.as_posix()}")
            entry.size = file.stat().st_size
            entry.mode = 0o755 if os.access(file, os.X_OK) else 0o644
            with file.open('rb') as content:
                archive.addfile(entry, content)
    print(path)


def describe(path, output, pattern):
    with tarfile.open(path, 'r:xz') as archive:
        files = {member.name: member for member in archive if member.isreg()}
        name = next(iter(files)).split('/')[0]
        profile = json.load(archive.extractfile(files[f'{name}/profile.json']))
        entry = {key: profile[key] for key in catalog.SHOWN if key in profile}
        entry['package'] = {
            'url': pattern.format(id=profile['id'], version=profile['version'], file=path.name),
            'size': path.stat().st_size, 'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
            'unpacked': sum(member.size for member in files.values()),
        }
        if cover := profile.get('art', {}).get('cover'):
            image = archive.extractfile(files[f'{name}/{cover}']).read()
            digest = hashlib.sha256(image).hexdigest()
            # The name changes with the picture, so no cache can serve the old one.
            file = f"{profile['id']}-cover-{digest[:12]}{pathlib.Path(cover).suffix}"
            (output / file).write_bytes(image)
            entry['cover'] = {'url': file, 'size': len(image), 'sha256': digest}
    return entry


def index(packages, output, previous, pattern):
    output.mkdir(parents=True, exist_ok=True)
    games = catalog.check(json.loads(previous.read_text(encoding='utf-8'))) if previous else {}
    for path in sorted(packages.glob('*.tar.xz')):
        entry = describe(path, output, pattern)
        old = games.get(entry['id'])
        if old and registry.version(entry) < registry.version(old):
            raise SystemExit(f"{path.name} is older than {old['version']}, which is already published")
        if old and entry['version'] == old['version'] and entry['package']['sha256'] != old['package']['sha256']:
            raise SystemExit(f"{path.name} changed and kept its version. Raise it in profile.json")
        games[entry['id']] = entry
    made = {'schema': catalog.SCHEMA, 'games': [games[name] for name in sorted(games)]}
    if len(catalog.check(made)) != len(games):
        raise SystemExit('A game in the index would be refused')
    (output / 'index.json').write_text(json.dumps(made, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')
    print(output / 'index.json')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    for name, first in (('pack', 'module'), ('index', 'packages'), ('unpack', 'package')):
        command = commands.add_parser(name)
        command.add_argument(first, type=pathlib.Path)
        command.add_argument('output', type=pathlib.Path)
        if name == 'index':
            command.add_argument('--previous', type=pathlib.Path)
            command.add_argument('--url', default='{file}', help='address of a package, relative to the index')
    arguments = parser.parse_args()
    if arguments.command == 'pack':
        pack(arguments.module, arguments.output)
    elif arguments.command == 'index':
        index(arguments.packages, arguments.output, arguments.previous, arguments.url)
    else:
        name = arguments.package.name.rsplit('-', 1)[0]
        arguments.output.mkdir(parents=True, exist_ok=True)
        try:
            registry.load(catalog.unpack(arguments.package, arguments.output, name, catalog.MAX_PACKAGE))
        except catalog.Refused as error:
            raise SystemExit(str(error))


if __name__ == '__main__':
    main()
