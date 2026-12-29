"""Add, update and remove games from a catalog served on this computer."""
import functools
import hashlib
import http.server
import io
import json
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import unittest

ENGINE = pathlib.Path(__file__).resolve().parents[1]
DEMO = ENGINE / 'tests/fixtures/demo-game'
CLI, PACK = ENGINE / 'runtime/cli.py', ENGINE / 'runtime/package/pack.py'


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    slow = away = False
    asked = 0


class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        self.server.asked += 1
        if self.path == '/elsewhere.tar.xz':
            self.send_response(302)
            self.send_header('Location', self.server.away)
            self.end_headers()
        elif self.server.slow and self.path.endswith('.xz'):
            data = (pathlib.Path(self.directory) / self.path[1:]).read_bytes()
            self.send_response(200)
            self.end_headers()
            self.wfile.write(data[:100])
            self.wfile.flush()
            time.sleep(20)
        else:
            super().do_GET()


class CatalogTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.tmp = pathlib.Path(temporary.name)
        # An engine of its own, so no game beside this checkout takes part.
        self.engine = self.tmp / 'an engine/retroprism'
        shutil.copytree(ENGINE / 'runtime', self.engine / 'runtime', ignore=shutil.ignore_patterns('__pycache__', 'python'))
        self.home, self.site, self.packages = self.tmp / 'my home', self.tmp / 'site', self.tmp / 'packages'
        self.site.mkdir()
        self.server = Server(('127.0.0.1', 0), functools.partial(Handler, directory=str(self.site)))
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.base = f'http://127.0.0.1:{self.server.server_port}/'
        self.env = {name: value for name, value in os.environ.items() if not name.startswith('RETROPRISM_')}
        self.env |= {'RETROPRISM_HOME': str(self.home), 'RETROPRISM_INDEX': self.base + 'index.json', 'PYTHONDONTWRITEBYTECODE': '1'}

    def cli(self, *arguments, code=0):
        done = subprocess.run([sys.executable, self.engine / 'runtime/cli.py', *arguments], env=self.env, capture_output=True, text=True)
        self.assertEqual(done.returncode, code, done.stdout + done.stderr)
        self.assertNotIn('Traceback', done.stderr)
        return [json.loads(line) for line in done.stdout.splitlines()]

    def module(self, version='1.0.0', **changes):
        folder = self.tmp / f'made-{version}'
        shutil.copytree(DEMO, folder, dirs_exist_ok=True)
        profile = {**json.loads((DEMO / 'profile.json').read_text()), 'version': version, 'art': {'cover': 'cover.png'}, **changes}
        (folder / 'profile.json').write_text(json.dumps(profile))
        (folder / 'cover.png').write_bytes(b'\x89PNG' + version.encode())
        (folder / 'launch.sh').chmod(0o755)
        return folder

    def pack(self, *arguments, code=0):
        done = subprocess.run([sys.executable, PACK, *arguments], env=self.env, capture_output=True, text=True)
        self.assertEqual(done.returncode, code, done.stdout + done.stderr)
        return done

    def publish(self, version='1.0.0', **changes):
        shutil.rmtree(self.packages, ignore_errors=True)
        self.pack('pack', self.module(version, **changes), self.packages)
        previous = ['--previous', self.site / 'index.json'] if (self.site / 'index.json').exists() else []
        self.pack('index', self.packages, self.site, *previous)
        for path in self.packages.iterdir():
            shutil.copy(path, self.site)
        self.cli('catalog', '--refresh')

    def alter(self, change):
        """Publish an index someone tampered with."""
        index = json.loads((self.site / 'index.json').read_text())
        change(index['games'][0])
        (self.site / 'index.json').write_text(json.dumps(index))
        self.cli('catalog', '--refresh')

    def entry(self):
        return self.cli('catalog')[0]['games'][0]

    def listed(self):
        return {game['id']: game for game in self.cli('list')[0]['games']}

    def clean(self):
        """Nothing half done is left where modules live."""
        self.assertEqual([path.name for path in (self.home / '.modules').glob('.work-*')], [])

    def refuse(self, code=16):
        self.cli('install', '--game', 'demo-game', code=code)
        self.clean()

    def test_life_of_a_game(self):
        self.assertEqual(self.cli('catalog')[0]['games'], [])
        self.assertFalse(self.home.exists(), 'Looking at the catalog wrote something')
        self.publish()
        entry = self.entry()
        self.assertEqual((entry['installed'], entry['update'], entry['usable'], entry['about']), (None, False, True, 'Says hello and leaves.'))
        self.assertTrue(pathlib.Path(entry['cover']).read_bytes().endswith(b'1.0.0'))
        self.assertEqual(self.listed(), {})

        answers = self.cli('install', '--game', 'demo-game')
        self.assertEqual(answers[-1], {'event': 'installed', 'id': 'demo-game', 'changed': True})
        self.assertIn('download', [answer.get('name') for answer in answers])
        self.assertEqual(self.listed()['demo-game']['source'], 'downloaded')
        self.assertFalse(self.cli('install', '--game', 'demo-game')[-1]['changed'])

        disc = self.tmp / 'disc.bin'
        disc.write_text('demo\n')
        self.cli('prepare', '--game', 'demo-game', '--dump', disc)
        save = self.home / 'demo-game-test/my.sav'
        save.write_text('hours of play')
        self.cli('play', '--game', 'demo-game')

        self.publish('1.10.0')  # Newer than 1.9 would be, as a number and not as text.
        self.assertEqual((self.entry()['installed'], self.entry()['update']), ('1.0.0', True))
        self.cli('install', '--game', 'demo-game')
        self.assertEqual((self.entry()['installed'], self.entry()['update']), ('1.10.0', False))
        self.assertTrue(self.cli('status', '--game', 'demo-game')[0]['installed'])
        self.assertEqual(len(list((self.home / '.modules/.covers').iterdir())), 1)

        self.cli('remove', '--game', 'demo-game')
        self.assertEqual(self.listed(), {})
        self.assertEqual(save.read_text(), 'hours of play')
        self.cli('remove', '--game', 'demo-game', code=3)
        self.clean()

    def test_without_a_connection(self):
        self.publish()
        self.cli('install', '--game', 'demo-game')
        asked = self.server.asked
        self.cli('catalog'), self.cli('list'), self.cli('status', '--game', 'demo-game')
        self.assertEqual(self.server.asked, asked, 'Something used the network without being asked')
        self.env['RETROPRISM_INDEX'] = 'http://127.0.0.1:9/index.json'
        self.cli('catalog', '--refresh', code=15)
        self.assertEqual(self.entry()['installed'], '1.0.0')
        self.env['RETROPRISM_INDEX'] = self.base + 'missing.json'
        self.cli('catalog', '--refresh', code=15)
        self.clean()

    def test_the_newest_copy_wins(self):
        self.publish('2.0.0')
        self.cli('install', '--game', 'demo-game')
        bundled = self.engine / 'games/demo-game'
        for version, source in (('1.0.0', 'downloaded'), ('2.0.0', 'bundled'), ('3.0.0', 'bundled')):
            shutil.rmtree(bundled, ignore_errors=True)
            shutil.copytree(self.module(version), bundled)
            self.assertEqual(self.listed()['demo-game']['source'], source, version)
        self.assertFalse(self.entry()['update'])
        self.assertFalse(self.cli('install', '--game', 'demo-game')[-1]['changed'])
        self.env['RETROPRISM_GAMES'] = str(self.module('0.1.0'))
        self.assertEqual((self.listed()['demo-game']['source'], self.entry()['update']), ('local', False))

    def test_a_download_that_is_not_what_it_says(self):
        self.publish()
        package = self.site / 'demo-game-1.0.0.tar.xz'
        good = package.read_bytes()
        package.write_bytes(good[:-1] + bytes([good[-1] ^ 1]))
        self.refuse()
        package.write_bytes(good + b'more')
        self.refuse()
        package.write_bytes(good[:-10])
        self.refuse(code=15)
        package.write_bytes(good)
        self.alter(lambda game: game['package'].update(url='elsewhere.tar.xz'))
        self.server.away = 'http://example.invalid/package.tar.xz'
        self.refuse()
        for address in ('file:///etc/passwd', 'http://example.invalid/x', 'ftp://127.0.0.1/x'):
            self.alter(lambda game: game['package'].update(url=address))
            self.refuse()
        self.assertEqual(self.listed(), {})

    def forge(self, *members, unpacked=10000):
        """Publish a package with a right hash and the wrong contents."""
        package = self.site / 'forged.tar.xz'
        with tarfile.open(package, 'w:xz') as archive:
            for name, content in members:
                entry = tarfile.TarInfo(name)
                if isinstance(content, tuple):
                    entry.type, entry.linkname = content
                    content = b''
                entry.size = len(content)
                archive.addfile(entry, io.BytesIO(content))
        data = package.read_bytes()
        self.alter(lambda game: game.update(package={'url': package.name, 'size': len(data), 'unpacked': unpacked,
                                                     'sha256': hashlib.sha256(data).hexdigest()}))

    def test_a_package_that_reaches_outside(self):
        self.publish()
        profile = ('demo-game/profile.json', (self.module() / 'profile.json').read_bytes())
        outside = self.tmp / 'outside'
        for bad in (('../outside', b'x'), ('demo-game/../../../outside', b'x'), (str(outside), b'x'), ('other-game/file', b'x'),
                    ('demo-game/link', (tarfile.SYMTYPE, str(self.tmp))), ('demo-game/hard', (tarfile.LNKTYPE, 'demo-game/profile.json')),
                    ('demo-game/pipe', (tarfile.FIFOTYPE, '')), profile):
            with self.subTest(bad[0]):
                self.forge(profile, bad)
                self.refuse()
        self.forge(profile, ('demo-game/big', b'0' * 20000))
        self.refuse()
        self.assertFalse(outside.exists())
        self.assertEqual(self.listed(), {})

    def test_a_package_with_another_game(self):
        self.publish()
        made = json.loads((self.module() / 'profile.json').read_text())
        for change in ({'id': 'another'}, {'version': '9.0.0'}, {'engine': 2}, {'install': '../outside'}):
            with self.subTest(change):
                self.forge(('demo-game/profile.json', json.dumps({**made, **change}).encode()))
                self.refuse()
        self.alter(lambda game: game.update(engine=2))
        self.assertFalse(self.entry()['usable'])
        self.refuse()
        self.alter(lambda game: game.update(id='../demo-game'))
        self.assertEqual(self.cli('catalog')[0]['games'], [])
        (self.site / 'index.json').write_text('{"schema": 2, "games": []}')
        self.cli('catalog', '--refresh', code=16)

    def test_stopped_half_way(self):
        self.publish()
        self.server.slow = True
        work = subprocess.Popen([sys.executable, self.engine / 'runtime/cli.py', 'install', '--game', 'demo-game'], env=self.env, stdout=subprocess.PIPE)
        self.assertIn(b'download', work.stdout.readline())
        time.sleep(0.3)
        work.send_signal(signal.SIGTERM)
        self.assertNotEqual(work.wait(10), 0)
        work.stdout.close()
        self.clean()
        self.assertEqual(self.listed(), {})
        self.server.slow = False
        self.cli('install', '--game', 'demo-game')

        # The version that is here keeps working while the next one arrives.
        self.publish('1.1.0')
        self.server.slow = True
        work = subprocess.Popen([sys.executable, self.engine / 'runtime/cli.py', 'install', '--game', 'demo-game'], env=self.env, stdout=subprocess.PIPE)
        self.assertIn(b'download', work.stdout.readline())
        started = time.monotonic()
        self.cli('status', '--game', 'demo-game')
        self.assertLess(time.monotonic() - started, 5)
        work.send_signal(signal.SIGTERM)
        self.assertNotEqual(work.wait(10), 0)
        work.stdout.close()
        self.clean()
        self.assertEqual(self.listed()['demo-game']['version'], '1.0.0')

    def test_a_running_game_stays_put(self):
        (self.module() / 'launch.sh').write_text('#!/bin/bash\necho up\nexec sleep 20\n')
        self.pack('pack', self.tmp / 'made-1.0.0', self.packages)
        self.pack('index', self.packages, self.site)
        shutil.copy(self.packages / 'demo-game-1.0.0.tar.xz', self.site)
        self.cli('catalog', '--refresh')
        self.cli('install', '--game', 'demo-game')
        (self.home / 'demo-game-test').mkdir()
        (self.home / 'demo-game-test/game.txt').touch()
        game = subprocess.Popen([sys.executable, self.engine / 'runtime/cli.py', 'play', '--game', 'demo-game'], env=self.env,
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        self.addCleanup(game.stderr.close)
        self.addCleanup(game.wait)
        self.addCleanup(game.kill)
        self.assertEqual(game.stderr.readline(), b'up\n')
        self.cli('remove', '--game', 'demo-game', code=17)
        self.publish('1.1.0')
        self.refuse(code=17)
        self.assertEqual(self.entry()['installed'], '1.0.0')
        game.kill()
        game.wait()
        self.cli('install', '--game', 'demo-game')
        self.assertEqual(self.entry()['installed'], '1.1.0')

    def test_packages_are_repeatable(self):
        self.publish()
        first = (self.packages / 'demo-game-1.0.0.tar.xz').read_bytes()
        for path in (self.tmp / 'made-1.0.0').iterdir():
            os.utime(path, (1, 1))
        shutil.rmtree(self.packages)
        self.pack('pack', self.tmp / 'made-1.0.0', self.packages)
        self.assertEqual((self.packages / 'demo-game-1.0.0.tar.xz').read_bytes(), first)
        (self.tmp / 'made-1.0.0/new.txt').write_text('changed')
        shutil.rmtree(self.packages)
        self.pack('pack', self.tmp / 'made-1.0.0', self.packages)
        self.assertIn('kept its version', self.pack('index', self.packages, self.site, '--previous', self.site / 'index.json', code=1).stderr)
        self.pack('unpack', self.packages / 'demo-game-1.0.0.tar.xz', self.tmp / 'by hand')
        self.assertTrue(os.access(self.tmp / 'by hand/demo-game/launch.sh', os.X_OK))


if __name__ == '__main__':
    unittest.main()
