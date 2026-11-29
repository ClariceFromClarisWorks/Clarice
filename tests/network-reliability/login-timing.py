"""Measure independent protected logins on a private Snow loopback forward."""
import argparse
import json
import os
import re
import sys
import telnetlib
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'remote-sessions'))
from client import Client

parser = argparse.ArgumentParser()
parser.add_argument('--port', type=int, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--profile', action='store_true')
args = parser.parse_args()
secret = os.environ['CLARICE_TEST_PASSWORD'].encode('ascii')
assert secret
rows = []
for sample in range(3):
    stages = {}
    start = time.monotonic()
    client = Client.__new__(Client)
    client.seq = 0
    client.t = telnetlib.Telnet('127.0.0.1', args.port, 8)
    stages['tcp_connected'] = time.monotonic() - start

    def negotiate(sock, cmd, opt):
        stages.setdefault('first_option', time.monotonic() - start)
        client.option(sock, cmd, opt)
        stages['last_option'] = time.monotonic() - start

    try:
        client.t.set_option_negotiation_callback(negotiate)
        assert client.t.read_until(b'Password: ', 20).endswith(b'Password: ')
        stages['password_prompt'] = time.monotonic() - start
        client.t.write(secret)
        stages['password_written'] = time.monotonic() - start
        client.t.write(b'\r\n')
        stages['line_terminated'] = time.monotonic() - start
        answer = client.t.read_until(b' > ', 100)
        stages['shell_prompt'] = time.monotonic() - start
        assert secret not in answer and answer.endswith(b' > ')
        rc, text = client.command('netheap2; status runtime')
        assert rc == 0 and 'remaining=0' in text
        row = dict(host_seconds_since_connect_start=stages,
                   heaps=list(map(int, re.search(r'app=(\d+) largest=(\d+) system=(\d+) largest=(\d+)', text).groups())))
        if args.profile:
            fields = ('accepted', 'password_queued', 'last_option', 'first_input', 'line_received', 'derive_start',
                      'derive_end', 'session_ready', 'prompt_queued', 'prompt_submitted', 'send_completed',
                      'derive_yield_count', 'derive_yield_ticks')
            values = re.search(r'PROFILE ([0-9 ]+)\r', text)
            assert values is not None
            nums = list(map(int, values[1].split()))
            assert len(nums) == len(fields)
            row['guest'] = dict(zip(fields, nums))
        rows.append(row)
        args.output.write_text(json.dumps(rows, indent=2)+'\n')
    finally:
        client.close()
    time.sleep(1)
