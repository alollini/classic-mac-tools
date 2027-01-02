#!/usr/bin/env python3
# essai_virus.py : chaque marque de nettoyeur/virus.h est vue, en C (whole.h) et en Python (inventaire.py), et pas un octet de travers.
# Les fichiers sont fabriqués ici, avec la marque et des zéros : aucun vrai virus n'est dans le dépôt, et aucun n'a servi à cet essai.
#   python3 -I outils/essai_virus.py [SOURCE...]     SOURCE : des disques sains, où rien ne doit être accusé
import os, re, struct, subprocess, sys, tempfile
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici)
import inventaire as inv, porte68k
t = open(ici + '/../nettoyeur/virus.h', encoding='utf-8').read(); fautes = 0
L = re.findall(r'^\t\{ "([^"]+)", "(.{4})", (ANY|-?\d+), (\d+), (\d+), "([^"]*)", "([^"]*)" \},', t, re.M)
def octets(x):
    r = b'\xEE' * (int(x[1:3], 16) if x[:1] == '@' else 20); x = x[3:] if x[:1] == '@' else x
    for q in re.findall(r'\*|#.|..', x): r += b'\xEE' * 33 if q == '*' else b'\xEE' * int(q[1], 16) if q[0] == '#' else bytes.fromhex(q)
    return r
with tempfile.TemporaryDirectory() as d:
    open(d + '/t.c', 'w').write('''#include <stdio.h>
#include "whole.h"
static u8 b[400000]; static u32 n;
static int rd(void *f, int fork, u32 at, void *to, u32 k) { if (at > n || k > n - at) return -39; memcpy(to, b + at, k); return 0; }
int main(int c, char **v) { int i; for (i = 1; i + 1 < c; i += 2) { Whole w; FILE *f = fopen(v[i + 1], "rb"); n = fread(b, 1, sizeof b, f); fclose(f); whole(rd, 0, v[i], 0, n, &w); printf("%d %s\\n", w.wrong, w.virus ? w.virus : "-"); } return 0; }''')
    subprocess.run(['gcc', '-w', '-g', '-fsanitize=address,undefined', '-I' + ici + '/../nettoyeur', d + '/t.c', '-o', d + '/t'], check=True)
    cas = []
    for k, (nom, genre, num, bas, haut, x, fichier) in enumerate(L):
        bas, haut = int(bas), int(haut); o = octets(x) if x else b''; i = 200 if num == 'ANY' else int(num); o = o + b'\xEE' * max(0, max(bas, 24) - len(o))
        for bon in (True, False):
            q, j, g = o, i, genre.encode()
            if not bon:                                          # le même, avec un octet changé, ou un autre numéro, ou un autre type
                if x: m = re.search(rb'[^\xEE]', q).start(); q = q[:m] + bytes([q[m] ^ 1]) + q[m + 1:]
                elif num != 'ANY': j = i + 1000
                else: g = b'nvir'
            tc = ((fichier or 'APPL') + 'test').encode(); r = porte68k.ecrire([(g, j, None, 0, q), (b'vers', 1, None, 0, bytes(8))]); f = '%s/%d%d' % (d, k, bon); open(f, 'wb').write(r)
            p = inv.Piece([b'Essai'], tc, 0, (0, len(r)), lambda z, r=r: r if z else b''); cas.append((nom, bon, inv.virus(p), tc[:4].decode(), f))
    s = subprocess.run([d + '/t'] + [x for c in cas for x in c[3:]], capture_output=True, text=True); print(s.stderr[:2000], end='')
    for (nom, bon, py, _, _), c in zip(cas, s.stdout.splitlines()):
        attendu = nom if bon else ''; vus = py[6:].split(',')[0], c.split(' ', 1)[1].replace('-', '', 1) if c.endswith(' -') else c.split(' ', 1)[1]
        # le même octet changé peut laisser une autre marque de la même famille : seul le nom attendu compte
        if bon and vus != (attendu, attendu) or not bon and nom in vus: fautes += 1; print('FAUTE', nom, bon, vus)
for source in sys.argv[1:]: fautes += not inv.chercher_virus(source)
print('%d marques, %d essais : %s' % (len(L), len(cas), 'tout est bon' if not fautes else '%d fautes' % fautes)); sys.exit(bool(fautes))
