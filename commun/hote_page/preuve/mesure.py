import socket, json, time, sys, subprocess, os, gzip
class R:
    def __init__(s):
        for _ in range(80):
            try: s.s = socket.create_connection(('127.0.0.1', 7070)); break
            except OSError: time.sleep(.5)
        s.s.setsockopt(6, 1, 1); s.f = s.s.makefile('rb'); s.n = 0
    def __call__(s, **m):
        s.n += 1; m['n'] = s.n; t = time.perf_counter(); s.s.sendall(json.dumps(m).encode() + b'\n')
        while True:
            r = json.loads(s.f.readline())
            if r['n'] == s.n: s.ms = (time.perf_counter() - t) * 1000; return r.get('r')
