"""Sample a patterned page during fast wheel input on isolated Sway."""
from display_guard import require_isolated_display
require_isolated_display()

import argparse
import io
import os
import subprocess
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from PIL import Image

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('browser')
parser.add_argument('pointer')
mode = parser.add_mutually_exclusive_group()
mode.add_argument('--engine', type=Path)
mode.add_argument('--guard', action='store_true')
parser.add_argument('--evidence', type=Path, help='Save the first unexpected frame here')
args = parser.parse_args()

colors = [(30+i*53%190, 40+i*71%180, 20+i*31%210) for i in range(127)]
page = ('<!doctype html><title>Scroll</title><style>body{margin:0}'
        'div{height:64px;overflow:hidden;font:22px monospace}</style>' + ''.join(
            f'<div style="background:rgb{colors[i % len(colors)]}">{i}</div>'
            for i in range(6000))).encode()


class Site(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != '/':
            self.send_response(204)
            self.end_headers()
            return
        self.send_response(200)
        self.send_header('Content-Type', 'text/html')
        self.end_headers()
        self.wfile.write(page)


def shot():
    return Image.open(io.BytesIO(subprocess.check_output(['grim', '-t', 'ppm', '-']))).convert('RGB')


def phase(image):
    # Avoid the chrome, row labels and scrollbar. Each band must be continuous
    # across the viewport, with the same sequence even between scroll stops.
    assert image.size == (1280, 800)
    pixels = image.load()
    column = [pixels[300, y] for y in range(240, 752)]
    if column[0] not in colors:
        return None
    first = colors.index(column[0])
    edge = next((i for i, c in enumerate(column) if c != column[0]), 512)
    if edge > 64:
        return None
    offset = first * 64 + 64 - edge
    for i, color in enumerate(column):
        if color != colors[((offset + i) // 64) % len(colors)]:
            return None
        if i % 4 == 0 and any(pixels[x, 240+i] != color for x in (560, 900, 1170)):
            return None
    return offset


def scroll(pointer):
    for i in range(480):
        print(620, 520, 24 if i % 240 < 120 else -24, file=pointer.stdin, flush=True)
        if pointer.stdout.readline().strip() != 'scrolled':
            raise RuntimeError('Virtual pointer failed')
        time.sleep(.018)


def measure(pointer):
    deadline = time.monotonic() + 20
    while phase(shot()) is None:
        if time.monotonic() > deadline:
            raise AssertionError('No valid initial frame')
        time.sleep(.15)
    time.sleep(.6)
    positions = set()
    frames = invalid = 0
    with ThreadPoolExecutor(1) as pool:
        movement = pool.submit(scroll, pointer)
        while not movement.done():
            image = shot()
            offset = phase(image)
            frames += 1
            if offset is None:
                if not invalid and args.evidence:
                    image.save(args.evidence)
                invalid += 1
            else:
                positions.add(offset)
        movement.result()
    time.sleep(1)
    print(f'{invalid}/{frames} invalid samples; {len(positions)} distinct band positions')
    assert len(positions) >= 5, 'Insufficient visible motion'
    assert phase(shot()) is not None, 'Corruption after settling'
    assert not invalid, 'Missing or inconsistent bands during scroll'


with ThreadingHTTPServer(('127.0.0.2', 0), Site) as server:
    url = f'http://127.0.0.2:{server.server_port}/'
    threading.Thread(target=server.serve_forever, daemon=True).start()
    command = [args.browser]
    env = dict(os.environ)
    if args.engine:
        env.update(VELA_ENGINE_TAB=url, VELA_ENGINE_BIN=str(args.engine.resolve(strict=True)))
    else:
        command.append(url)
        if args.guard:
            env['VELA_SCROLL_GUARD'] = '1'
    with subprocess.Popen([args.pointer, '--click'], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as pointer:
        assert pointer.stdout and pointer.stdout.readline().strip() == 'ready'
        app = subprocess.Popen(command, env=env)
        try:
            measure(pointer)
            assert app.poll() is None
        finally:
            app.terminate()
            app.wait(timeout=6)
            server.shutdown()
