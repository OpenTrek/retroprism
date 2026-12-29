"""The games that can be added, and the packages they come in.

Only refresh() and install() use the network, and only when someone asks. What
they fetch is checked against the index before any of it is used, and a module
appears in the games folder complete or not at all.
"""
import contextlib
import errno
import fcntl
import hashlib
import http.client
import json
import os
import pathlib
import re
import shutil
import ssl
import tarfile
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request

import registry

INDEX = 'https://github.com/OpenTrek/retroprism-games/releases/download/index/index.json'
SCHEMA = 1
MAX_INDEX, MAX_COVER, MAX_PACKAGE = 32 << 20, 2 << 20, 4 << 30
COVERS = {b'RIFF': '.webp', b'\x89PNG': '.png', b'\xff\xd8\xff': '.jpg'}
# What the index repeats from profile.json, so a game can be shown before it is here.
SHOWN = ('id', 'version', 'schema', 'engine', 'name', 'title', 'series', 'edition', 'experimental', 'viewer', 'about', 'translations')


class Unavailable(Exception):
    """The catalog or a package could not be fetched."""


class Refused(Exception):
    """What was fetched is not what the index promised, or cannot be used here."""


class InUse(Exception):
    """A running game holds the module."""


def folder():
    return registry.downloads()


# --- reading the index -----------------------------------------------------

def _file(entry, what, limit):
    if not isinstance(entry, dict) or not isinstance(entry.get('url'), str):
        raise ValueError(f'{what} has no address')
    if not isinstance(entry.get('size'), int) or not 0 < entry['size'] <= limit:
        raise ValueError(f'{what} has an invalid size')
    if not re.fullmatch(r'[0-9a-f]{64}', str(entry.get('sha256'))):
        raise ValueError(f'{what} has no SHA-256')


def check(index):
    """Refuse an index this engine cannot read. A single bad game is only left out."""
    if not isinstance(index, dict) or index.get('schema') != SCHEMA or not isinstance(index.get('games'), list):
        raise Refused('The catalog has a format this version does not know')
    games = {}
    for entry in index['games']:
        try:
            registry.identify(entry)
            for key in ('name', 'edition'):
                if not isinstance(entry.get(key), str):
                    raise ValueError(f'no {key}')
            _file(entry.get('package'), 'its package', MAX_PACKAGE)
            if not isinstance(entry['package'].get('unpacked'), int) or not 0 < entry['package']['unpacked'] <= MAX_PACKAGE:
                raise ValueError('its package has an invalid unpacked size')
            if 'cover' in entry:
                _file(entry['cover'], 'its cover', MAX_COVER)
        except (ValueError, TypeError, AttributeError):
            continue
        games.setdefault(entry['id'], entry)
    return games


def _cached():
    try:
        saved = json.loads((folder() / 'index.json').read_text(encoding='utf-8'))
        return saved['source'], saved['refreshed'], check(saved['index'])
    except (OSError, ValueError, KeyError, TypeError, Refused):
        return None, None, {}


def _cover(entry):
    if 'cover' not in entry:
        return None
    found = sorted((folder() / '.covers').glob(entry['cover']['sha256'] + '.*'))
    return str(found[0]) if found else None


def usable(entry):
    return entry.get('schema') == registry.SCHEMA and entry.get('engine') == registry.CONTRACT


def games():
    """The catalog as it was last fetched, with what is already here. No network."""
    _, refreshed, entries = _cached()
    here = registry.modules()
    answer = []
    for name, entry in sorted(entries.items()):
        module = here.get(name)
        newer = module is not None and registry.version(entry) > registry.version(module)
        answer.append({
            **{key: entry[key] for key in SHOWN if key in entry},
            'cover': _cover(entry), 'size': entry['package']['size'], 'usable': usable(entry),
            'installed': module['version'] if module else None, 'source': module['source'] if module else None,
            # A module from a developer's folder is theirs to update.
            'update': newer and usable(entry) and module['source'] != 'local',
        })
    return {'refreshed': refreshed, 'games': answer}


# --- fetching ----------------------------------------------------------------

