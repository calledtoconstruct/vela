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
    for _ in range(350 if name=="Analysis ready" else 45):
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
                print('PASS',name,flush=True);return node
        time.sleep(.12)
    raise AssertionError((name,nodes[-20:]))

from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import threading
class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200);self.send_header('Content-type','text/html');self.end_headers()
        self.wfile.write(b"""<title>Demo article</title><p>The ferry to Porto leaves at noon.</p>
        <p hidden>SECRET</p><p contenteditable>SECRET</p><form><p>SECRET</p></form>
        <p><input value=SECRET type=password></p><p id=more></p>
        <script>document.onkeydown=e=>{if(e.key=='j')more.textContent='Tickets cost 12 euros.'}</script>""")
server=ThreadingHTTPServer(('127.0.0.1',0),Page)
threading.Thread(target=server.serve_forever,daemon=True).start()
proc=subprocess.Popen([sys.argv[1],f'http://127.0.0.1:{server.server_port}/'],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def keys(*args):subprocess.run(['wtype','-s','100',*args],check=True);time.sleep(.4)
def panel():keys('-M','ctrl','-M','alt','-k','a','-m','alt','-m','ctrl')
def labels():return [n.get_name() for app in walkapps() for n in walk(app) if n.get_state_set().contains(A.StateType.SHOWING)]
def walkapps():
    d=A.get_desktop(0)
    for i in range(d.get_child_count()):
        app=d.get_child_at_index(i)
        if app.get_process_id()==proc.pid:yield app
try:
    time.sleep(2);wait('Demo article');panel();wait('Analyze locally')
    wait('Preview ready')
    assert A.Text.get_text(wait('Text preview'),0,-1).strip()=='The ferry to Porto leaves at noon.'
    wait('Analyze locally',True);wait('Analysis ready')
    print([x for x in labels() if x and 'Porto' in x]);subprocess.run(['grim',sys.argv[2]],check=True)
    wait('Stop sharing',True);assert 'Analyze locally' not in labels()
    keys('-M','ctrl','-M','alt','-k','r','-m','alt','-m','ctrl')
    addr=wait('Independent address');assert addr.set_text_contents('https://example.org/')
    wait('Read separately',True);keys('-M','ctrl','-k','l','-m','ctrl','human-')
    wait('Reader finished');keys('typing');assert A.Text.get_text(wait('Address bar'),0,-1)=='human-typing'
    wait('Demo article');print('PASS independent reader kept focus and tab');wait('Stop reader',True);keys('-k','Escape')
    panel();wait('Analyze locally');keys('-M','ctrl','-k','t','-m','ctrl');assert 'Analyze locally' not in labels();print('PASS tab change stops sharing')
finally:
    proc.terminate();proc.wait(timeout=6);server.shutdown()