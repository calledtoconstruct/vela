from display_guard import require_isolated_display
require_isolated_display()
import subprocess,sys,time,threading,queue,json
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
changes=queue.Queue()
class Article(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith('/signal/'):
            changes.put(self.path.split('/')[-1]);self.send_response(204);self.end_headers();return
        self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers()
        self.wfile.write(b"""<!doctype html><title>Player</title><style>body{background:#234;color:white}#player{background:#14273b;color:white}</style><button autofocus>Play</button><video id=player muted autoplay playsinline></video>
        <script>
        const report=s=>fetch('/signal/'+s);
        document.onfullscreenchange=()=>report(document.fullscreenElement?'enter':'leave');
        document.onkeydown=e=>{if(e.key==='f')document.querySelector('#player').requestFullscreen().catch(()=>report('rejected'));if(e.key==='x')document.exitFullscreen()};
        window.onload=async()=>{
          const canvas=document.createElement('canvas');canvas.width=320;canvas.height=180;
          const ctx=canvas.getContext('2d');let frame=0;
          setInterval(()=>{ctx.fillStyle='#14273b';ctx.fillRect(0,0,320,180);ctx.fillStyle='white';ctx.fillText('Local video '+frame++,100,90)},80);
          const v=document.querySelector('video');v.srcObject=canvas.captureStream(12);await v.play();
          try {await v.requestFullscreen();report('unexpected')} catch {await report('no-gesture-denied')}
          if(v.videoWidth===320&&!v.paused) report('ready');
        };</script>""")
def key(k,mod=None):
    subprocess.run(['wtype','-s','120']+(['-M',mod,'-s','60'] if mod else [])+['-k',k,'-s','60']+(['-m',mod] if mod else []),check=True)
def state(expected):
    def walk(n):
        yield n
        for child in n.get('nodes',[])+n.get('floating_nodes',[]):yield from walk(child)
    for _ in range(25):
        tree=json.loads(subprocess.check_output(['swaymsg','-t','get_tree','-r']))
        nodes=[n for n in walk(tree) if n.get('pid')==proc.pid]
        if nodes and bool(nodes[0]['fullscreen_mode'])==expected:return
        time.sleep(.1)
    raise AssertionError(('fullscreen',expected))
def expect(value):
    observed=changes.get(timeout=6);assert observed==value,(observed,value)
with ThreadingHTTPServer(('127.0.0.1',0),Article) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    proc=subprocess.Popen([sys.argv[1],f'http://127.0.0.1:{server.server_port}/read'])
    try:
        expect('no-gesture-denied');expect('ready');print('PASS playing video, automatic entry denied');state(False);time.sleep(.4);key('f');expect('enter');state(True)
        if '--capture' in sys.argv:
            time.sleep(.4);subprocess.run(['grim','-o','HEADLESS-1','../port/fullscreen.png'],check=True)
        key('Escape');expect('leave');state(False);print('PASS Escape restores window')
        key('F11');state(True);key('f');expect('enter');key('x');expect('leave');time.sleep(.4);state(True);key('F11');state(False);print('PASS player exit preserves F11')
        key('f');expect('enter');state(True);key('t','ctrl');state(False);time.sleep(.4);key('w','ctrl');expect('leave');state(False);print('PASS tab change exits player')
    finally:
        proc.terminate();proc.wait(timeout=6);server.shutdown()