#!/usr/bin/python3 -I
# preuve : Firefox (entrée et sortie standard) <-> une connexion locale, un message JSON par ligne
import sys, struct, socket, threading, json
s = socket.create_server(('127.0.0.1', 7070)); c = [None]
def de_firefox():
    while True:
        t = sys.stdin.buffer.read(4)
        if len(t) < 4: import os; os._exit(0)
        d = sys.stdin.buffer.read(struct.unpack('=I', t)[0])
        if c[0]: c[0].sendall(d + b'\n')
threading.Thread(target=de_firefox, daemon=True).start()
while True:
    c[0], _ = s.accept(); c[0].setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    for l in c[0].makefile('rb'): sys.stdout.buffer.write(struct.pack('=I', len(l)) + l); sys.stdout.buffer.flush()
