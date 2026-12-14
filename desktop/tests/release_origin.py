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
        if self.path=='/read':
            self.send_header('Content-Type','text/html');data=b"""<title>Origin test</title><script>
            (async()=>{
            if(location.hash.startsWith('#seed')){
              for(const name of ['','orders','notes'])await new Promise((resolve,reject)=>{
                const req=indexedDB.open(name,1);req.onupgradeneeded=()=>req.result.createObjectStore('records').put('data',1);
                req.onsuccess=()=>{
                  if(name==='orders'){
                    window.held=req.result;held.onversionchange=()=>{if(location.hash!=='#seedhold')setTimeout(()=>held.close(),2500)};
                  }else req.result.close();resolve()
                };req.onerror=reject;
              });
              for(const key of ['offline','assets']){
                const cache=await caches.open(key);await cache.put('/saved',new Response('offline'));
              }
              for(const scope of ['/','/two/'])await navigator.serviceWorker.register('/worker.js',{scope});
              localStorage.note='L';sessionStorage.note='S';document.cookie='fixture=yes; path=/; max-age=3600';
            }
            Storage.prototype.clear=()=>{throw Error('page script')};
            IDBFactory.prototype.deleteDatabase=()=>{throw Error('page script')};
            CacheStorage.prototype.delete=()=>{throw Error('page script')};
            ServiceWorkerRegistration.prototype.unregister=()=>{throw Error('page script')};
            setInterval(async()=>{
              const cached=await caches.match('/saved');
              const offline=(await caches.keys()).length+((cached && await cached.text()==='offline')?'Y':'N');
              const workers=(await navigator.serviceWorker.getRegistrations()).length;
              await fetch('/check/'+(localStorage.note||'-')+(sessionStorage.note||'-')+(await indexedDB.databases()).length+offline+workers);
            },200);
            })()
            </script>"""
        elif self.path=='/worker.js':
            self.send_header('Content-Type','application/javascript');data=b'self.addEventListener("install",()=>self.skipWaiting());'
        elif self.path.startswith('/check/'):
            samples.put((self.server.server_port,self.path[7:],'fixture=yes' in self.headers.get('Cookie','')))
        self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
def keys(*args):subprocess.run(['wtype','-s','180',*args],check=True)
def probe(server,state):
    end=time.monotonic()+5;last=None
    while not samples.empty():samples.get_nowait()
    while time.monotonic()<end:
        last=samples.get(timeout=3)
        if last==(server.server_port,state,True):print('PASS origin',last,flush=True);return
    raise AssertionError((last,state))
def dialog():
    keys('-M','ctrl','-M','alt','-k','y','-m','alt','-m','ctrl');wait('Clear site storage')
def apply(name):
    dialog();wait(name,True);wait('Clear selected',True);wait('Storage cleared');wait('Done',True)
def url(server):return f'http://127.0.0.1:{server.server_port}/read'
def launch(u):return subprocess.Popen([sys.argv[1],u],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def close():
    subprocess.run(['swaymsg',f'[pid={proc.pid}]','kill'],check=True);assert proc.wait(timeout=8)==0
with ThreadingHTTPServer(('127.0.0.1',0),Fixture) as a,ThreadingHTTPServer(('127.0.0.1',0),Fixture) as b:
    for srv in (a,b):threading.Thread(target=srv.serve_forever,daemon=True).start()
    if len(sys.argv)>3:subprocess.run(['swaymsg','output HEADLESS-1 mode 420x800'],check=True)
    proc=launch(url(b)+'#seed')
    try:
        probe(b,'LS32Y2');close();proc=launch(url(a)+'#seed');probe(a,'LS32Y2')
        if len(sys.argv)>2:
            subprocess.run(['swaymsg','seat seat0 cursor set 1258 25; seat seat0 cursor press button1; seat seat0 cursor release button1'],check=True);time.sleep(.6);subprocess.run(['grim',sys.argv[2]+'.menu.png'],check=True);keys('-k','Escape')
        dialog();wait(url(a)[:-5]);wait('Local storage',True)
        if len(sys.argv)>2:
            time.sleep(.4);subprocess.run(['grim',sys.argv[2]],check=True)
        wait('Cancel',True);probe(a,'LS32Y2')
        dialog();wait('Offline files (Cache Storage)',True);wait('Service workers',True);wait('Cancel',True);probe(a,'LS32Y2')
        apply('Offline files (Cache Storage)');probe(a,'LS30N2')
        apply('Service workers');probe(a,'LS30N0')
        dialog();wait('IndexedDB',True);wait('Cancel',True);probe(a,'LS30N0')
        dialog();wait('IndexedDB',True);wait('Clear selected',True);wait('Waiting for open databases…')
        if len(sys.argv)>2:subprocess.run(['grim',sys.argv[2]+'.busy.png'],check=True)
        wait('Storage cleared');wait('Done',True);probe(a,'LS00N0')
        apply('Local storage');probe(a,'-S00N0');apply('Session storage (this tab)');probe(a,'--00N0')
        close();proc=launch(url(a));probe(a,'--00N0');close();proc=launch(url(b));probe(b,'L-32Y2');print('PASS second origin retained after restart')
        dialog();wait('Service workers',True);wait('Clear selected',True);wait('Storage cleared');wait('Service workers unregistered. Reload open tabs to stop using them.');wait('Done',True);probe(b,'L-32Y0')
        close();proc=launch(url(b));probe(b,'L-32Y0')
        dialog();wait('Offline files (Cache Storage)',True);wait('IndexedDB',True);wait('Service workers',True);wait('Clear selected',True);wait('Storage cleared');wait('Done',True);probe(b,'L-00N0')
        if len(sys.argv)>3:
            close();proc=launch(url(a)+'#seedhold');probe(a,'LS32Y2');dialog();wait('IndexedDB',True);wait('Clear selected',True);wait('Waiting for open databases…')
            wait('Clearing not confirmed. Close tabs using this site. Pending deletions may finish later.');wait('Close',True)
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=6)
        a.shutdown();b.shutdown()