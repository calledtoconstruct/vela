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

root=Path(os.environ['HOME'])/'.local/share/vela-rs';root.mkdir(parents=True,exist_ok=True)
assert not (root/'history').exists()
rows=['https://first.example/item','https://second.example/keep','https://first.example/extra']
history=root/'history';marks=root/'marks';history.write_text(json.dumps(rows));marks.write_text(json.dumps(rows))
def key(k,mod=None):
    subprocess.run(['wtype','-s','160']+(['-M',mod,'-s','60'] if mod else [])+['-k',k,'-s','60']+(['-m',mod] if mod else []),check=True)
for phase in range(2):
    proc=subprocess.Popen([sys.argv[1]],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    try:
        wait('Address bar')
        if phase==1:
            subprocess.run(['wtype','-s','180','-M','ctrl','-M','shift','-s','80','-k','Delete','-m','shift','-m','ctrl'],check=True)
            wait('Cancel',True);assert json.loads(history.read_text())==rows[1:2];key('h','ctrl')
        else:key('h','ctrl')
        wait('Search history')
        if phase==0:
            subprocess.run(['wtype','-s','100','first.example'],check=True);wait('2 of 3 addresses');key('Tab');key('a','ctrl');wait('Remove selected',True);wait('Cancel',True);assert json.loads(history.read_text())==rows
            wait('Remove selected',True);wait('Remove',True);wait('No matching addresses');assert json.loads(history.read_text())==rows[1:2]
        else:
            wait('1 address');wait('Clear history',True);wait('Cancel',True);assert json.loads(history.read_text())==rows[1:2]
            wait('Clear history',True);wait('Clear all',True);wait('History is empty');assert json.loads(history.read_text())==[]
        assert json.loads(marks.read_text())==rows
        print('PASS persisted history phase',phase,'bookmarks intact')
    finally:
        proc.terminate();proc.wait(timeout=6)