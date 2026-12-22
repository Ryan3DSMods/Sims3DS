#!/usr/bin/env python3
# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
# distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
"""Installs an unpublished sims.cia on a 3DS over your own Wi-Fi: shows a QR code for FBI > Remote Install > Scan QR Code.

    python3 wireless_install.py                 (the packed file has the app inside; else src/platform/3ds/sims.cia)
    python3 wireless_install.py other.cia
    python3 wireless_install.py --ip 192.168.1.20     (when it picked the wrong network address)
    python3 wireless_install.py --pack test-2         (maintainer: one file with the app inside -> dist/)

Only the page and sims.cia are served, only while this runs, and only on your own network. Python 3.7+, nothing to install.
"""
import argparse, base64, http.server, ipaddress, pathlib, re, socket, subprocess, sys, threading, webbrowser

CIA_B64 = ''
QR_JS = ''   # qrcode-generator (MIT, Kazuhiko Arase); filled when packed
PAGE = '''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Sims3DS wireless install</title><style>
body{margin:0;font:17px/1.5 system-ui,sans-serif;background:#eef3fb;color:#14213a}
main{max-width:720px;margin:32px auto;background:#fff;border-radius:16px;padding:28px;box-shadow:0 6px 24px rgba(15,40,90,.12)}
h1{margin:0 0 4px;font-size:28px}.row{display:flex;gap:28px;align-items:center;flex-wrap:wrap;margin:18px 0}
#qr svg{width:260px;height:260px;display:block}ol{flex:1;min-width:260px;padding-left:22px}li{margin:8px 0}
#s{padding:12px 14px;border-radius:10px;background:#e6eefb;font-weight:600}#s.ok{background:#dff5e3;color:#157a2a}
small{color:#5a6782;display:block;margin-top:14px}code{background:#e6eefb;padding:1px 5px;border-radius:4px}</style>
<main><h1>Install on your 3DS over Wi-Fi</h1>
<div class="row"><div id="qr"></div><ol><li>Connect the 3DS to the <b>same Wi-Fi</b> as this computer and close the game.</li>
<li>Open <b>FBI</b>, then <b>Remote Install</b>, then <b>Scan QR Code</b>.</li><li>Point the camera at this code, then press <b>A</b> to install.</li>
<li>Start the game from the HOME Menu.</li></ol></div>
<div id="s" role="status">Waiting for your 3DS...</div>
<small>If your computer asks whether Python may accept incoming connections, choose <b>Allow</b>. Address in the code: <code>@URL@</code>.
This way does not back up your saves. Keep the Terminal window open until the 3DS is done.</small></main>
<script>@QR@</script><script>
const q=qrcode(0,'M');q.addData('@URL@');q.make();document.getElementById('qr').innerHTML=q.createSvgTag({scalable:true,margin:16});
setInterval(async()=>{const s=document.getElementById('s');try{const j=await(await fetch('status')).text();
if(j==='done'){s.className='ok';s.textContent='Your 3DS has the whole file. Finish the install on the 3DS.'}
else if(j!=='wait'){s.className='';s.textContent='Sending to your 3DS: '+j+'%'}}catch(e){s.className='';s.textContent='Stopped. Run the tool again to continue.'}},700)</script></html>'''


def my_ip():
    """The address on the home network; the Wi-Fi / Ethernet port first, so that a VPN does not get in the way."""
    found = []
    if sys.platform == 'darwin':
        for port in ('en0', 'en1', 'en2', 'en3', 'en4', 'en5'):
            try: found.append(subprocess.run(['ipconfig', 'getifaddr', port], capture_output=True, text=True).stdout.strip())
            except OSError: break
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(('192.0.2.1', 9))  # sends nothing: only asks which address would be used
        found.append(s.getsockname()[0])
    except OSError: pass
    finally: s.close()
    found = [a for a in found if a]
    for a in found:
        ip = ipaddress.ip_address(a)
        if ip.is_private and not ip.is_loopback and not ip.is_link_local: return a
    return found[0] if found else None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cia', nargs='?', type=pathlib.Path)
    ap.add_argument('--ip')
    ap.add_argument('--port', type=int, default=8080)
    ap.add_argument('--no-browser', action='store_true')
    ap.add_argument('--pack', metavar='NAME')
    ap.add_argument('--qr-js', type=pathlib.Path, help='qrcode.js of the npm package qrcode-generator (for --pack)')
    a = ap.parse_args()
    if a.cia or not CIA_B64:
        cia = (a.cia or pathlib.Path(__file__).resolve().parents[2] / 'src/platform/3ds/sims.cia').read_bytes()
    else: cia = base64.b64decode(CIA_B64)
    if cia[:4] != b'\x20\x20\x00\x00': sys.exit('That is not a .cia file.')
    if a.pack:
        src = pathlib.Path(__file__).read_text(encoding='utf-8')
        src = src.replace("CIA_B64 = ''", "CIA_B64 = '" + base64.b64encode(cia).decode() + "'", 1)
        src = src.replace("QR_JS = ''", 'QR_JS = ' + repr(a.qr_js.read_text(encoding='utf-8')), 1)
        out = pathlib.Path(__file__).resolve().parents[2] / 'dist' / f'Sims3DS-Wireless-{a.pack}.py'
        out.parent.mkdir(exist_ok=True); out.write_text(src, encoding='utf-8'); print('OK ->', out); return
    if not QR_JS: sys.exit('This copy has no QR code generator: make one with --pack NAME --qr-js qrcode.js')
    ip = a.ip or my_ip()
    if not ip: sys.exit('This computer is not on a network. Connect it to the same Wi-Fi as the 3DS and try again.')
    state = {'s': 'wait'}

    class H(http.server.BaseHTTPRequestHandler):
        def head(self, kind, n):
            self.send_response(200); self.send_header('Content-Type', kind); self.send_header('Content-Length', str(n))
            self.send_header('Cache-Control', 'no-store'); self.end_headers()
        def do_HEAD(self): self.serve(False)
        def do_GET(self): self.serve(True)
        def serve(self, body):
            path = self.path.split('?')[0]
            if path == '/sims.cia':
                self.head('application/octet-stream', len(cia))
                if not body: return
                try:
                    for p in range(0, len(cia), 65536):
                        self.wfile.write(cia[p:p + 65536]); state['s'] = str(min(99, 100 * p // len(cia)))
                    state['s'] = 'done'; print('The 3DS has the whole file.')
                except OSError: state['s'] = 'wait'; print('The download was interrupted; scan the code again.')
                return
            if path == '/': kind, b = 'text/html; charset=utf-8', page
            elif path == '/status': kind, b = 'text/plain', state['s'].encode()
            else: self.send_error(404); return
            self.head(kind, len(b))
            if body: self.wfile.write(b)
        def log_message(self, *args): pass

    srv = None
    for port in range(a.port, a.port + 20):
        try: srv = http.server.ThreadingHTTPServer(('0.0.0.0', port), H); break
        except OSError: continue
    if srv is None: sys.exit('No free port found.')
    url = f'http://{ip}:{port}/sims.cia'
    page = PAGE.replace('@URL@', url).replace('@QR@', QR_JS).encode('utf-8')
    print(f'\nReady. The QR code is on this page: http://localhost:{port}/\nThe 3DS downloads from: {url}\n'
          'Leave this window open. Press Ctrl+C when the 3DS is done.\n', flush=True)
    if not a.no_browser: threading.Timer(0.5, webbrowser.open, [f'http://localhost:{port}/']).start()
    try: srv.serve_forever()
    except KeyboardInterrupt: print('\nStopped.')


main()
