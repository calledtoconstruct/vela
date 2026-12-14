"""Exercise the engine over loopback without a desktop or a personal profile."""
import os
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

BINARY = Path(__file__).resolve().parents[1] / 'target/debug/servoshell'


def check(enabled):
    seen = {}
    done = threading.Event()

    class Page(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            pass

        def do_GET(self):
            seen[self.path] = self.headers.get_all('Sec-GPC', [])
            if self.path == '/':
                self.send_response(302)
                self.send_header('Location', '/page')
                self.end_headers()
                return
            worker = self.path == '/worker.js'
            body = b'postMessage(navigator.globalPrivacyControl)' if worker else b"""<!doctype html>
            <script>const w = new Worker('/worker.js');
            w.onmessage = e => fetch('/report/' + navigator.globalPrivacyControl + '/' + e.data);
            </script>""" if self.path == '/page' else b''
            self.send_response(200)
            self.send_header('Content-Type', 'text/javascript' if worker else 'text/html')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            if self.path.startswith('/report/'):
                done.set()

    with tempfile.TemporaryDirectory() as home, ThreadingHTTPServer(('127.0.0.1', 0), Page) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        env = dict(PATH=os.environ['PATH'], HOME=home, XDG_RUNTIME_DIR=home,
                   XDG_CONFIG_HOME=home+'/config', XDG_DATA_HOME=home+'/data',
                   XDG_CACHE_HOME=home+'/cache', LIBGL_ALWAYS_SOFTWARE='1')
        flags = ['--pref=vela_global_privacy_control=true'] if enabled else []
        with subprocess.Popen([BINARY, '-z', *flags, f'http://127.0.0.1:{server.server_port}/'], env=env) as proc:
            try:
                assert done.wait(15), (proc.poll(), seen)
            finally:
                proc.terminate()
                server.shutdown()
        value = str(enabled).lower()
        for path in ['/', '/page', '/worker.js', f'/report/{value}/{value}']:
            assert seen.get(path) == (['1'] if enabled else []), (path, seen)
        print('PASS', enabled, seen)


if __name__ == '__main__':
    check(False)
    check(True)
