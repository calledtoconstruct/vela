from display_guard import require_isolated_display
require_isolated_display()
import subprocess, sys, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ready = threading.Event()
class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/verified':
            ready.set()
        self.send_response(200)
        self.send_header('Content-Type', 'text/html')
        self.end_headers()
        self.wfile.write(b"""<!doctype html><article>Keep this</article><aside class="ad-slot">Advert</aside>
        <script>const timer=setInterval(()=>{
          if(document.querySelector('article').offsetHeight && !document.querySelector('aside').offsetHeight){
            clearInterval(timer);
            const late=document.createElement('section');late.textContent='Late';
            late.className='ad-slot--inline';document.body.append(late);
            const reused=document.createElement('section');reused.textContent='Story';document.body.append(reused);
            if(!reused.offsetHeight)return;
            reused.id='ad_slot';
            setTimeout(()=>{
              if(late.offsetHeight||reused.offsetHeight){fetch('/missed');return;}
              reused.id='story';late.className='article-note';
              if(reused.offsetHeight&&late.offsetHeight&&document.querySelector('article').offsetHeight)fetch('/verified');
            },500);
          }
        },100)</script>""")

with ThreadingHTTPServer(('127.0.0.2',0),Fixture) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    proc=subprocess.Popen([sys.argv[1],f'http://127.0.0.2:{server.server_port}/article'])
    try:
        assert ready.wait(12) and proc.poll() is None
        print('PASS release: static + late ads hidden; reused content visible')
    finally:
        proc.terminate()
        proc.wait(timeout=5)
        server.shutdown()