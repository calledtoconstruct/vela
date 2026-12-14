from display_guard import require_isolated_display
require_isolated_display()
import threading,os,subprocess,collections
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
requests=collections.Counter()
class Fixture(BaseHTTPRequestHandler):
 def do_GET(self):
  requests[self.path]+=1
  self.send_response(200);self.send_header('Cache-Control','no-store');self.send_header('Content-Type','text/javascript' if self.path.endswith('.js') else 'text/html');self.end_headers()
  self.wfile.write({'/article':b'<title>loading</title><article>Keep this</article><aside class="ad-slot">Advert</aside><script src="/ads/cbr.js"></script><script src="/article.js"></script>', '/ads/cbr.js':b'window.loadedAd=true;', '/article.js':b'document.title=window.loadedAd?"allowed":"blocked";'}.get(self.path,b''))
with ThreadingHTTPServer(('127.0.0.2',0),Fixture) as server:
 threading.Thread(target=server.serve_forever,daemon=True).start()
 subprocess.run(['target/debug/vela'],env=dict(os.environ,VELA_FILTER_TEST=str(server.server_port)),check=True,timeout=22)
 server.shutdown();print(requests);assert requests['/ads/cbr.js']==2 and requests['/article.js']==3