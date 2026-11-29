"""Run on a private Snow NAT forward with the existing no-password LAN fixture."""
import argparse
import json
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'remote-sessions'))
from client import Client

parser = argparse.ArgumentParser()
parser.add_argument('--port', type=int, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
rows = []
for cycle in range(6):
    start = time.monotonic()
    c = Client(args.port, '')
    row = dict(cycle=cycle, connect_prompt_s=time.monotonic() - start)
    try:
        start = time.monotonic()
        c.t.write(b'e')
        assert c.t.read_until(b'e', 5).endswith(b'e')
        row['echo_s'] = time.monotonic() - start
        c.t.write(b'cho OK\r\n')
        assert c.t.read_until(b' > ', 10).endswith(b'\r\nOK\r\n/ > ')
        start = time.monotonic()
        c.t.write(b'cat /tmp/net-payload\r\n')
        assert c.t.read_until(b'\r\n0123456789', 15).endswith(b'\r\n0123456789')
        row['first_output_s'] = time.monotonic() - start
        remaining = c.t.read_until(b' > ', 20)
        assert remaining == (b'0123456789' * 8 + b'\r\n')[10:] + (b'0123456789' * 8 + b'\r\n') * 99 + b'/ > '
        row['total_output_s'] = time.monotonic() - start
        status, text = c.command('netheap2; status runtime')
        assert status == 0 and 'remaining=0' in text
        row['heaps'] = list(map(int, re.search(r'app=(\d+) largest=(\d+) system=(\d+) largest=(\d+)', text).groups()))
        if cycle % 2 == 0:
            c.t.write(b'while true; do :; done\r\n')
            time.sleep(.3)
            c.t.get_socket().sendall(bytes([255, 244]))
            assert b'^C' in c.t.read_until(b' > ', 15)
            assert c.command('echo $?')[1].find('\r\n130\r\n') >= 0
        else:
            c.t.write(b'exit\r\n')
            c.t.read_until(b'\0', 10)
            assert c.t.eof, 'logout did not close the connection'
    finally:
        c.close()
    rows.append(row)
    args.output.write_text(json.dumps(rows, indent=2)+'\n')
    time.sleep(.6)
