from display_guard import require_isolated_display
require_isolated_display()
import os,subprocess,tempfile,threading,signal,json,shutil,time
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
class Server(ThreadingHTTPServer):
 done:threading.Event
 result:dict
class Http(BaseHTTPRequestHandler):
 server:Server
 def log_message(self,format,*a): pass
 def do_GET(self):
  self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers();self.wfile.write(b'<title>Vela fixture page</title>')
 def do_POST(self):
  if self.path!='/result' or not self.headers.get('Origin','').startswith('chrome-extension://'):self.send_error(403);return
  self.server.result=json.loads(self.rfile.read(min(1024,int(self.headers['Content-Length']))));self.send_response(200);self.send_header('Access-Control-Allow-Origin',self.headers['Origin']);self.end_headers();self.server.done.set()
for browser in ['chromium','brave']:
 with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as h,Server(('127.0.0.1',0),Http) as srv:
  srv.done=threading.Event();threading.Thread(target=srv.serve_forever,daemon=True).start();port=srv.server_port
  ext=Path(h)/'probe';ext.mkdir();shutil.copy('tests/tab-probe.js',ext)
  (ext/'manifest.json').write_text(json.dumps(dict(manifest_version=3,name='Vela comparison',version='1',permissions=['tabs'],host_permissions=['http://127.0.0.1/*'],background={'service_worker':'worker.js'})))
  (ext/'worker.js').write_text('chrome.runtime.onInstalled.addListener(()=>setTimeout(()=>chrome.tabs.create({url:chrome.runtime.getURL("panel.html#'+str(port)+'")}),1800))')
  (ext/'panel.html').write_text('<script src="tab-probe.js"></script>')
  p=subprocess.Popen(['/usr/bin/'+browser,'--user-data-dir='+h+'/profile','--use-mock-keychain','--password-store=basic','--no-first-run','--no-default-browser-check','--load-extension='+str(ext),'--ozone-platform=wayland',f'http://127.0.0.1:{port}/vela-tab-probe'],env=dict(os.environ,HOME=h,XDG_CONFIG_HOME=h+'/.config',XDG_CACHE_HOME=h+'/.cache',XDG_DATA_HOME=h+'/.local/share'),start_new_session=True,stderr=subprocess.DEVNULL,stdout=subprocess.DEVNULL)
  try:
   assert srv.done.wait(12),browser
   print(browser,srv.result,flush=True)
   assert len(srv.result)==26 and all(srv.result.values()),browser
  finally:
   if p.poll() is None:os.killpg(p.pid,signal.SIGTERM);p.wait(timeout=6)
   srv.shutdown()