def _allowed(address):
    parts = urllib.parse.urlsplit(address)
    return parts.scheme == 'https' or parts.scheme == 'http' and parts.hostname in ('127.0.0.1', 'localhost')


class _Redirects(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, response, code, message, headers, address):
        if not _allowed(address):
            raise Refused('The download was sent to an address without encryption')
        return super().redirect_request(request, response, code, message, headers, address)


def _certificates():
    """The system's own certificates. A bundled Python may look in the wrong place."""
    context = ssl.create_default_context()
    if not ssl.get_default_verify_paths().cafile:
        for known in ('/etc/ssl/certs/ca-certificates.crt', '/etc/pki/tls/certs/ca-bundle.crt',
                      '/etc/ssl/ca-bundle.pem', '/etc/ssl/cert.pem', '/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem'):
            if os.path.isfile(known):
                context.load_verify_locations(cafile=known)
                break
    return context


def _fetch(address, output, limit, report=None):
    """Copy an address into output, never more than limit. Return size and SHA-256."""
    if not _allowed(address):
        raise Refused(f'Only encrypted addresses are used, not {address}')
    opener = urllib.request.build_opener(_Redirects, urllib.request.HTTPSHandler(context=_certificates()))
    request = urllib.request.Request(address, headers={'User-Agent': 'RetroPrism', 'Accept-Encoding': 'identity'})
    done, digest, shown = 0, hashlib.sha256(), 0.0
    try:
        with opener.open(request, timeout=30) as response:
            while chunk := response.read(1 << 18):
                done += len(chunk)
                if done > limit:
                    raise Refused('The download is larger than the catalog says')
                digest.update(chunk)
                output.write(chunk)
                if report and time.monotonic() - shown > 0.1:
                    shown = time.monotonic()
                    report(done / limit)
    except urllib.error.HTTPError as error:
        raise Unavailable(f'{urllib.parse.urlsplit(address).hostname} answered {error.code}') from None
    except (urllib.error.URLError, OSError, http.client.HTTPException) as error:
        if getattr(error, 'errno', None) in (errno.ENOSPC, errno.EDQUOT, errno.EACCES, errno.EROFS):
            raise
        raise Unavailable(f'Could not download it: {getattr(error, "reason", error)}') from None
    return done, digest.hexdigest()


def _fetch_file(source, entry, path, report=None):
    with path.open('xb') as output:
        size, digest = _fetch(urllib.parse.urljoin(source, entry['url']), output, entry['size'], report)
    if size < entry['size']:
        raise Unavailable('The download was cut short')
    if digest != entry['sha256']:
        raise Refused('The download does not match the catalog, so it was thrown away')


