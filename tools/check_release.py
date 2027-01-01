#!/usr/bin/env python3
"""Verify the signed public APK using Android SDK Build Tools on PATH."""
import argparse
import hashlib
import io
import json
import re
import subprocess
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'android/app/src/main'
SIGNER = '6b24a32f46a25604859f524218fe8bc195a4c68e8ce39a5e202d961c54725d61'
LIBS = {'libSDL2.so', 'libdxvk_d3d9.so', 'libmain.so', 'libc++_shared.so', 'libhook_impl.so', 'libmain_hook.so'}
PERMISSIONS = {'VIBRATE', 'MANAGE_EXTERNAL_STORAGE', 'READ_EXTERNAL_STORAGE', 'WRITE_EXTERNAL_STORAGE'}


def check(ok, message):
    if not ok:
        raise SystemExit(message)


def check_files(archive):
    names = archive.namelist()
    check(len(set(names)) == len(names) and not archive.testzip(), 'Bad ZIP or duplicate entries')
    for name in names:
        check(not name.lower().endswith(('.dll', '.exe', '.esm', '.esp', '.bsa', '.ess', '.bik',
                                         '.mp3', '.wav', '.jks', '.p12', '.keystore', '.pem')),
              f'Unexpected file {name}')
        data = archive.read(name)
        for marker in (b'/Users/', b'/home/', b'github_pat_', b'BEGIN PRIVATE KEY'):
            check(marker not in data, f'Local path or sensitive marker in {name}')


def check_theme(apk, folder, theme_id):
    name = f'assets/obui/{folder}.obui'
    packed = apk.read(name)
    check(packed == (SRC / name).read_bytes(), f'Mismatched {name}')
    with ZipFile(io.BytesIO(packed)) as ui:
        check_files(ui)
        check(json.loads(ui.read('manifest.json'))['id'] == theme_id, f'Unexpected ID for {name}')
        sources = {f.name: f for directory in ['common', folder]
                   for f in (SRC / 'obui' / directory).iterdir() if f.is_file() and not f.name.startswith('.')}
        sources['parchment.webp'] = SRC / 'res/drawable-nodpi/launcher_parchment_texture.webp'
        check(set(sources) == set(ui.namelist()), f'Unexpected contents in {name}')
        for key, file in sources.items():
            check(file.read_bytes() == ui.read(key), f'Stale {name}/{key}')
        scripts = re.findall(r'<script src="([^"]+)"', ui.read('index.html').decode())
        check(scripts and scripts[0] == 'language.js' and set(scripts) <= sources.keys(),
              f'Broken script references in {name}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    parser.add_argument('version', help='Expected Android versionName')
    args = parser.parse_args()
    check(re.fullmatch(r'[0-9]+\.[0-9]+(?:\.[0-9]+)?', args.version), 'Expected a plain release version')
    check(args.apk.name == f'Oblivion-Duo-{args.version}.apk', 'Unexpected release filename')
    cert = subprocess.check_output(['apksigner', 'verify', '--print-certs', args.apk], text=True)
    check(re.findall(r'certificate SHA-256 digest: (\w+)', cert) == [SIGNER], 'Wrong release certificate')
    subprocess.run(['zipalign', '-c', '-P', '16', '4', args.apk], check=True)
    info = subprocess.check_output(['aapt', 'dump', 'badging', args.apk], text=True)
    for expected in ("package: name='com.staboness.oblivionduo'", f"versionName='{args.version}'",
                     "application-label:'Oblivion Duo'", "launchable-activity: name='com.tj.oblivion.LauncherActivity'",
                     "native-code: 'arm64-v8a'", "sdkVersion:'28'"):
        check(expected in info, f'Missing {expected}')
    check('application-debuggable' not in info and 'application-testOnly' not in info, 'Debug/test APK')
    permissions = set(re.findall(r"^uses-permission[^:]*: name='([^']+)'", info, re.M))
    check(permissions == {'android.permission.' + p for p in PERMISSIONS}, 'Review permission changes')
    with ZipFile(args.apk) as apk:
        check_files(apk)
        libs = {n for n in apk.namelist() if n.startswith('lib/')}
        check(libs == {'lib/arm64-v8a/' + n for n in LIBS}, 'Review native libraries')
        dxvk = apk.read('lib/arm64-v8a/libdxvk_d3d9.so')
        for marker in (b'Java_com_tj_oblivion_DriverRuntime_load', b'Java_com_tj_oblivion_DriverRuntime_ready'):
            check(marker in dxvk, 'Missing Vulkan driver entry point')
        main_lib = apk.read('lib/arm64-v8a/libmain.so')
        check(b'Java_com_tj_oblivion_FpsOverlay_presentedFrames' in main_lib, 'Missing game FPS counter')
        check(b'Oblivion Duo v' not in main_lib, 'Unexpected version prefix in title screen')
        resources = apk.read('resources.arsc')
        for encoding in ('utf-8', 'utf-16le'):
            check('v%1$s'.encode(encoding) not in resources, 'Unexpected version prefix in launcher')
        for marker in (b'DuoPerf', b'gamepad.cfg', b'fMouseSensitivity', b'bindings', b'padLayout'):
            check(marker in main_lib, f'Missing {marker!r} in native runtime')
        for notice in ('LICENSE.md', 'HIDAPI.txt', 'SDL2.txt', 'dxvk-native.txt', 'Android-NDK.txt', 'AdrenoTools.txt', 'linkernsbypass.txt'):
            check(apk.read('assets/licenses/' + notice), f'Missing {notice}')
        check(b'setDuoLanguage' in apk.read('assets/guide/README.md'), 'Stale OBUI guide')
        check_theme(apk, 'default', 'parchment')
        for theme in ('arcane-glass', 'dark', 'obsidian', 'moonstone', 'navigator', 'codex', 'alchemy'):
            check_theme(apk, theme, theme)
    print(hashlib.sha256(args.apk.read_bytes()).hexdigest(), args.apk.name)


if __name__ == '__main__':
    main()
