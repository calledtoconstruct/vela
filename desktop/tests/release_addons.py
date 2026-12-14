from display_guard import require_isolated_display
require_isolated_display()
import gi,os,sys,subprocess,json,time
from pathlib import Path
gi.require_version('Atspi','2.0')
from gi.repository import Atspi as A

def walk_tree(node):
    yield node
    for child in node['nodes']+node['floating_nodes']:yield from walk_tree(child)

def check_size(width,height):
    tree=json.loads(subprocess.check_output(['swaymsg','-t','get_tree']))
    rect=next(n['rect'] for n in walk_tree(tree) if n.get('pid')==proc.pid and n.get('name')=='Vela')
    assert (rect['width'],rect['height'])==(width,height),rect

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
                    if role not in ('button','push button') or not node.get_state_set().contains(A.StateType.ENABLED):continue
                    assert node.do_action(0);time.sleep(.35)
                print('PASS',name,flush=True);return
        time.sleep(.12)
    raise AssertionError((name,nodes[-20:]))

folder=Path(os.environ['XDG_CONFIG_HOME'])/'BraveSoftware/Brave-Browser/Default/Extensions'/('c'*32)/'1.0_0'
folder.mkdir(parents=True)
(folder/'manifest.json').write_text(json.dumps(dict(manifest_version=3,name='Compatibility check',version='1.0',permissions=['tabs'],action={'default_popup':'popup.html'},options_ui={'page':'options.html'})))
(folder/'popup.html').write_text('<title>Checking</title><body><script src="check.js"></script>')
(folder/'options.html').write_text('<title>Preferences</title><button>Options ready</button>')
(folder/'check.js').write_text("Promise.all([chrome.tabs.query({active:true,groupId:-1,frozen:false,windowId:chrome.windows.WINDOW_ID_CURRENT}),chrome.windows.getCurrent({populate:true}),chrome.tabs.getZoomSettings()]).then(([a,w,z])=>{if(chrome.tabs.TAB_ID_NONE===-1&&chrome.windows.WINDOW_ID_NONE===-1&&typeof chrome.tabs.onMoved.addListener==='function'&&z.mode==='automatic'&&z.scope==='per-origin'&&z.defaultZoomFactor===1&&typeof chrome.tabs.onZoomChange.addListener==='function'&&a.length===1&&w.tabs[0].id===a[0].id)document.body.innerHTML='<button>Tab API ready</button>'})")
with (folder/'check.js').open('a') as js:
    js.write(""";
    chrome.windows.getCurrent().then(initial=>{
      const marker=label=>{const btn=document.createElement('button');btn.textContent=label;document.body.appendChild(btn)};
      let lost=false;
      chrome.windows.onFocusChanged.addListener(id=>{
        if(id===chrome.windows.WINDOW_ID_NONE)lost=true;
        if(lost&&id===initial.id)chrome.windows.getCurrent().then(w=>{if(w.focused)marker('Focus restored')});
      });
      function changed(w){
        if(w.width===initial.width||w.id!==initial.id)return;
        chrome.windows.onBoundsChanged.removeListener(changed);
        chrome.windows.getCurrent().then(now=>{
          if(now.width===w.width&&now.height===w.height&&now.state===w.state&&w.width===500&&w.height===700&&!w.tabs)marker('Resize received');
        });
      }
      if(initial.width===640&&initial.height===800&&initial.focused&&initial.state==='normal'){
        chrome.windows.onBoundsChanged.addListener(changed);
        setTimeout(()=>marker('Window ready'),200);
      }
    });""")
for attempt in range(2):
    proc=subprocess.Popen([sys.argv[1]],env=dict(os.environ,QT_LINUX_ACCESSIBILITY_ALWAYS_ON='1'))
    try:
        time.sleep(1);wait('Extensions',True)
        if not attempt:
            wait('From browser…',True);wait('Review permissions…',True);wait('Yes',True);wait('Enable',True);wait('Yes',True);wait('Options',True);wait('Options ready')
        else:
            wait('Open popup',True);wait('Tab API ready');wait('Window ready');check_size(640,800)
            subprocess.run(['swaymsg','output HEADLESS-1 mode 1000x700'],check=True);wait('Resize received');check_size(500,700)
            subprocess.run(['swaymsg','workspace number 2'],check=True);time.sleep(.6)
            subprocess.run(['swaymsg','workspace number 1'],check=True);wait('Focus restored')
    finally:
        proc.terminate();proc.wait(timeout=6)
