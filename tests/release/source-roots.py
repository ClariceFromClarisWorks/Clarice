"""Corresponding-source archives must work without assets and retain older assets."""
import importlib.util
import io
from pathlib import Path
import subprocess
import tarfile
import tempfile

spec = importlib.util.spec_from_file_location('kit', Path('tools/release-kit.py'))
kit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(kit)
with tempfile.TemporaryDirectory() as directory:
    kit.ROOT = Path(directory)
    def git(*args):
        return subprocess.check_output(['git', '-C', directory, *args]).decode().strip()
    def names():
        with tarfile.open(fileobj=io.BytesIO(kit.source_tree_archive('HEAD'))) as archive:
            return {member.name for member in archive if member.isfile()}
    git('init', '-q');git('config', 'user.name', 'Fixture');git('config', 'user.email', 'fixture@example.invalid')
    for root in ('src', 'scripts', 'licenses', 'tests', 'patches'):
        path = kit.ROOT/root/'fixture';path.parent.mkdir();path.write_text(root)
    git('add', '.');git('commit', '-qm', 'native-font source fixture')
    required = {root+'/fixture' for root in ('src', 'scripts', 'licenses', 'tests', 'patches')}
    assert names() == required
    path = kit.ROOT/'assets/font/input';path.parent.mkdir(parents=True);path.write_text('historical font input')
    git('add', '.');git('commit', '-qm', 'historical source fixture')
    assert names() == required | {'assets/font/input'}
print('PASS source archives without assets; historical asset inputs retained; source/tests/notices preserved')
