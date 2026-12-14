from display_guard import require_isolated_display
require_isolated_display()
import gi,os,sys,subprocess,json,time
from pathlib import Path
gi.require_version('Atspi','2.0')
from gi.repository import Atspi as A

def walk(node):
    yield node
    for i in range(node.get_child_count()):
        yield from walk(node.get_child_at_index(i))

def wait(name,click=False):
    for _ in range(45):
        nodes=[]
        desktop=A.get_desktop(0)
        for i in range(desktop.get_child_count()):
            app=desktop.get_child_at_index(i)
            if app.get_process_id()!=proc.pid:continue
            for node in walk(app):
                label=(node.get_name() or '').replace('&','')
                role=node.get_role_name()
                if not node.get_state_set().contains(A.StateType.SHOWING):continue
                if label:nodes.append((role,label[:65]))
                if label!=name or (not click and role!="page tab"):continue
                if click:
                    if role not in ('button','push button','menu item','check menu item') or not node.get_state_set().contains(A.StateType.ENABLED):continue
                    assert node.do_action(0);time.sleep(.35)
                print('PASS',name,flush=True);return
        time.sleep(.12)
    raise AssertionError((name,nodes[-20:]))

from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import threading
class Article(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Type','text/html')
        self.end_headers()
        self.wfile.write(b'<title>Reading</title>')
with ThreadingHTTPServer(('127.0.0.1',0),Article) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    proc=subprocess.Popen([sys.argv[1],f'http://127.0.0.1:{server.server_port}/read'],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    def ctrl(key):
        subprocess.run(['wtype','-s','180','-M','ctrl','-s','80','-k',key,'-s','80','-m','ctrl'],check=True)
    try:
        time.sleep(1.2);ctrl('t');wait('Reading');ctrl('1');ctrl('m');wait('Muted: Reading');ctrl('2');wait('New tab');wait('Muted: Reading')
        if '--capture' in sys.argv:
            time.sleep(.4);subprocess.run(['grim','-o','HEADLESS-1','../port/audio-tabs.png'],check=True)
        ctrl('1');wait('Muted: Reading');ctrl('m');wait('Reading')
    finally:
        proc.terminate();proc.wait(timeout=6);server.shutdown()