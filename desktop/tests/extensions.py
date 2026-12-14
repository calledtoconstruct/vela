from display_guard import require_isolated_display
require_isolated_display()
import os,subprocess,tempfile,json,shutil
from pathlib import Path
import threading
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
class Page(BaseHTTPRequestHandler):
 def do_GET(self):
  self.send_response(200);self.send_header('Content-Type','text/html');self.end_headers();self.wfile.write(b'<title>Vela fixture page</title>')
server=ThreadingHTTPServer(('127.0.0.1',0),Page);threading.Thread(target=server.serve_forever,daemon=True).start()
app=Path('target/debug/vela').absolute()
with tempfile.TemporaryDirectory() as h:
 home=Path(h);env=dict(os.environ,VELA_TAB_PORT=str(server.server_port),HOME=h,XDG_CONFIG_HOME=h+'/.config',XDG_CACHE_HOME=h+'/.cache',XDG_DATA_HOME=h+'/.local/share',QT_QPA_PLATFORM='wayland',QT_FORCE_STDERR_LOGGING='1')
 for browser in ['BraveSoftware/Brave-Browser/Default','chromium/Profile 2']:
  for version in ['1.0','2.0']:
   folder=home/'.config'/browser/'Extensions'/('b'*32)/(version+'_0');folder.mkdir(parents=True)
   (folder/'manifest.json').write_text(json.dumps(dict(manifest_version=3,name='Vela · Reading list',version=version,options_ui={'page':'options.html'},permissions=['storage','tabs'],background={'service_worker':'worker.js'},action={'default_popup':'panel.html'})))
   (folder/"options.html").write_text("<title>Extension preferences</title>")
   shutil.copy("tests/tab-probe.js",folder)
   (folder/'panel.html').write_text('<title>loading</title><script src="panel.js"></script><script src="tab-probe.js"></script>')
   (folder/'worker.js').write_text('chrome.runtime.onMessage.addListener((message,sender,reply)=>{reply("pong");});')
   (folder/'panel.js').write_text('chrome.tabs.onUpdated.addListener((id,changes)=>{if(typeof changes.frozen==="boolean")chrome.tabs.query({frozen:changes.frozen},rows=>{if(rows.some(t=>t.id===id&&!t.discarded))document.documentElement.dataset[changes.frozen?"frozenOn":"frozenOff"]="yes"});if(Number.isInteger(changes.groupId))chrome.tabs.query({groupId:changes.groupId},rows=>{if(rows.some(t=>t.id===id&&!("group" in t)))document.documentElement.dataset[changes.groupId===-1?"groupOff":"groupOn"]="yes"});if(changes.mutedInfo)chrome.tabs.query({muted:true},rows=>{if(changes.mutedInfo.muted&&rows.length===1&&rows[0].id===id)document.documentElement.dataset.muteOn="yes";if(!changes.mutedInfo.muted&&!rows.length)document.documentElement.dataset.muteOff="yes"});if(changes.pinned===true)chrome.tabs.query({pinned:true},rows=>document.documentElement.dataset.pinCheck=String(rows.length===1&&rows[0].id===id))});for(const event of ["onCreated","onUpdated","onRemoved","onHighlighted"])chrome.tabs[event].addListener(()=>document.documentElement.dataset[event]="yes");chrome.tabs.onActivated.addListener(info=>document.documentElement.dataset.activated=String(info.tabId));chrome.storage.local.get("seen",r=>chrome.storage.local.set({seen:true},()=>{document.title=r.seen?"restored":"stored";chrome.runtime.sendMessage("ping",answer=>document.title+="|"+(answer||"no-worker")); document.title+="|query="+typeof chrome.tabs?.query;if(chrome.tabs?.query)chrome.tabs.query({},tabs=>document.title+="|tabs:"+tabs?.length);}))')
 limited=home/'limited';limited.mkdir();(limited/'manifest.json').write_text(json.dumps(dict(manifest_version=3,name='Limited fixture',version='1',action={'default_popup':'limited.html'})))
 (limited/'limited.html').write_text('<script src="limited.js"></script>');(limited/'limited.js').write_text('chrome.tabs.query({}).then(rows=>document.title=rows.length===2&&rows.every(t=>!("url" in t||"title" in t||"favIconUrl" in t))?"redacted":"bad")')
 (home/'bad').mkdir();shutil.copy(folder/'manifest.json',home/'bad');(home/'bad/link').symlink_to(folder/'panel.js')
 for phase in [0,1,3,2,4,5,6]:
  subprocess.run([str(app)]+(['--private'] if phase==3 else []),cwd=h,env=dict(env,VELA_EXT_PHASE=str(phase)),check=True,timeout=12)
  if phase==0:shutil.rmtree(home/'.config/BraveSoftware')
  if phase==1:shutil.copy(home/'addons.png','../port/qa-extensions.png')
server.shutdown()