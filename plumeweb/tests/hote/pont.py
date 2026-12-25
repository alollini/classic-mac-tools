#!/usr/bin/env python3
"""pont.py <dossier> : relie les liaisons de tests/ot_pont.c (fichiers cN.req, .out,
.in, .eta, .fin, .clo) à de vraies sockets, par le mandataire https_proxy s'il y en a un."""
import os, socket, sys, threading, time, glob, re
D = sys.argv[1]
os.makedirs(D, exist_ok=True)
for f in glob.glob(D + '/*'): os.path.isfile(f) and os.remove(f)
px = re.match(r'https?://(?:[^@/]*@)?([^:/]+):(\d+)', os.environ.get('https_proxy', ''))
def p(n, e): return '%s/c%s%s' % (D, n, e)
def etat(n, c):
    t = p(n, '.tmp'); open(t, 'w').write(c); os.replace(t, p(n, '.eta'))
def relier(n):
    for _ in range(50):
        l = open(p(n, '.req')).read()
        if l.endswith('\n'): break
        time.sleep(.01)
    h, port = l.split(); port = int(port)
    try:
        if px and h not in ('127.0.0.1', 'localhost'):
            s = socket.create_connection((px[1], int(px[2])), 20)
            s.sendall(('CONNECT %s:%d HTTP/1.1\r\nHost: %s:%d\r\n\r\n' % (h, port, h, port)).encode())
            r = b''
            while b'\r\n\r\n' not in r:
                c = s.recv(1)
                if not c: raise OSError('mandataire')
                r += c
            if b' 200' not in r.split(b'\r\n')[0]: raise OSError(r[:60])
        else: s = socket.create_connection((h, port), 20)
    except OSError as e:
        print(n, h, port, 'échec', e, flush=True); etat(n, 'E'); return
    s.settimeout(None); etat(n, 'C'); print(n, h, port, 'reliée', flush=True)
    def monter():                                   # .out -> réseau
        f = open(p(n, '.out'), 'rb')
        while True:
            b = f.read(65536)
            if b:
                try: s.sendall(b)
                except OSError: return
                continue
            if os.path.exists(p(n, '.clo')):
                try: s.close()
                except OSError: pass
                return
            if os.path.exists(p(n, '.fin')):
                try: s.shutdown(socket.SHUT_WR)
                except OSError: pass
                while not os.path.exists(p(n, '.clo')): time.sleep(.05)
                s.close(); return
            time.sleep(.002)
    threading.Thread(target=monter, daemon=True).start()
    with open(p(n, '.in'), 'ab', buffering=0) as g:       # réseau -> .in
        while True:
            try: b = s.recv(65536)
            except OSError: break
            if not b: break
            g.write(b)
    etat(n, 'F')
vus = set()
while True:
    for f in os.listdir(D):
        m = re.fullmatch(r'c(\d+)\.req', f)
        if m and m[1] not in vus: vus.add(m[1]); threading.Thread(target=relier, args=(m[1],), daemon=True).start()
    time.sleep(.002)
