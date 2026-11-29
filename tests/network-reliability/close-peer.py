"""One-shot orderly or abortive close from a peer-restricted test endpoint."""
import argparse
import socket
import struct
import time

p = argparse.ArgumentParser()
p.add_argument('--bind', required=True)
p.add_argument('--peer', required=True)
p.add_argument('--port', type=int, required=True)
p.add_argument('--mode', choices=('fin','reset'), required=True)
a = p.parse_args()
with socket.socket() as server:
    server.bind((a.bind, a.port))
    server.listen(1)
    server.settimeout(180)
    conn, addr = server.accept()
    with conn:
        if addr[0] != a.peer:
            raise SystemExit('unexpected peer')
        conn.sendall((a.mode + ' payload\r\n').encode('ascii'))
        time.sleep(.4)
        if a.mode == 'reset':
            conn.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
        print(a.mode, a.port, flush=True)
