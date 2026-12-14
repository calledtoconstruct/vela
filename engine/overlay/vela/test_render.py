"""Check JS and CSS Grid on two desktop viewport sizes in isolated Servo."""
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
import os

BINARY = Path(__file__).resolve().parents[1] / 'target/debug/servoshell'
PAGE = '''<!doctype html><meta charset=utf-8><style>
body{margin:0;background:#101822}main{display:grid;grid-template-columns:1fr 1fr}
div{height:80px;background:red}aside{background:#ff9968}
@media(max-width:500px){main{grid-template-columns:1fr}aside{height:80px}}
</style><main><div></div><aside></aside></main>
<script>document.querySelector('div').style.background='#17ab78'</script>'''


def check(width):
    with TemporaryDirectory() as home:
        page = Path(home) / 'grid.html'
        page.write_text(PAGE)
        png = Path(home) / 'out.png'
        env = dict(PATH=os.environ['PATH'], HOME=home, XDG_RUNTIME_DIR=home,
                   XDG_CONFIG_HOME=home+'/config', XDG_DATA_HOME=home+'/data',
                   XDG_CACHE_HOME=home+'/cache', LIBGL_ALWAYS_SOFTWARE='1')
        run([BINARY, '-z', '-x', f'--window-size={width}x480', '-o', png, page.as_uri()],
            env=env, check=True, timeout=60)
        pixels = run(['magick', png, '-format',
                      f'%wx%h %[hex:p{{10,10}}] %[hex:p{{{width-10},10}}] %[hex:p{{10,100}}]',
                      'info:'], capture_output=True, check=True, env=env, text=True).stdout.split()
        assert pixels[0] == f'{width}x480', pixels
        green, orange, dark = '17AB78', 'FF9968', '101822'
        expected = [green, green, orange] if width <= 500 else [green, orange, dark]
        assert [p[:6].upper() for p in pixels[1:]] == expected, pixels
        print('PASS', pixels)


if __name__ == '__main__':
    check(960)
    check(390)
