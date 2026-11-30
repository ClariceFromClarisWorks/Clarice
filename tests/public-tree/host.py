"""Exercise publication rules on disposable Git histories, never the real index."""
from pathlib import Path
import subprocess
import tempfile

checker = Path('scripts/check-public-tree.py').resolve()
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    def git(*args):
        return subprocess.check_output(['git', '-C', str(root), *args]).decode().strip()
    def commit():
        git('add', '-f', '.');git('commit', '-qm', 'fixture')
        return git('rev-parse', 'HEAD')
    def check(tip, base=None, ok=True):
        args = ['python3', str(checker), '--tip', tip]
        if base: args += ['--base', base]
        run = subprocess.run(args, cwd=root, capture_output=True, text=True)
        assert (run.returncode == 0) == ok, run.stdout + run.stderr
    git('init', '-q');git('config', 'user.name', 'Fixture');git('config', 'user.email', 'fixture@example.invalid')
    (root/'src').mkdir();(root/'src/main.c').write_text('int main(void){return 0;}\n')
    base = commit();check(base)
    (root/'outputs').mkdir();(root/('outputs'+'/REPORT.md')).write_text('private fixture')
    private = commit();check(private, base, ok=False)
    (root/('outputs'+'/REPORT.md')).unlink();clean = commit()
    check(clean);check(clean, base, ok=False);check(clean, private)
    (root/'src/local.c').write_text('/* /Us'+'ers/example/Documents/private */\n')
    personal = commit();check(personal, ok=False)
print('PASS allowed source, private path rejection, intermediate history, removal-only cleanup, personal path rejection')
