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
                if label!=name:continue
                if click:
                    if role not in ('button','push button','menu item','check menu item','check box') or not node.get_state_set().contains(A.StateType.ENABLED):continue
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
        self.wfile.write(b'<title>Reading</title><p>Harbor harbor harbor</p>')
with ThreadingHTTPServer(('127.0.0.1',0),Article) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    proc=subprocess.Popen([sys.argv[1],f'http://127.0.0.1:{server.server_port}/read'],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    def key(k,mod=None):
        args=['wtype','-s','90']
        if mod:args+=['-M',mod,'-s','50']
        args+=['-k',k,'-s','50']
        if mod:args+=['-m',mod]
        subprocess.run(args,check=True)
    def type_text(text):subprocess.run(['wtype','-s','80',text],check=True)
    try:
        wait('Reading');time.sleep(.4);key('f','ctrl');wait('Find in page');type_text('harbor');wait('1 of 3')
        key('Return');wait('2 of 3');key('Return','shift');wait('1 of 3');key('F3','shift');wait('3 of 3')
        key('F3');wait('1 of 3');wait('Match case',True);wait('1 of 2');wait('Next match',True);wait('2 of 2')
        if '--capture' in sys.argv:
            for width in (1120,420):
                subprocess.run(['swaymsg','output','HEADLESS-1','mode',f'{width}x760'],check=True)
                time.sleep(.45)
                subprocess.run(['grim','-o','HEADLESS-1',f'../port/find-{width}.png'],check=True)
        key('f','ctrl');type_text('missing');wait('No matches');key('Escape');key('f','ctrl');wait('Find in page');type_text('Harbor');wait('1 of 1');wait('Close find bar',True)
    finally:
        proc.terminate();proc.wait(timeout=6);server.shutdown()