from display_guard import require_isolated_display
require_isolated_display()
import gi,os,sys,subprocess,json,time
from pathlib import Path
gi.require_version('Atspi','2.0')
from gi.repository import Atspi as A

def walk(node):
    yield node
    for i in range(node.get_child_count()):
        yield from walk(node.get_child_at_index(i))

def wait(name,click=False):
    for _ in range(210 if name.startswith("Clearing not confirmed") else 45):
        nodes=[]
        desktop=A.get_desktop(0)
        for i in range(desktop.get_child_count()):
            app=desktop.get_child_at_index(i)
            if app.get_process_id()!=proc.pid:continue
            for node in walk(app):
                label=(node.get_name() or '').replace('&','')
                role=node.get_role_name()
                if not node.get_state_set().contains(A.StateType.SHOWING):continue
                if label:nodes.append((role,label[:65]))
                if label!=name:continue
                if click:
                    if role not in ('button','push button','menu item','check menu item','check box') or not node.get_state_set().contains(A.StateType.ENABLED):continue
                    assert node.do_action(0);time.sleep(.35)
                print('PASS',name,flush=True);return
        time.sleep(.12)
    raise AssertionError((name,nodes[-20:]))

from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import threading
class Article(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200);self.send_header('Content-type','text/html; charset=utf-8');self.end_headers()
        self.wfile.write("""<title>Markdown fixture</title><article><h1>Harbor café</h1>
        <p>Read <strong>this</strong> and <a href='/guide'>Guide</a>.</p>
        <h2>Notes</h2><ul><li>one</li><li>two</li></ul><ol start=4><li>four</li></ol>
        <blockquote>Quote</blockquote><pre><code class='language-rust'>fn main() {
  // ```
}</code></pre>
        <p hidden>SECRET</p><p style='display:none'>SECRET</p><input value=SECRET><textarea>SECRET</textarea>
        <div contenteditable>SECRET</div><a href='javascript:alert(1)'>unsafe</a>
        <script>document.body.insertAdjacentHTML('beforeend','<p>Dynamic text</p>')</script></article>""".encode())
server=ThreadingHTTPServer(('127.0.0.1',0),Article);threading.Thread(target=server.serve_forever,daemon=True).start()
base=f'http://127.0.0.1:{server.server_port}'
proc=subprocess.Popen([sys.argv[1],base+'/read?token=SECRET#SECRET'],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def keys(*args):subprocess.run(['wtype','-s','130',*args],check=True);time.sleep(.4)
def export():
    keys('-M','ctrl','-M','shift','-k','m','-m','shift','-m','ctrl');wait('Save page as Markdown')
try:
    time.sleep(2);wait('Markdown fixture');export();keys('-k','Escape');assert not list(Path.home().glob('*.md'))
    export();path=Path.home()/'article.md';keys('-M','ctrl','-k','a','-m','ctrl',str(path.with_suffix('')),'-k','Return')
    for _ in range(50):
        if path.exists():break
        time.sleep(.1)
    text=path.read_text();print(text)
    for part in ['# Harbor café','**this**',f'[Guide](<{base}/guide>)','## Notes','- one','- two','4. four','> Quote','````rust','  // ```','Dynamic text']:
        assert part in text,part
    assert 'SECRET' not in text and 'javascript:' not in text
    print('PASS Markdown, cancellation, extension, privacy and dynamic DOM')
finally:proc.terminate();proc.wait(timeout=5);server.shutdown()