@contextlib.contextmanager
def _workshop():
    """A private folder on the same disk as the modules. One change at a time."""
    folder().mkdir(parents=True, exist_ok=True)
    with (folder() / '.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        for left in folder().glob('.work-*'):  # A session that was killed cannot clean up.
            shutil.rmtree(left, ignore_errors=True)
        with tempfile.TemporaryDirectory(prefix='.work-', dir=folder()) as work:
            yield pathlib.Path(work)


def refresh():
    """Fetch the index, and the covers that are not here yet."""
    source = os.environ.get('RETROPRISM_INDEX') or INDEX
    with _workshop() as work:
        with (work / 'index').open('xb') as output:
            _fetch(source, output, MAX_INDEX)
        try:
            index = json.loads((work / 'index').read_text(encoding='utf-8'))
        except ValueError:
            raise Refused('The catalog could not be read') from None
        entries = check(index)
        covers = folder() / '.covers'
        covers.mkdir(exist_ok=True)
        for number, entry in enumerate(entries.values()):
            if 'cover' not in entry or _cover(entry):
                continue
            path = work / f'cover-{number}'
            try:  # A game without its picture is still a game.
                _fetch_file(source, entry['cover'], path)
            except (Unavailable, Refused):
                continue
            with path.open('rb') as image:
                head = image.read(4)
            kind = next((suffix for magic, suffix in COVERS.items() if head.startswith(magic)), None)
            if kind:
                path.replace(covers / (entry['cover']['sha256'] + kind))
        wanted = {entry['cover']['sha256'] for entry in entries.values() if 'cover' in entry}
        for path in covers.iterdir():
            if path.stem not in wanted:
                path.unlink()
        saved = work / 'saved'
        saved.write_text(json.dumps({'source': source, 'refreshed': int(time.time()), 'index': index}), encoding='utf-8')
        saved.replace(folder() / 'index.json')


# --- packages ------------------------------------------------------------------

def unpack(package, destination, name, limit):
    """Extract destination/name from a package holding that one folder.

    Only plain files and folders are accepted: a link is the usual way out of
    the destination, and no module needs one.
    """
    total = 0
    try:
        with tarfile.open(package, 'r:xz') as archive:
            for member in archive:
                parts = member.name.split('/')
                if parts[0] != name or any(part in ('', '.', '..') for part in parts) or '\\' in member.name or '\0' in member.name:
                    raise Refused(f'The package has a file outside its folder: {member.name!r}')
                target = destination.joinpath(*parts)
                if member.isdir():
                    target.mkdir(parents=True, exist_ok=True)
                    continue
                if not member.isreg():
                    raise Refused(f'The package has something that is not a file: {member.name!r}')
                total += member.size
                if total > limit:
                    raise Refused('The package is larger than the catalog says')
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open('xb') as output:
                    shutil.copyfileobj(archive.extractfile(member), output, 1 << 20)
                target.chmod(0o755 if member.mode & 0o100 else 0o644)
    except (tarfile.TarError, EOFError, FileExistsError, NotADirectoryError, IsADirectoryError) as error:
        raise Refused(f'The package is damaged: {error}') from None
    except Exception as error:
        if type(error).__name__ == 'LZMAError':
            raise Refused(f'The package is damaged: {error}') from None
        raise
    return destination / name


@contextlib.contextmanager
def _unused(name):
    """Hold a module still. Sessions keep a shared lock for as long as they run."""
    with (folder() / f'.lock-{name}').open('a') as lock:
        # Someone asking for the state of a game holds it for an instant.
        patience = time.monotonic() + 2
        while True:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                break
            except BlockingIOError:
                if time.monotonic() > patience:
                    raise InUse('Close the game first') from None
                time.sleep(0.05)
        yield


def hold(profile):
    """Keep a downloaded module in place while the program that follows runs."""
    if profile['source'] != 'downloaded':
        return
    lock = (folder() / f".lock-{profile['id']}").open('a')
    fcntl.flock(lock, fcntl.LOCK_SH)
    os.set_inheritable(lock.fileno(), True)
    profile['lock'] = lock  # Open for as long as this process needs the module.


def install(name, report):
    """Add a game, or bring it up to date. True when something changed."""
    source, _, entries = _cached()
    if name not in entries:
        raise KeyError(name)
    entry = entries[name]
    if not usable(entry):
        raise Refused('This game needs a newer version of RetroPrism')
    if (present := registry.newest(name)) and registry.version(present) >= registry.version(entry):
        return False
    with _workshop() as work:
        with _unused(name):  # Say so before downloading, but let the old version be played meanwhile.
            pass
        report('download', 0.0)
        _fetch_file(source, entry['package'], work / 'package', lambda share: report('download', share))
        report('unpack')
        made = unpack(work / 'package', work, name, entry['package']['unpacked'])
        try:
            profile = registry.load(made)
        except (OSError, ValueError) as error:
            raise Refused(f'The package cannot be used: {error}') from None
        if (profile['id'], profile['version']) != (name, entry['version']):
            raise Refused('The package holds another game or another version')
        place = folder() / name
        with _unused(name):
            if place.exists():
                place.rename(work / 'previous')
            made.rename(place)
    return True


def remove(name):
    """Take a downloaded module away. What was prepared with it, saves included, stays."""
    place = folder() / name
    if not (place / 'profile.json').is_file():
        raise KeyError(name)
    with _workshop() as work, _unused(name):
        place.rename(work / 'removed')
