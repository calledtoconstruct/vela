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

root=Path.home()/'.local/share/vela-rs';root.mkdir(parents=True,exist_ok=True)
from PIL import Image,ImageChops
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import io,threading
buf=io.BytesIO();Image.new('RGB',(32,32),(25,239,132)).save(buf,'PNG')
seen=[]
class Site(BaseHTTPRequestHandler):
    def do_GET(self):
        seen.append(self.path);icon=self.path=='/site.png'
        self.send_response(200);self.send_header('Content-type','image/png' if icon else 'text/html');self.end_headers()
        self.wfile.write(buf.getvalue() if icon else b'<title>Test</title><link rel="icon" href="/site.png">')
server=ThreadingHTTPServer(('127.0.0.1',0),Site)
threading.Thread(target=server.serve_forever,daemon=True).start()
url=f'http://127.0.0.1:{server.server_port}/'
(root/'marks').write_text(json.dumps([url,'https://docs.rs/','https://github.com/']))
pointer=subprocess.Popen(['target/favtest/pointer'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
def capture(name,x):
    print(x,file=pointer.stdin,flush=True);assert pointer.stdout.readline().strip()=='moved';time.sleep(.35)
    out=sys.argv[2]+name+'.png';subprocess.run(['grim',out],check=True)
    im=Image.open(out).convert('RGB').crop((0,48,540,81));im.save(out);return im
for phase in ('live','restart'):
    seen.clear();proc=subprocess.Popen([sys.argv[1]]+([url] if phase=='live' else []),env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    try:
        time.sleep(2);wait('All bookmarks')
        idle=capture(phase,650)
        assert sum(p==(25,239,132) for p in idle.get_flattened_data())>=120,(phase,seen)
        if phase=='restart':assert not any(p in ['/', '/site.png'] for p in seen),seen
        hover=capture(phase+'-hover',90);away=capture(phase+'-away',650)
        box=ImageChops.difference(idle,hover).getbbox();assert box and box[0]>=40 and box[2]<210,box
        assert not ImageChops.difference(idle,away).getbbox()
        print('PASS',phase,box,seen)
        subprocess.run(['swaymsg',f'[pid={proc.pid}]','kill'],check=True);assert proc.wait(timeout=8)==0
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=5)
server.shutdown()
pointer.stdin.close();pointer.wait(timeout=3)