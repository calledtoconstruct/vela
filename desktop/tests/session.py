"""Opt-in network smoke test against the public Rust book."""
import json, os, subprocess, sys, signal
from urllib.parse import urlparse
signal.alarm(80)
exe=sys.argv[1] if len(sys.argv)>1 else 'target/release/vela'
root='https://doc.rust-lang.org/book/'
p=subprocess.Popen([exe,'agent','session',root],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
def send(**cmd):
    assert p.stdin is not None and p.stdout is not None
    if cmd:
        print(json.dumps(cmd),file=p.stdin,flush=True)
    return json.loads(p.stdout.readline())
try:
    page=send()['page']
    print(page['title'],len(page['links']))
    assert not send(op='follow',id=999)['ok']
    assert not send(op='type')['ok']
    assert send(op='snapshot')['page']['url']==page['url']
    link=next(x for x in page['links'] if x['followable'] and 'ch01-00' in x['href'])
    second=send(op='follow',id=link['id'])['page']
    print(second['title'],second['url'])
    assert second['url']==link['href'] and second['url']!=page['url']
    assert send(op='quit')['closed'] and p.wait(timeout=6)==0
finally:
    if p.poll() is None:p.terminate();p.wait(timeout=5)
