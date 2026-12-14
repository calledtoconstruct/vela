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
    for _ in range(45):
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

root=Path.home()/'.local/share/vela-rs';root.mkdir(parents=True,exist_ok=True)
marks=root/'marks';rows=['https://github.com/','https://docs.rs/','https://developer.mozilla.org/','https://www.youtube.com/','https://news.ycombinator.com/','https://example.org/guide','https://gitlab.com/','https://www.wikipedia.org/']+[f'https://demo{i}.example/report' for i in range(70)]
if 'empty' in sys.argv:rows=[]
marks.write_text(json.dumps(rows))
proc=subprocess.Popen([sys.argv[1]],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
def shot(w):
    subprocess.run(['swaymsg',f'output HEADLESS-1 mode {w}x800'],check=True);time.sleep(.65)
    subprocess.run(['grim',sys.argv[2]+str(w)+'.png'],check=True)
try:
    wait('All bookmarks');time.sleep(.7)
    for w in [1280,420,760,799,800]:shot(w)
    subprocess.run(['swaymsg','output HEADLESS-1 mode 840x410'],check=True)
    time.sleep(.6)
    subprocess.run(['grim',sys.argv[2]+'short.png'],check=True)
    shot(1280)
    if 'before' not in sys.argv and rows:
        wait('More bookmarks',True);wait('Hidden bookmarks');wait('Search hidden bookmarks')
        subprocess.run(['wtype','-s','180','demo69'],check=True);wait('1 matching bookmark');subprocess.run(['wtype','-k','Escape'],check=True)
        wait('All bookmarks',True);wait('Library')
    assert json.loads(marks.read_text())==rows;print('PASS unchanged library',len(rows))
finally:proc.terminate();proc.wait(timeout=6)
