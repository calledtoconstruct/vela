from display_guard import require_isolated_display
require_isolated_display()
import os,subprocess,tempfile,time,threading,json
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
class Page(BaseHTTPRequestHandler):
 def do_GET(self):
  self.send_response(200)
  if self.path=='/download':
   self.send_header('Content-Type','application/octet-stream');self.send_header('Content-Length',str(80*16384));self.end_headers()
   for _ in range(80):
    self.wfile.write(b'V'*16384);time.sleep(.035)
   return
  self.send_header('Content-Type','text/html');self.end_headers();self.wfile.write(b'<title>First</title><p>Vela export verification</p>' if self.path=='/first' else b'<title>Second</title>')
app=Path('target/debug/vela').absolute()
with tempfile.TemporaryDirectory() as h, ThreadingHTTPServer(('127.0.0.1',0),Page) as http:
 threading.Thread(target=http.serve_forever,daemon=True).start();root=Path(h);file=root/'data/Vela/last-session.json'
 for phase in range(4):
  env=dict(os.environ,HOME=h,XDG_DATA_HOME=h+'/data',XDG_CONFIG_HOME=h+'/config',XDG_CACHE_HOME=h+'/cache',VELA_DAILY=str(phase),VELA_DAILY_PORT=str(http.server_port))
  proc=subprocess.Popen([str(app)]+(['--private'] if phase==1 else []),cwd=h,env=env)
  try:
   if phase==0:
    for _ in range(100):
     if (root/'crash-ready').exists():break
     time.sleep(.1)
    assert (root/'crash-ready').exists();proc.kill();proc.wait(timeout=4);original=file.read_bytes();assert len(json.loads(original)['pages'])==2 and file.stat().st_mode & 0o077==0
   else:
    assert proc.wait(timeout=22)==0
    if phase==1:assert original==file.read_bytes()
    if phase==2:assert b'Vela export verification' in subprocess.check_output(['pdftotext',str(root/'print.pdf'),'-']);print('PASS PDF text round-trip');assert (root/'payload.bin').read_bytes()==b'V'*(80*16384)
  finally:
   if proc.poll() is None:proc.kill();proc.wait()
 http.shutdown()