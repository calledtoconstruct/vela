from display_guard import require_isolated_display
require_isolated_display()
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import subprocess,sys,threading,time,queue

samples=queue.Queue()
class Article(BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def do_GET(self):
        if self.path.startswith('/ratio/'):
            samples.put(float(self.path.split('/')[-1]))
            self.send_response(204);self.end_headers();return
        self.send_response(200);self.send_header('Cache-Control','no-store');self.send_header('Content-Type','text/html');self.end_headers()
        self.wfile.write(b'<title>Article</title><script>setInterval(()=>fetch("/ratio/"+devicePixelRatio),120)</script>')

def check(url,initial,key=None,expected=None,private=False):
    proc=subprocess.Popen([sys.argv[1]]+(['--private'] if private else [])+[url],stderr=subprocess.DEVNULL)
    def observed(value):
        time.sleep(.65)
        while not samples.empty():samples.get_nowait()
        readings=[samples.get(timeout=5) for _ in range(3)]
        assert all(abs(n-value)<.015 for n in readings),(url,private,value,readings)
    try:
        samples.get(timeout=8);observed(initial)
        if key:
            subprocess.run(['wtype','-M','ctrl','-s','90','-k',key,'-s','80','-m','ctrl'],check=True)
            observed(expected)
        print('PASS',url,private,initial,key,expected,flush=True)
    finally:
        proc.terminate();proc.wait(timeout=6)

with ThreadingHTTPServer(('127.0.0.1',0),Article) as a, ThreadingHTTPServer(('127.0.0.1',0),Article) as b:
    for server in (a,b):threading.Thread(target=server.serve_forever,daemon=True).start()
    root=f'http://127.0.0.1:{a.server_port}'
    check(root+'/first',1,'equal',1.1)
    check(root+'/second',1.1)
    check(f'http://127.0.0.1:{b.server_port}/other',1)
    check(root+'/private',1,'minus',.9,True)
    check(root+'/private-again',1,private=True)
    check(root+'/reset',1.1,'0',1)
    check(root+'/after',1)
    a.shutdown();b.shutdown()
