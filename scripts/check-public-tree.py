#!/usr/bin/env python3
"""Check source-only publication boundaries, including intermediate commits.

Default: inspect the current Git index. --tip checks a committed tree;
--base additionally checks every newly reachable commit. Old published history
is not rewritten. Deletions are allowed so existing reports can be removed.
"""
import argparse
from pathlib import PurePosixPath
import re
import subprocess
import sys

ROOTS = {'src', 'tests', 'scripts', 'assets', 'licenses', 'patches', 'tools',
         'docs', '.githooks', '.github'}
FILES = {'README.md', 'AGENTS.md', 'CONTRIBUTING.md', 'INSTALL.md', 'LICENSE',
         'THIRD_PARTY.md', 'RELEASE-START.md', 'RELEASE-NOTES.md',
         'RELEASE-PACKAGING.md', 'SOURCE-BUILD.md', 'TOOLCHAIN-PROVENANCE.md',
         'LICENSING-DECISIONS.md', '.gitignore', '.clang-format',
         '.git-blame-ignore-revs'}
INTERNAL = {'HANDOVER.md', 'CURRENT-STATE.md', 'WORKSTREAM-REGISTER.md',
            'REPORT.md', 'ROADMAP.md'}

def git(*args):
    return subprocess.check_output(['git', *args])

def path_error(name):
    path = PurePosixPath(name)
    parts = path.parts
    if not parts or '..' in parts or path.is_absolute():
        return 'invalid path'
    if len(parts) == 1:
        return None if name in FILES else 'not a public root file'
    if parts[0] not in ROOTS:
        return 'not a source/public-documentation directory'
    # Vendor documentation and licence/provenance material retain upstream names.
    if not (name.startswith('src/vendor/') or name.startswith('licenses/')):
        if path.name in INTERNAL:
            return 'internal engineering document'
        if path.suffix.lower() in {'.png', '.pbm', '.mov', '.mp4', '.hda', '.dsk', '.rom'} and parts[0] != 'assets':
            return 'capture or machine image'
    return None

def check(tip, base=None):
    errors = []
    entries = git('ls-tree', '-r', '-z', tip).split(b'\0')
    for entry in entries:
        if not entry:
            continue
        metadata, raw = entry.split(b'\t', 1)
        name = raw.decode('utf-8')
        reason = path_error(name)
        if reason:
            errors.append(f'{name}: {reason}')
        mode, kind, oid = metadata.split()
        if kind != b'blob' or mode == b'120000':
            errors.append(f'{name}: unexpected link/submodule')
        elif not name.startswith(('src/vendor/', 'licenses/')):
            data = git('cat-file', 'blob', oid.decode())
            if b'\0' not in data:
                text = data.decode('utf-8', errors='replace')
                if re.search(r'/Users/[^/\s]+/(?:Documents|Desktop)/', text):
                    errors.append(f'{name}: personal machine path')
                if re.search(r'(?:\.\./)*outputs/[^\s`)]*\.(?:md|png|pbm)', text):
                    errors.append(f'{name}: private report/capture reference')
    if base:
        # Reject unrelated publication histories, including an accidental legacy push.
        subprocess.run(['git', 'merge-base', '--is-ancestor', base, tip], check=True)
        for commit in git('rev-list', f'{base}..{tip}').decode().splitlines():
            names = git('diff-tree', '--root', '-m', '--no-commit-id', '--name-only',
                        '--diff-filter=AM', '-r', '-z', commit).split(b'\0')
            for raw in names:
                if raw:
                    name = raw.decode('utf-8')
                    reason = path_error(name)
                    if reason:
                        errors.append(f'{commit[:12]} adds {name}: {reason}')
    if errors:
        raise ValueError('\n'.join(sorted(set(errors))))

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tip', help='commit/tree to inspect (default: current index)')
    parser.add_argument('--base', help='exclusive public ancestor for history checks')
    args = parser.parse_args()
    try:
        check(args.tip or git('write-tree').decode().strip(), args.base)
    except (ValueError, subprocess.CalledProcessError) as error:
        print(f'Public source check failed:\n{error}', file=sys.stderr)
        sys.exit(1)
    print('Public source boundary passed')
