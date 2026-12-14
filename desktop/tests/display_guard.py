import os
from pathlib import Path

def require_isolated_display():
    root=os.environ.get('VELA_ISOLATED_DISPLAY')
    if not root or root!=os.environ.get('XDG_RUNTIME_DIR') or os.environ.get('DISPLAY') or os.environ.get('WLR_BACKENDS')!='headless' or not (Path(root)/os.environ.get('WAYLAND_DISPLAY','')).is_socket():
        raise SystemExit('Run via python tests/headless.py python tests/<test>.py')
