#!/usr/bin/env python3
"""Exercise the native updater with host storage and a fake GitHub release."""
import argparse
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import threading
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from make_update_manifest import ARCHIVE_ROOT, NAME, PRODUCT, make

REPO_PATH = '/repos/CoolBeanApps/YouTube360/releases'
ASSET_ROOT = 'https://github.com/CoolBeanApps/YouTube360/releases/download/'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def compile_probe(work):
    native = ROOT / 'native-source'
    tls = native / 'libraries/libcurl/mbedTLS'
    updater = native / 'xbmc360/youtube360/updates'
    objects = []
    for name in ('sha256', 'platform_util'):
        obj = work / (name + '.o')
        subprocess.run(['gcc', '-I', str(tls / 'include'), '-c',
                        str(tls / 'library' / (name + '.c')), '-o', str(obj)], check=True)
        objects.append(obj)
    probe = work / 'update_probe'
    subprocess.run([
        'g++', '-std=c++03', '-DYT360_UPDATE_TEST_HTTP', '-I', str(tls / 'include'),
        '-I', str(updater), str(ROOT / 'tests/update_probe.cpp'),
        *[str(updater / ('Update' + name + '.cpp'))
          for name in ('Core', 'Files', 'Package', 'Engine', 'Http')],
        *map(str, objects), '-lz', '-lcurl', '-o', str(probe)
    ], check=True)
    return probe


def xex_fixture(marker):
    image = bytearray(6144)
    image[:4] = b'XEX2'
    struct.pack_into('>III', image, 8, 4096, 0, 0x180)
    struct.pack_into('>I', image, 20, 3)
    for i, (key, value) in enumerate(((0x3ff, 0x100), (0x30000, 0x41), (0x40006, 0x140))):
        struct.pack_into('>II', image, 24 + i * 8, key, value)
    struct.pack_into('>IHH', image, 0x100, 8, 0, 1)
    struct.pack_into('>I', image, 0x14c, 0x59543336)
    image[4096:4098] = b'MZ'
    struct.pack_into('<I', image, 4096 + 60, 0x80)
    image[0x1080:0x1084] = b'PE\0\0'
    struct.pack_into('<H', image, 0x1084, 0x1f2)
    image[-1] = marker
    return bytes(image)


def fixture(work):
    version = '0.8.0-dev.2'
    package = work / ('YouTube360-' + version + '-Xbox360.zip')
    manifest = work / NAME
    files = {
        'default.xex': xex_fixture(1),
        'system/yt360-installer.bin': xex_fixture(2),
        'youtube360-cacert.pem': b'test certificate',
        'release-info.json': json.dumps(dict(product=PRODUCT, version=version,
            channel='developer', updater_format=1)).encode(),
        'build.json': json.dumps(dict(version=version, channel='developer',
            xex_sha256=sha(xex_fixture(1)), helper_sha256=sha(xex_fixture(2)))).encode(),
        'skins/PM3.HD/Home.xml': b'<window>new</window>',
    }
    with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED) as archive:
        for name, data in files.items():
            archive.writestr(ARCHIVE_ROOT + name, data)
    make(package, manifest)
    return package, manifest


def install_tree(root):
    old = {'default.xex': xex_fixture(10), 'system/yt360-installer.bin': xex_fixture(11)}
    old['build.json'] = json.dumps(
        dict(helper_sha256=sha(old['system/yt360-installer.bin']))).encode()
    private = {
        'settings.xml': b'<settings/>',
        'sources.xml': b'<sources/>',
        'system/mediasources.xml': b'<mediasources/>',
        'youtube360-google.json': b'fixture Google config',
        'youtube360-account.json': b'fixture account',
        'youtube360-history.json': b'fixture history',
    }
    for name, data in (old | private).items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return old, private


def assert_files(root, files):
    for name, data in files.items():
        assert (root / name).read_bytes() == data, name


def probe_run(probe, command, root, code=0, endpoint=None):
    env = os.environ.copy()
    if endpoint:
        env['YT360_TEST_ENDPOINT'] = endpoint
    result = subprocess.run([str(probe), command, str(root)], env=env,
                            capture_output=True, text=True, timeout=60)
    assert result.returncode == code, (command, result.returncode, result.stderr)
    return result.stderr


def test_update(probe, work, package, manifest):
    payload = package.read_bytes()
    text = manifest.read_bytes()
    metadata = json.loads(text)
    with zipfile.ZipFile(package) as archive:
        files = {name[len(ARCHIVE_ROOT):]: archive.read(name) for name in archive.namelist()}
    tag = 'v' + metadata['version']
    release = dict(id=10, tag_name=tag, prerelease=True, draft=False, body='Test')
    assets = {package.name: payload, NAME: text}
    release['assets'] = [
        dict(name=name, state='uploaded', size=len(data), digest='sha256:' + sha(data),
             browser_download_url=ASSET_ROOT + tag + '/' + name)
        for name, data in assets.items()
    ]

    class GitHubFixture(BaseHTTPRequestHandler):
        corrupt = False
        bad_redirect = False

        def log_message(self, *_):
            pass

        def do_GET(self):
            assert 'Authorization' not in self.headers and 'Cookie' not in self.headers
            if self.path.startswith(REPO_PATH + '?'):
                body = json.dumps([dict(release, draft=True), release]).encode()
            elif self.path.startswith('/CoolBeanApps/YouTube360/releases/download/' + tag + '/'):
                self.send_response(302)
                address = ('https://example.invalid/file' if self.bad_redirect else
                           'https://release-assets.githubusercontent.com/github-production-release-asset/'
                           + self.path.rsplit('/', 1)[1])
                self.send_header('Location', address)
                self.end_headers()
                return
            else:
                name = self.path.rsplit('/', 1)[1]
                body = assets[name]
                if name == package.name and self.corrupt:
                    body = bytes([body[0] ^ 1]) + body[1:]
            self.send_response(200)
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    with ThreadingHTTPServer(('127.0.0.1', 0), GitHubFixture) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        endpoint = 'http://127.0.0.1:' + str(server.server_port)
        try:
            success = work / 'success'
            _, private = install_tree(success)
            probe_run(probe, 'download', success, endpoint=endpoint)
            probe_run(probe, 'install', success)
            assert_files(success, files | private)
            assert not (success / 'YouTube360-Updater.xex').exists()

            corrupt = work / 'corrupt'
            old, private = install_tree(corrupt)
            GitHubFixture.corrupt = True
            assert 'checksum' in probe_run(probe, 'download', corrupt, 1, endpoint)
            assert_files(corrupt, old | private)
            assert not (corrupt / 'yt360-update/package.part').exists()
            GitHubFixture.bad_redirect = True
            assert 'unsupported address' in probe_run(probe, 'download', corrupt, 1, endpoint)
        finally:
            server.shutdown()
            thread.join()

    interrupted = work / 'interrupted'
    old, private = install_tree(interrupted)
    staged = interrupted / 'yt360-update'
    staged.mkdir()
    (staged / 'package.zip').write_bytes(payload)
    (staged / 'manifest.json').write_bytes(text)
    probe_run(probe, 'queue', interrupted)
    probe_run(probe, 'interrupt', interrupted, 99)
    assert not (interrupted / 'default.xex').exists()
    probe_run(probe, 'recover', interrupted)
    assert_files(interrupted, old | private)
    print('Update download, corruption and redirect rejection, install, and interrupted recovery passed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', nargs=2, type=Path, metavar=('ZIP', 'MANIFEST'))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='yt360-update-test-') as directory:
        work = Path(directory)
        test_update(compile_probe(work), work, *(args.release or fixture(work)))
