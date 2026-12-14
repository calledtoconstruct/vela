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
import queue,threading
samples=queue.Queue();hits=[];request=threading.Event()
class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*a):pass
    def do_GET(self):
        data=b'';self.send_response(200)
        if self.path=='/asset':
            hits.append(1);data=str(len(hits)).encode();self.send_header('Cache-Control','public, max-age=3600')
        else:
            self.send_header('Cache-Control','no-store')
            if self.path=='/read':
                if not self.server.seeded:self.send_header('Set-Cookie','fixture=one; HttpOnly; Max-Age=3600; Path=/');self.server.seeded=True
                self.send_header('Content-Type','text/html');data=b"""<title>Storage test</title><script>
                if(location.hash==='#seed'){localStorage.note='kept';document.cookie='other=yes; path=/; max-age=3600'}
                async function sample(){const n=await (await fetch('/asset')).text();await fetch('/check/'+n+'/'+localStorage.note)}
                window.onload=sample;setInterval(async()=>{if(await (await fetch('/poll')).text()==='run')sample()},220);
                </script>"""
            elif self.path=='/poll' and request.is_set():
                request.clear();data=b'run'
            elif self.path.startswith('/check/'):
                c=self.headers.get('Cookie','');samples.put((self.path,'fixture=one' in c,'other=yes' in c))
        self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
def open_dialog():
    subprocess.run(['wtype','-s','200','-M','ctrl','-M','shift','-s','90','-k','Delete','-m','shift','-m','ctrl'],check=True)
    wait('Clear browsing data')
def probe(n,cookies):
    request.set()
    result=samples.get(timeout=5);assert result==(f'/check/{n}/kept',cookies,cookies),result
    print('PASS network sample',result)
with ThreadingHTTPServer(('127.0.0.1',0),Fixture) as srv:
    srv.seeded=False
    threading.Thread(target=srv.serve_forever,daemon=True).start()
    url=f'http://127.0.0.1:{srv.server_port}/read';history=Path.home()/'.local/share/vela-rs/history'
    def start(seed=False):
        return subprocess.Popen([sys.argv[1],url+('#seed' if seed else '')],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    def restart(n):
        global proc
        subprocess.run(['swaymsg',f'[pid={proc.pid}]','kill'],check=True);assert proc.wait(timeout=8)==0
        proc=start();sample=samples.get(timeout=15);assert sample==(f'/check/{n}/kept',True,True),sample;print('PASS restart',sample)
    proc=start(True)
    try:
        assert samples.get(timeout=10)==('/check/1/kept',True,True);probe(1,True)
        open_dialog();wait('Cookies',True);wait('Cancel',True);probe(1,True)
        restart(1)
        open_dialog();wait('Cached images and files',True);wait('Clear selected',True);wait('Cache clearing scheduled');wait('Done',True);probe(1,True)
        restart(2);probe(2,True);restart(2)
        open_dialog();wait('Cookies',True);wait('Clear selected',True);wait('Done',True);probe(2,False)
        assert url in json.loads(history.read_text());print('PASS history preserved')
        open_dialog();wait('Browsing history',True);wait('Clear selected',True);wait('Done',True);probe(2,False)
        assert json.loads(history.read_text())==[];print('PASS history cleared separately')
    finally:
        proc.terminate();proc.wait(timeout=6);srv.shutdown()