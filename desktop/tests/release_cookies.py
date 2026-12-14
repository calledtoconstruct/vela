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
    for _ in range(210 if name.startswith("Clearing not confirmed") else 45):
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
import queue,threading
samples=queue.Queue()
class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*a):pass
    def do_GET(self):
        data=b'';self.send_response(200);self.send_header('Cache-Control','no-store')
        if self.path in ('/seed','/read'):
            if self.path=='/seed':
                self.send_header('Set-Cookie','fixture=rootToken; HttpOnly; Path=/; Max-Age=3600')
                self.send_header('Set-Cookie','fixture=pathToken; Path=/scope; Max-Age=3600')
            self.send_header('Content-Type','text/html');data=b"""<title>Cookies</title><script>
            if(location.pathname==='/seed')localStorage.note='retained';
            setInterval(()=>fetch('/scope/'+localStorage.note),200)
            </script>"""
        elif self.path.startswith('/scope/'):
            c=self.headers.get('Cookie','');samples.put((self.headers['Host'].split(':')[0],self.path,'fixture=rootToken' in c,'fixture=pathToken' in c))
        self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
def probe(host,root,path):
    end=time.monotonic()+6;last=None
    while not samples.empty():samples.get_nowait()
    while time.monotonic()<end:
        last=samples.get(timeout=4)
        if last==(host,'/scope/retained',root,path):print('PASS cookies',last,flush=True);return
    raise AssertionError((last,host,root,path))
def dialog():
    subprocess.run(['wtype','-s','200','-M','ctrl','-M','alt','-k','y','-m','alt','-m','ctrl'],check=True)
    wait('Clear site storage');wait('Manage cookies',True);wait('Site cookies')
def launch(host,route):return subprocess.Popen([sys.argv[1],f'http://{host}:{srv.server_port}/{route}'],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def close():
    subprocess.run(['swaymsg',f'[pid={proc.pid}]','kill'],check=True);assert proc.wait(timeout=8)==0
with ThreadingHTTPServer(('127.0.0.1',0),Fixture) as srv:
    threading.Thread(target=srv.serve_forever,daemon=True).start()
    if len(sys.argv)>3:subprocess.run(['swaymsg','output HEADLESS-1 mode 420x800'],check=True)
    a,b='127.0.0.1','localhost';proc=launch(b,'seed')
    try:
        probe(b,True,True);close();proc=launch(a,'seed');probe(a,True,True)
        dialog();wait('fixture · / · HttpOnly',True);wait('fixture · /scope');wait('Cancel',True);probe(a,True,True)
        dialog();wait('fixture · / · HttpOnly',True)
        if len(sys.argv)>2:subprocess.run(['grim',sys.argv[2]],check=True)
        wait('Remove selected',True);wait('Removed 1 cookie');wait('Done',True);probe(a,False,True)
        close()
        proc=launch(a,'read');probe(a,False,True)
        dialog();wait('fixture · /scope',True);wait('Remove selected',True);wait('Removed 1 cookie');wait('Done',True);probe(a,False,False)
        dialog();wait('No cookies found for this host.');wait('Cancel',True)
        close();proc=launch(b,'read');probe(b,True,True)
        dialog();wait('fixture · /scope',True);wait('Remove selected',True);wait('Removed 1 cookie');wait('Done',True);probe(b,True,False)
        close();proc=launch(b,'seed');probe(b,True,True)
        dialog();wait('fixture · /scope',True);wait('fixture · / · HttpOnly',True);wait('Remove selected',True);wait('Removed 2 cookies');wait('Done',True);probe(b,False,False)
        close();proc=launch(b,'read');probe(b,False,False)
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=6)
        srv.shutdown()
