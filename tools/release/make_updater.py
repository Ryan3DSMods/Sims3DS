#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
# distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
"""Packs the "Update the game" half of web/index.html and the built app into ONE html file that updates a player's SD card, offline.

    tools/release/make_updater.py 1.1                         -> dist/Sims3DS-Update-1.1.html
    tools/release/make_updater.py "test 22 Dec" --test        -> without the QR code (it installs the published release)

No game data is involved: only sims.3dsx, sims.cia and sims-old3ds.cia go in; the player picks the console on the page.
"""
import argparse, base64, json, pathlib, re

REPO = pathlib.Path(__file__).resolve().parents[2]
PLAT = REPO / 'src/platform/3ds'
ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('version')
ap.add_argument('--3dsx', dest='tdsx', type=pathlib.Path, default=PLAT / 'sims.3dsx')
ap.add_argument('--cia', type=pathlib.Path, default=PLAT / 'sims.cia')
ap.add_argument('--cia-old', type=pathlib.Path, default=PLAT / 'sims-old3ds.cia')
ap.add_argument('--out', type=pathlib.Path, default=REPO / 'dist')
ap.add_argument('--test', action='store_true', help='a build that is not published: leave the QR code out')
a = ap.parse_args()

files = {'sims.3dsx': a.tdsx.read_bytes(), 'sims.cia': a.cia.read_bytes(), 'sims-old3ds.cia': a.cia_old.read_bytes()}
assert files['sims.3dsx'][:4] == b'3DSX', 'not a .3dsx'
for n in ('sims.cia', 'sims-old3ds.cia'): assert files[n][:4] == b'\x20\x20\x00\x00', n + ' is not a .cia'
web = REPO / 'web'
html = (web / 'index.html').read_text(encoding='utf-8')
html = re.sub(r'<!--SETUP-->.*?<!--/SETUP-->', '', html, flags=re.S).replace('data-mode="setup"', 'data-mode="update"')
def put(old, new):
    global html
    assert html.count(old) == 1, old
    html = html.replace(old, new)
put('<link rel="stylesheet" href="style.css">', '<style>\n' + (web / 'style.css').read_text(encoding='utf-8') + '</style>')
html = re.sub(r'<!--QR-->.*?<!--/QR-->', lambda m: '' if a.test else ''.join('<div class="only-%s">%s</div>' % (k, (web / f).read_text(encoding='utf-8')) for k, f in (('new', 'qr-update.svg'), ('old', 'qr-update-old3ds.svg'))), html, flags=re.S)
embed = {'version': a.version if a.test else 'v' + a.version.lstrip('v'), 'qr': not a.test,
         'files': {k: base64.b64encode(v).decode() for k, v in files.items()}}
put('<!--EMBED-->', '<script>window.SIMS3DS_EMBED=' + json.dumps(embed) + ';</script>')
put('<script src="update.js"></script>', '<script>\n' + (web / 'update.js').read_text(encoding='utf-8') + '</script>')
a.out.mkdir(parents=True, exist_ok=True)
out = a.out / ('Sims3DS-Update-' + re.sub(r'[^A-Za-z0-9.]+', '-', a.version.lstrip('v')) + '.html')
out.write_text(html, encoding='utf-8')
print(f'make_updater: OK -> {out} ({out.stat().st_size / 1e6:.1f} MB)')
