"""Decode local synthetic media in fresh profiles on an isolated compositor."""
from display_guard import require_isolated_display
require_isolated_display()
import json,os,signal,subprocess,sys,tempfile,threading,queue
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer

clips={'h264.mp4':('libx264','video/mp4'),'vp9.webm':('libvpx-vp9','video/webm'),'av1.webm':('libaom-av1','video/webm'),'vp8.webm':('libvpx','video/webm'),'aac.m4a':('aac','audio/mp4'),'opus.ogg':('libopus','audio/ogg'),'tone.mp3':('libmp3lame','audio/mpeg'),'tone.flac':('flac','audio/flac')}
page=r"""<!doctype html><title>Media checks</title><body><script>
(async()=>{
const data={};
for(const [name,type] of Object.entries(CLIPS)){
 const video=type.startsWith('video');const m=document.createElement(video?'video':'audio');m.muted=true;m.playsInline=true;document.body.append(m);
 const blob=await (await fetch('/'+name)).blob();m.src=URL.createObjectURL(blob);
 try{
 if(!video){
   const ctx=new OfflineAudioContext(1,48000,48000);
   const audio=await ctx.decodeAudioData(await blob.arrayBuffer());
   data[name]={ok:audio.duration>.9&&audio.getChannelData(0).some(x=>Math.abs(x)>.01),seconds:audio.duration,samples:audio.length};
 }else{
 const played=new Promise((resolve,reject)=>{m.onended=resolve;m.onerror=()=>reject(Error('media '+m.error.code));setTimeout(()=>reject(Error('timeout')),6000)});
 await Promise.race([played,m.play().then(()=>played)]);
 const frames=video?m.getVideoPlaybackQuality().totalVideoFrames:null;
 data[name]={ok:m.ended&&m.currentTime>.7&&(!video||(frames>2&&m.videoWidth===320)),frames,seconds:m.currentTime};
 }
 }catch(e){data[name]={ok:false,error:String(e)}}
 URL.revokeObjectURL(m.src);m.remove();
}
await fetch('/result',{method:'POST',body:JSON.stringify(data)});
})();</script>""".replace('CLIPS',json.dumps({k:v[1] for k,v in clips.items()})).encode()
class Fixture(BaseHTTPRequestHandler):
 def log_message(self,*a):pass
 def do_GET(self):
  name=self.path[1:]
  if name and name not in clips:self.send_error(404);return
  body=(root/name).read_bytes() if name else page
  self.send_response(200);self.send_header('Content-Type',clips[name][1] if name else 'text/html');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
 def do_POST(self):
  if self.path!='/result' or self.headers.get('Origin')!=url:self.send_error(403);return
  result=json.loads(self.rfile.read(min(16384,int(self.headers['Content-Length']))));self.send_response(204);self.end_headers();results.put(result)
apps={'vela':sys.argv[1] if len(sys.argv)>1 else 'target/release/vela','brave':'/usr/bin/brave','chromium':'/usr/bin/chromium'}
report={}
with tempfile.TemporaryDirectory() as work,ThreadingHTTPServer(('127.0.0.1',0),Fixture) as server:
 root=Path(work);url=f'http://127.0.0.1:{server.server_port}';results=queue.Queue()
 for name,(codec,mime) in clips.items():
  video=mime.startswith('video');source='testsrc2=size=320x180:rate=15' if video else 'sine=frequency=440:sample_rate=48000'
  subprocess.run(['ffmpeg','-loglevel','error','-f','lavfi','-i',source,'-t','1','-threads','2','-c:v' if video else '-c:a',codec,str(root/name)],check=True,timeout=25)
 threading.Thread(target=server.serve_forever,daemon=True).start()
 for name,exe in apps.items():
  home=str(root/name);Path(home).mkdir();env=dict(os.environ,HOME=home,XDG_DATA_HOME=home+'/data',XDG_CONFIG_HOME=home+'/config',XDG_CACHE_HOME=home+'/cache',XDG_STATE_HOME=home+'/state')
  args=[exe] if name=='vela' else [exe,'--user-data-dir='+home+'/browser','--ozone-platform=wayland','--no-default-browser-check','--no-first-run','--password-store=basic']
  p=subprocess.Popen(args+[url+'/'],env=env,start_new_session=True,stderr=subprocess.DEVNULL)
  try:
   data=results.get(timeout=65);assert set(data)==set(clips);report[name]=data;print(name,sum(r['ok'] for r in data.values()),data,flush=True)
  finally:
   if p.poll() is None:os.killpg(p.pid,signal.SIGTERM);p.wait(timeout=8)
 server.shutdown()
Path('../port/media-matrix.json').write_text(json.dumps(report,indent=2))
