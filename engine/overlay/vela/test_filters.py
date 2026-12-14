"""Verify network blocking by observing real requests, not DOM visibility."""
import os
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

BINARY = Path(__file__).resolve().parents[1] / 'target/debug/servoshell'


def check(enabled):
    seen = set()
    done = threading.Event()
    blocked = {'/ads/cbr.js', '/adobe-analytics.js', '/ads/cbr.js?via=redirect'}
    controls = {'/', '/app.js', '/jump', '/report/ok'}

    class Page(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            pass

        def do_GET(self):
            if self.path != '/favicon.ico':
                seen.add(self.path)
            if self.path == '/jump':
                self.send_response(302)
                self.send_header('Location', '/ads/cbr.js?via=redirect')
                self.end_headers()
                return
            body = b"""<!doctype html>
            <script src="/ads/cbr.js"></script>
            <script src="/adobe-analytics.js"></script>
            <script src="/jump"></script>
            <script src="/app.js"></script>
            <script>fetch('/report/'+window.control)</script>""" if self.path == '/' else (
                b'window.control="ok";' if self.path == '/app.js' else b'')
            self.send_response(200)
            self.send_header('Content-Type', 'text/html' if self.path == '/' else 'text/javascript')
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(body)
            if self.path.startswith('/report/'):
                done.set()

    with tempfile.TemporaryDirectory() as home, ThreadingHTTPServer(('127.0.0.1', 0), Page) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        env = dict(PATH=os.environ['PATH'], HOME=home, XDG_RUNTIME_DIR=home,
                   XDG_CONFIG_HOME=home+'/config', XDG_DATA_HOME=home+'/data',
                   XDG_CACHE_HOME=home+'/cache', LIBGL_ALWAYS_SOFTWARE='1')
        flags = [] if enabled else ['--pref=vela_network_filters=false']
        with subprocess.Popen([BINARY, '-z', *flags, f'http://127.0.0.1:{server.server_port}/'], env=env) as proc:
            try:
                assert done.wait(20), (proc.poll(), seen)
                assert seen == (controls if enabled else controls | blocked), seen
            finally:
                proc.terminate()
                server.shutdown()
        print('PASS filters:', enabled, sorted(seen))


if __name__ == '__main__':
    check(True)
    check(False)
