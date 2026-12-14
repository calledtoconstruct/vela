"""Loopback test for Vela's network-level beacon policy. No real desktop."""
import os
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

BINARY = Path(__file__).resolve().parents[1] / 'target/debug/servoshell'


def check(block, filters):
    seen = set()
    controls = {'/own', '/jump', '/fetch', '/ready'}
    foreign = {'/cross', '/redirected'}

    class Page(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            pass

        def do_GET(self):
            body = f"""<!doctype html><script>
            navigator.sendBeacon('/own','ok');
            navigator.sendBeacon('/jump','ok');
            navigator.sendBeacon('{other}/cross','ok');
            fetch('{other}/fetch', {{method:'POST', mode:'no-cors', keepalive:true, body:'ok'}})
                .then(() => fetch('/ready', {{method:'POST'}}));
            </script>""".encode() if self.path == '/' else b''
            self.send_response(200)
            self.send_header('Content-Type', 'text/html')
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            self.rfile.read(int(self.headers.get('Content-Length', 0)))
            seen.add(self.path)
            if self.path == '/jump':
                self.send_response(307)
                self.send_header('Location', other + '/redirected')
            else:
                self.send_response(204)
            self.end_headers()

    with tempfile.TemporaryDirectory() as home, ThreadingHTTPServer(('127.0.0.1', 0), Page) as server, \
            ThreadingHTTPServer(('127.0.0.2', 0), Page) as remote:
        other = f'http://127.0.0.2:{remote.server_port}'
        for endpoint in (server, remote):
            threading.Thread(target=endpoint.serve_forever, daemon=True).start()
        env = dict(PATH=os.environ['PATH'], HOME=home, XDG_RUNTIME_DIR=home,
                   XDG_CONFIG_HOME=home+'/config', XDG_DATA_HOME=home+'/data',
                   XDG_CACHE_HOME=home+'/cache', LIBGL_ALWAYS_SOFTWARE='1')
        flags = [] if block else ['--pref=vela_block_cross_site_beacons=false']
        if not filters:
            flags.append('--pref=vela_network_filters=false')
        with subprocess.Popen([BINARY, '-z', *flags, f'http://127.0.0.1:{server.server_port}/'], env=env) as proc:
            try:
                # EasyPrivacy independently matches *$ping,third-party.
                expected = controls if block or filters else controls | foreign
                end = time.monotonic() + 12
                while time.monotonic() < end and not expected <= seen and proc.poll() is None:
                    time.sleep(.05)
                time.sleep(1)
                assert proc.poll() is None and seen == expected, (block, filters, seen, expected)
            finally:
                proc.terminate()
                for endpoint in (server, remote):
                    endpoint.shutdown()
        print('PASS block:', block, 'filters:', filters, sorted(seen))


if __name__ == '__main__':
    for block in (True, False):
        for filters in (True, False):
            check(block, filters)
