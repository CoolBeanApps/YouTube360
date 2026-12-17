#!/usr/bin/env python3
"""Package the compiled Xbox app and its GitHub update manifest."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import xml.etree.ElementTree as ET
import zipfile

from make_update_manifest import ARCHIVE_ROOT, NAME, PRODUCT, ROOT_FILES, make, safe


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def copy_assets(base, app):
    with zipfile.ZipFile(base) as archive:
        prefixes = [
            name[:-len('default.xex')]
            for name in archive.namelist()
            if name == ARCHIVE_ROOT + 'default.xex'
            or name.endswith('/USB/YouTube360/default.xex')
        ]
        if len(prefixes) != 1:
            raise ValueError('Use a complete YouTube360 runtime ZIP for base assets.')
        prefix = prefixes[0]
        seen = set()
        for entry in archive.infolist():
            if entry.is_dir() or not entry.filename.startswith(prefix):
                continue
            name = entry.filename[len(prefix):]
            if '..' in name.split('/') or '\\' in name or name.startswith('/'):
                raise ValueError('Base ZIP contains an unsafe path.')
            if not safe(name) or name in ROOT_FILES - {'COPYING'}:
                continue
            parts = name.split('/')
            if parts[0] == 'skins' and parts[1] != 'PM3.HD':
                continue
            if parts[0] == 'language' and parts[1] not in ('English', 'English (US)'):
                continue
            if name.lower() in seen:
                raise ValueError('Base ZIP contains duplicate paths.')
            seen.add(name.lower())
            target = app / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.read(entry))


def package(root, base):
    src = root / 'native-source'
    build = root / 'build'
    out = root / 'dist'
    out.mkdir(exist_ok=True)
    report = json.loads((build / 'build.json').read_text())
    version, channel = report['version'], report['channel']
    runtime = out / ('YouTube360-' + version + '-Xbox360.zip')
    manifest = out / NAME

    with tempfile.TemporaryDirectory(prefix='package-', dir=out) as staging:
        staging = Path(staging)
        app = staging / 'app'
        app.mkdir()
        copy_assets(base, app)
        for name in ('skins/PM3.HD', 'system/youtube360'):
            shutil.copytree(src / name, app / name, dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns('.*'))
        for name in ('media/splash.png', 'system/keymap.xml', 'COPYING'):
            shutil.copy2(src / name, app / name)
        for name in ('settings.xml', 'sources.xml'):
            shutil.copy2(src / name, app / 'system/youtube360' / ('initial-' + name))
        for name in ('youtube360-cacert.pem', 'GOOGLE-SETUP.txt', 'README.txt'):
            shutil.copy2(root / name, app / name)
        shutil.copy2(root / 'assets/QR-LICENSE.txt', app / 'LICENSE-QRCode.txt')
        shutil.copy2(root / 'assets/GoogleVideo-LICENSE.txt', app / 'LICENSE-GoogleVideo.txt')
        shutil.copy2(build / 'default.xex', app / 'default.xex')
        shutil.copy2(build / 'update-helper/YouTube360-Updater.xex',
                     app / 'system/yt360-installer.bin')
        shutil.copy2(build / 'build.json', app / 'build.json')
        (app / 'release-info.json').write_text(json.dumps(dict(
            product=PRODUCT, version=version, channel=channel, updater_format=1
        ), indent=2) + '\n')

        if report['title_id'] != '0x59543336':
            raise ValueError('Unexpected Xbox title ID.')
        for name in ('default.xex', 'system/yt360-installer.bin'):
            with (app / name).open('rb') as stream:
                if stream.read(4) != b'XEX2':
                    raise ValueError('Invalid Xbox executable: ' + name)
        for folder, key in ((src, 'client_source_sha256'), (app, 'runtime_files_sha256')):
            for name, expected in report[key].items():
                if digest(folder / name) != expected:
                    raise ValueError('File changed after the native build: ' + name)
        for file in (root / 'src').iterdir():
            if file.is_file() and file.read_bytes() != (src / 'xbmc360/youtube360' / file.name).read_bytes():
                raise ValueError('Portable and native sources differ: ' + file.name)

        skin_dir = app / 'skins/PM3.HD'
        fonts = {element.findtext('name') for element in ET.parse(skin_dir / 'Font.xml').iter('font')}
        if not {element.text for element in ET.parse(skin_dir / 'Home.xml').iter('font')} <= fonts:
            raise ValueError('Home.xml uses an undefined font.')

        files = sorted(p for p in app.rglob('*') if p.is_file())
        hashes = [digest(path) + '  ' + path.relative_to(app).as_posix() for path in files]
        (app / 'SHA256SUMS').write_text('\n'.join(hashes) + '\n')
        with zipfile.ZipFile(staging / runtime.name, 'w', zipfile.ZIP_DEFLATED,
                             compresslevel=6, allowZip64=False) as archive:
            for path in sorted(files + [app / 'SHA256SUMS']):
                archive.write(path, ARCHIVE_ROOT + path.relative_to(app).as_posix())
        make(staging / runtime.name, staging / manifest.name)
        (staging / runtime.name).replace(runtime)
        (staging / manifest.name).replace(manifest)

    for path in (runtime, manifest):
        print(path.name, path.stat().st_size, digest(path))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base-runtime', type=Path, required=True)
    args = parser.parse_args()
    package(Path(__file__).resolve().parents[1], args.base_runtime)
