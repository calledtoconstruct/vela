from display_guard import require_isolated_display
require_isolated_display()
"""Local one-page comparison. Fresh profiles, one browser at a time."""
import os,tempfile,threading,subprocess,psutil,time,signal,statistics,json
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
ready=threading.Event()
class Handler(BaseHTTPRequestHandler):
 def log_message(self,format,*args):pass
 def do_GET(self):
  if self.path=='/ready':ready.set()
  page=b'<!doctype html><title>Local sample</title><h1>Local sample</h1>'+b'<p>Sample text for browser measurement.</p>'*500+b'<script>requestAnimationFrame(()=>requestAnimationFrame(()=>fetch("/ready")))</script>'
  self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers();self.wfile.write(page)
def sample():
 result={}
 for proc in [root]+root.children(recursive=True):
  try:
   t=proc.cpu_times();result[proc.pid]=(t.user+t.system,proc.memory_full_info().pss)
  except psutil.NoSuchProcess:pass
 return result
apps={'vela':str(Path('target/release/vela').absolute()),'brave':'/usr/bin/brave','chromium':'/usr/bin/chromium'};data={name:[] for name in apps}
with ThreadingHTTPServer(('127.0.0.1',0),Handler) as server:
 threading.Thread(target=server.serve_forever,daemon=True).start()
 for n in range(3):
  names=list(apps)
  for name in names[n:]+names[:n]:
   with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as home:
    env=dict(os.environ,HOME=home,XDG_DATA_HOME=home+'/.local/share',XDG_CONFIG_HOME=home+'/.config',XDG_CACHE_HOME=home+'/.cache',QT_QPA_PLATFORM='wayland');ready.clear();args=[apps[name]]
    if name!='vela':args.extend(['--no-first-run','--no-default-browser-check','--user-data-dir='+home+'/browser','--ozone-platform=wayland'])
    args.append('http://127.0.0.1:'+str(server.server_port)+'/');start=time.monotonic();p=subprocess.Popen(args,env=env,start_new_session=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
     root=psutil.Process(p.pid);assert ready.wait(14) and p.poll() is None,name;elapsed=time.monotonic()-start;time.sleep(3);a=sample();time.sleep(3);z=sample();assert len(z)>1
     row=dict(start_ms=round(elapsed*1000),pss_MiB=round(sum(x[1] for x in z.values())/1048576,1),cpu_seconds_3s=round(sum(max(0,x[0]-a.get(pid,(0,0))[0]) for pid,x in z.items()),3),processes=len(z));print(name,row,flush=True);data[name].append(row)
    finally:
     if p.poll() is None:os.killpg(p.pid,signal.SIGTERM);p.wait(timeout=6)
     time.sleep(.5)
 server.shutdown()
Path('../port/onepage.json').write_text(json.dumps(data));print('medians',{k:{f:statistics.median(r[f] for r in v) for f in v[0]}for k,v in data.items()})