from display_guard import require_isolated_display
require_isolated_display()
import gi,json,time,subprocess,os,tempfile,pathlib
gi.require_version('Atspi','2.0')
from gi.repository import Atspi as A
def walk(x):
 yield x
 for i in range(x.get_child_count()):yield from walk(x.get_child_at_index(i))
def widget(name):
 for _ in range(20):
  desktop=A.get_desktop(0)
  for i in range(desktop.get_child_count()):
   app=desktop.get_child_at_index(i)
   if app.get_process_id()==proc.pid:
    for node in walk(app):
     if node.get_name()==name and node.get_role_name() not in ("label","static") and node.get_state_set().contains(A.StateType.SHOWING):return node
  time.sleep(.15)
 print([(n.get_role_name(),n.get_name()) for n in walk(proc_app)] if False else [(a.get_role_name(),a.get_name()) for i in range(desktop.get_child_count()) if desktop.get_child_at_index(i).get_process_id()==proc.pid for a in walk(desktop.get_child_at_index(i))]);raise AssertionError(name)
import sqlite3
from pathlib import Path
def click(name):
 w=widget(name);assert w.do_action(0),name;time.sleep(.4)
with tempfile.TemporaryDirectory() as home:
 env=dict(os.environ,HOME=home,XDG_DATA_HOME=home+'/.local/share',XDG_CONFIG_HOME=home+'/.config',XDG_CACHE_HOME=home+'/.cache',QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1',QT_QPA_PLATFORM='wayland')
 src=Path(home)/'.config/BraveSoftware/Brave-Browser/Default';src.mkdir(parents=True)
 (src/'Bookmarks').write_text(json.dumps({'roots':{'b':{'children':[{'url':'https://example.org/'}]}}}))
 with sqlite3.connect(src/'History') as db:db.executescript("create table urls(url,last_visit_time,hidden);insert into urls values('https://example.com/',1,0);")
 (src/'Preferences').write_text(json.dumps({'webkit':{'webprefs':{'default_font_size':18}},'default_search_provider_data':{'template_url_data':{'url':'https://search.brave.com/search?q={searchTerms}'}}}))
 dst=Path(home)/'.local/share/vela-rs'
 for step in range(2):
  proc=subprocess.Popen(['target/release/vela'],env=env)
  try:
   time.sleep(.8);click('Settings');click('Toolbar');key='Hide the strip when only one tab is open'
   if step==0:
    before=widget(key).get_state_set().contains(A.StateType.CHECKED);click(key);click('Import');click('Browsing history');click('Supported preferences');click('Preview');assert not (dst/'marks').exists();click('Import selected');assert json.loads((dst/'marks').read_text())==['https://example.org/'];assert json.loads((dst/'history').read_text())==['https://example.com/'];assert json.loads((dst/'engine').read_text())==['Brave Search'];print('Import OK')
   else:
    assert widget(key).get_state_set().contains(A.StateType.CHECKED)!=before;print('Toolbar persistence OK')
   click('Done')
  finally:proc.terminate();proc.wait(timeout=5)