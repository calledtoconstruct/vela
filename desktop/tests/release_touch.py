from display_guard import require_isolated_display
require_isolated_display()
import gi,os,sys,subprocess,json,time,threading
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
gi.require_version('Atspi','2.0')
from gi.repository import Atspi as A

def walk(node):
    yield node
    for i in range(node.get_child_count()):
        yield from walk(node.get_child_at_index(i))

def nodes():
    found=[]
    desktop=A.get_desktop(0)
    for i in range(desktop.get_child_count()):
        app=desktop.get_child_at_index(i)
        if app.get_process_id()!=proc.pid:continue
        for node in walk(app):
            if not node.get_state_set().contains(A.StateType.SHOWING):continue
            label=(node.get_name() or '').replace('&','')
            if label:found.append((node.get_role_name(),label,node))
    return found

def find(name):
    return [node for role,label,node in nodes() if label==name]

def wait(name,click=False):
    for _ in range(45):
        for node in find(name):
            if click:
                if node.get_role_name() not in ('button','push button','menu item','check menu item','check box') or not node.get_state_set().contains(A.StateType.ENABLED):continue
                assert node.do_action(0);time.sleep(.35)
            print('PASS',name,flush=True);return node
        time.sleep(.12)
    raise AssertionError((name,[(r,l[:65]) for r,l,_ in nodes()][-20:]))

def box(node):
    try:r=node.get_extents(A.CoordType.SCREEN)
    except (AttributeError,TypeError):r=node.get_component().get_extents(A.CoordType.SCREEN)
    return r.x,r.y,r.width,r.height

def window_rect():
    tree=json.loads(subprocess.check_output(['swaymsg','-t','get_tree','-r']))
    def scan(n):
        if n.get('pid')==proc.pid and n.get('rect'):return n['rect']
        for key in ('nodes','floating_nodes'):
            for child in n.get(key,[]):
                r=scan(child)
                if r:return r
    return scan(tree)

def mode(w,h):
    subprocess.run(['swaymsg',f'output HEADLESS-1 mode {w}x{h}'],check=True)
    time.sleep(.8)

def geometry(w,h,collapsed):
    mode(w,h)
    rect=window_rect()
    if len(sys.argv)>2:
        subprocess.run(['grim',sys.argv[2]+f'touch-{w}x{h}.png'],check=True)
    assert rect,'no window rect'
    bottom=rect['y']+rect['height']
    names=['Back','Reload','New tab','Menu']
    if not collapsed:names.append('Forward')
    lowest=0
    for name in names:
        x,y,bw,bh=box(wait(name))
        assert bw>=44 and bh>=44,(name,w,h,bw,bh)
        lowest=max(lowest,y+bh)
    if collapsed:assert not find('Forward'),('Forward should be hidden at',w,h)
    x,y,bw,bh=box(wait('Address bar'))
    assert bh>=44 and bw>=min(w-16,240),('Address bar',w,h,bw,bh)
    lowest=max(lowest,y+bh)
    assert lowest>rect['y']+rect['height']//2,('toolbar must sit in lower half',w,h,rect)
    assert bottom-lowest<=14,('toolbar must be docked at the bottom',w,h,rect,lowest)
    print('PASS geometry',f'{w}x{h}','collapsed' if collapsed else 'full',flush=True)

class Site(BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def do_GET(self):
        page=b'<title>Touch A</title>first' if self.path=='/a' else b'<title>Touch B</title>second'
        self.send_response(200);self.send_header('Cache-Control','no-store');self.send_header('Content-Type','text/html');self.end_headers()
        self.wfile.write(page)

def type_url(url):
    subprocess.run(['wtype','-s','300','-M','ctrl','-k','l','-m','ctrl',
                    '-s','300',url,'-s','200','-k','Return','-s','150'],check=True)

proc=subprocess.Popen([sys.argv[1]],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
try:
    wait('Address bar')
    rect=window_rect()
    x,y,bw,bh=box(wait('Menu'))
    assert y-rect['y']<100,('toolbar should stay on top by default',rect,x,y)
    assert bh<=32,('default targets stay small',bw,bh)
    print('PASS desktop default preserved',flush=True)
finally:proc.terminate();proc.wait(timeout=6)

with ThreadingHTTPServer(('127.0.0.1',0),Site) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    root=f'http://127.0.0.1:{server.server_port}'
    proc=subprocess.Popen([sys.argv[1]],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1',VELA_OMARCHY_A='1'))
    try:
        wait('Address bar')
        geometry(390,844,True)
        geometry(320,568,True)
        geometry(844,390,False)
        geometry(390,844,True)
        type_url(root+'/a');wait('Touch A')
        type_url(root+'/b');wait('Touch B')
        wait('Back',True);wait('Touch A')
        print('PASS navigation',flush=True)
        geometry(390,500,True)
        geometry(390,844,True)
        print('PASS keyboard resize',flush=True)
        before=len(find('New tab'))
        wait('New tab',True)
        for _ in range(45):
            if len(find('New tab'))>before:break
            time.sleep(.12)
        else:raise AssertionError('New tab button opened no tab')
        print('PASS new tab button',flush=True)
    finally:proc.terminate();proc.wait(timeout=6)
    server.shutdown()
