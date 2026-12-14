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
                    if role not in ('button','push button') or not node.get_state_set().contains(A.StateType.ENABLED):continue
                    assert node.do_action(0);time.sleep(.35)
                print('PASS',name,flush=True);return
        time.sleep(.12)
    raise AssertionError((name,nodes[-20:]))

import threading,tempfile,statistics,signal
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
class Server(ThreadingHTTPServer):
    request_queue_size=32
class Page(BaseHTTPRequestHandler):
    def log_message(self,format,*args):pass
    def do_GET(self):
        if self.path.startswith('/tab/'):
            with mutex:seen.add(self.path)
        self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers()
        self.wfile.write(b'<title>Local article</title>'+b'<p>Local article paragraph with text.</p>'*600)

def memory(pid):
    total=0;pending=[pid];visited=set()
    while pending:
        child=pending.pop()
        if child in visited:continue
        visited.add(child);root=Path('/proc')/str(child)
        try:
            for f in (root/'task').glob('*/children'):pending.extend(map(int,f.read_text().split()))
            total+=next(int(line.split()[1]) for line in (root/'smaps_rollup').read_text().splitlines() if line.startswith('Pss:'))
        except (FileNotFoundError,ProcessLookupError):continue
    return round(total/1024,1)
mutex=threading.Lock();data={}
with Server(('127.0.0.1',0),Page) as http:
    threading.Thread(target=http.serve_forever,daemon=True).start()
    for i in range(3):
        for app in (sys.argv[1:] if i%2==0 else sys.argv[1:][::-1]):
            with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as home:
                seen=set();folder=Path(home)/'data/Vela';folder.mkdir(parents=True)
                pages=[dict(url=f'http://127.0.0.1:{http.server_port}/tab/{j}') for j in range(12)]
                (folder/'last-session.json').write_text(json.dumps(dict(clean=False,active=5,pages=pages)))
                proc=subprocess.Popen([app],env=dict(os.environ,HOME=home,XDG_DATA_HOME=home+'/data',XDG_CONFIG_HOME=home+'/config',XDG_CACHE_HOME=home+'/cache',QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'),start_new_session=True,stderr=subprocess.DEVNULL)
                try:
                    time.sleep(.8);wait('Restore tabs',True);time.sleep(4)
                    assert proc.poll() is None and '/tab/5' in seen
                    sample=memory(proc.pid);assert sample>0
                    print('Trial',app,len(seen),sample,flush=True);data.setdefault(app,[]).append([len(seen),sample])
                finally:
                    if proc.poll() is None:proc.terminate();proc.wait(timeout=6)
    http.shutdown()
print('Median PSS MiB:',{app:statistics.median(v for _,v in values) for app,values in data.items()});Path('../port/restore-results.json').write_text(json.dumps(data))
