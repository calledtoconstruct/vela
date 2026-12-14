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
import threading,socket
seen=[]
class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*a):pass
    def do_POST(self):
        seen.append((self.path,self.headers.get('Sec-GPC')));self.send_response(204);self.end_headers()
    def do_GET(self):
        seen.append((self.path,self.headers.get('Sec-GPC')));self.send_response(200);self.send_header('Cache-Control','no-store');self.send_header('Content-Type','text/html');self.end_headers()
        if self.path=='/read':self.wfile.write(f"""<title>Network test</title><script src='/ads/cbr.js'></script><script>
        navigator.sendBeacon('http://127.0.0.3:{other.server_port}/cross','test');navigator.sendBeacon('/own','test');fetch('/gpc/'+String(navigator.globalPrivacyControl));
        </script>""".encode())
def start(url):return subprocess.Popen([sys.argv[1],url],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def stop():
    if proc.poll() is None:proc.terminate();proc.wait(timeout=6)
def keys(*args):subprocess.run(['wtype','-s','200',*args],check=True)
def panel():keys('-M','ctrl','-M','alt','-k','d','-m','alt','-m','ctrl');wait('Network privacy')
def loaded():
    for _ in range(90):
        if any(path.startswith('/gpc/') for path,_ in seen):break
        time.sleep(.1)
    time.sleep(.6);print(seen,flush=True);assert any(path=='/own' for path,_ in seen)
with ThreadingHTTPServer(('127.0.0.2',0),Fixture) as srv,ThreadingHTTPServer(('127.0.0.3',0),Fixture) as other,socket.socket() as tls:
    for http in (srv,other):threading.Thread(target=http.serve_forever,daemon=True).start()
    tls.bind(('127.0.0.1',0));tls.listen();tls.settimeout(12)
    url=f'http://127.0.0.2:{srv.server_port}/read';proc=start(url)
    try:
        loaded();assert ('/read',None) in seen
        keys('-M','ctrl','-M','alt','-k','i','-m','alt','-m','ctrl');seen.clear();wait('Pause on this site',True);loaded()
        assert ('/ads/cbr.js',None) in seen and ('/cross',None) in seen;print('PASS unblocked controls on pause')
        panel();wait('Send Global Privacy Control',True);wait('Save',True);stop();seen.clear();proc=start(url);loaded()
        assert ('/read','1') in seen and ('/gpc/true','1') in seen and not any(p in ('/ads/cbr.js','/cross') for p,_ in seen);print('PASS GPC header and DOM; blocked ad and cross-host beacon; retained same-origin beacon')
        panel();wait('Use DNS over HTTPS',True);wait('Quad9',True);wait('Cloudflare',True)
        keys('-M','ctrl','-k','a','-m','ctrl','http://127.0.0.1/bad');wait('Save',True);wait('Enter a valid HTTPS resolver URL.')
        keys('-M','ctrl','-k','a','-m','ctrl',f'https://127.0.0.1:{tls.getsockname()[1]}/dns-query')
        if len(sys.argv)>2:time.sleep(.4);subprocess.run(['grim',sys.argv[2]],check=True)
        wait('Save',True);stop()
        # Do not mistake a queued connection from the first process for restart traffic.
        tls.setblocking(False)
        while True:
            try:
                stale, _ = tls.accept()
            except BlockingIOError:
                break
            stale.close()
        tls.settimeout(12)
        proc=start('http://vela-dns-fixture.test/read')
        client,_=tls.accept();client.settimeout(5)
        with client:
            header = client.recv(6, socket.MSG_WAITALL)
            assert header[:2] == bytes([22, 3]) and header[5:6] == b'\x01', header
        print('PASS TLS ClientHello at selected loopback DNS endpoint after restart')
    finally:stop();srv.shutdown();other.shutdown()