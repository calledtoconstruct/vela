"""Exercise the landing field in a fresh Vela profile, using loopback only."""
from display_guard import require_isolated_display
require_isolated_display()

import os
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import gi
gi.require_version('Atspi', '2.0')
from gi.repository import Atspi as A


def nodes(root):
    yield root
    for i in range(root.get_child_count()):
        yield from nodes(root.get_child_at_index(i))


def find(name, enabled=True):
    for _ in range(50):
        for app in nodes_of_desktop():
            if app.get_process_id() != proc.pid:
                continue
            for node in nodes(app):
                state = node.get_state_set()
                if (node.get_name() == name and state.contains(A.StateType.SHOWING)
                        and state.contains(A.StateType.ENABLED) == enabled):
                    return node
        time.sleep(.1)
    raise AssertionError((name, enabled))


def nodes_of_desktop():
    root = A.get_desktop(0)
    for i in range(root.get_child_count()):
        yield root.get_child_at_index(i)


hits = []
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != '/favicon.ico':
            hits.append(self.path)
        self.send_response(200)
        self.send_header('Content-Type', 'text/html')
        self.end_headers()
        self.wfile.write(b'<title>Harbor sample</title><p>Vela</p>')


# Keep workstation probes of localhost out of this isolated HTTP fixture.
with ThreadingHTTPServer(('127.0.0.2', 0), Page) as server:
    base = f'http://127.0.0.2:{server.server_port}'
    threading.Thread(target=server.serve_forever, daemon=True).start()
    proc = subprocess.Popen([sys.argv[1]], env=dict(os.environ, QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    try:
        go = 'Submit search or address'
        find(go, False)
        field = find('Search the web')
        assert field.set_text_contents(base + '/cancel-button')
        assert find('Clear query').do_action(0)
        find(go, False)
        assert A.Text.get_text(field, 0, -1) == ''
        assert field.grab_focus()
        query = base + '/cancel-escape'
        subprocess.run(['wtype', '-s', '200', query, '-s', '150'], check=True)
        find(go, True)
        assert A.Text.get_text(field, 0, -1) == query
        subprocess.run(['wtype', '-s', '150', '-k', 'Escape'], check=True)
        find(go, False)
        assert A.Text.get_text(field, 0, -1) == ''
        assert not hits, hits
        assert field.set_text_contents(base + '/read')
        if len(sys.argv) > 2:
            time.sleep(.4)
            subprocess.run(['grim', sys.argv[2]], check=True)
        assert find(go).do_action(0)
        for _ in range(50):
            if hits:
                break
            time.sleep(.1)
        assert hits == ['/read'], hits
        print('PASS clear, Escape, submit and HTTP path')
    finally:
        proc.terminate()
        proc.wait(timeout=6)
        server.shutdown()
