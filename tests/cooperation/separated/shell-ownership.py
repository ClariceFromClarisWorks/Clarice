"""Run with the existing sanitized work/sh-host shell fixture."""
import os
from pathlib import Path
import subprocess
import tempfile

exe = Path("work/sh-host").resolve()
with tempfile.TemporaryDirectory() as cwd:
    def check(script, expected, status=0):
        result = subprocess.run([exe, script], cwd=cwd, capture_output=True,
                                env={**os.environ, "CLARICE_SHELL_ALLOC_STATS": "1"})
        assert result.returncode == status and result.stdout == expected, (result.stdout, result.stderr)
        assert b"remaining=0" in result.stderr and b"Sanitizer" not in result.stderr
    for size in (0, 6, 7, 8, 16, 67):
        args = " ".join("arg" + str(i) for i in range(size))
        check("echo " + args, (args + "\n").encode())
    body = "f() { for i in a b; do echo \"$i\"; done; }\n"
    for size in (30, 31, 32, 64):
        check(body + "f\n" * size + "f | cat\n", b"a\nb\n" * (size + 1))
    check("echo 'a b' c\\ d; x=hi; echo a:$x; echo '\"'", b'a b c d\na:hi\n"\n')
    check("echo touched > sentinel\n" + "true\n" * 40 + "if then", b"", 2)
    assert not Path(cwd, "sentinel").exists()
print("PASS literal ownership, argument growth, function reuse, statement release and late syntax error")
