from display_guard import require_isolated_display
require_isolated_display()
import json,os, subprocess, tempfile, threading, shutil
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
class Page(BaseHTTPRequestHandler):
 def do_GET(self):
  title='Left' if self.path=='/left' else 'Right'
  body=f'<title>{title}</title><style>body{{background:#172330;color:white;font:15px sans-serif;padding:14px}}</style><h1>{title}</h1><p>Local test page</p><img hidden src="http://ad.doubleclick.net/pixel">'.encode()
  self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers();self.wfile.write(body)
with tempfile.TemporaryDirectory() as h,ThreadingHTTPServer(('127.0.0.1',0),Page) as http:
 threading.Thread(target=http.serve_forever,daemon=True).start()
 env=dict(os.environ, HOME=h,XDG_CONFIG_HOME=h+'/.config', XDG_CACHE_HOME=h+'/.cache',XDG_DATA_HOME=h+'/.local/share',QT_QPA_PLATFORM='wayland',VELA_FIXTURE='http://127.0.0.1:'+str(http.server_port),QTWEBENGINE_CHROMIUM_FLAGS='--host-resolver-rules="MAP ad.doubleclick.net 127.0.0.1"')
 ext=Path(h)/'mv3';ext.mkdir();(ext/'manifest.json').write_text(json.dumps({'manifest_version':3,'name':'Vela fixture','version':'1.0','content_scripts':[{'matches':['http://127.0.0.1/*'],'js':['test.js']}]}));(ext/'test.js').write_text('document.documentElement.dataset.vela="yes";')
 app=Path('target/debug/vela').absolute();subprocess.run([str(app)],cwd=h,env=env,check=True,timeout=18)
 shutil.copy(Path(h)/'split.png','../port/qa-split.png');http.shutdown()