#!/usr/bin/env python3
# essai_montre.py : UX fixer sur un 68k, dans Executor (sans ROM ; outils/banc/LISEZMOI.txt) : le menu « Language », le
# message qui remplace les cases, l'icône barrée. Executor n'est pas Mac OS : il ne remplace pas l'essai dans 8.1.
#   EXECUTOR=<build/executor> python3 ux-fixer/tests/essai_montre.py <Montre68k.bin> <UXfixer.rsrc> <dossier des photos>
# Montre68k.bin : tests/montre68k, compilé par Retro68 ; UXfixer.rsrc : fait par ux-fixer/construire.sh.
import base64, os, struct, sys, tempfile, time
ici = os.path.dirname(os.path.abspath(__file__)); R = os.path.join(ici, '..', '..')
sys.path[:0] = [os.path.join(R, 'outils'), os.path.join(R, 'outils', 'banc'), os.path.join(R, 'ux-fixer', 'outils'), ici]
import paquet_sit as ps, faire_tdb as tdb
from PIL import Image
from pilote import Mac
app, uxr, photos = sys.argv[1:4]; os.makedirs(photos, exist_ok=True)

def ressources(rf):
    do, mo = struct.unpack('>II', rf[:8]); c = rf[mo:]; tl, nl = struct.unpack('>HH', c[24:28]); r = []
    for k in range(struct.unpack('>H', c[tl:tl + 2])[0] + 1):
        t, n1, ro = struct.unpack('>4sHH', c[tl + 2 + 8 * k:tl + 10 + 8 * k])
        for j in range(n1 + 1):
            i, no, ad = struct.unpack('>hHI', c[tl + ro + 12 * j:tl + ro + 12 * j + 8]); o = do + (ad & 0xFFFFFF)
            nom = None if no == 0xFFFF else c[nl + no + 1:nl + no + 1 + c[nl + no]]
            r.append((t, i, nom, ad >> 24, rf[o + 4:o + 4 + struct.unpack('>I', rf[o:o + 4])[0]]))
    return r
def crc(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c
rf = tdb.fourche(ressources(ps.lire_macbinary(app)[1]) + [x for x in ressources(open(uxr, 'rb').read()) if x[0] != b'vers'])
h = bytearray(128); h[1] = 9; h[2:11] = b'Montre68k'; h[65:73] = b'APPL????'
struct.pack_into('>II', h, 83, 0, len(rf)); h[122] = h[123] = 129; struct.pack_into('>H', h, 124, crc(bytes(h[:124])))
t = tempfile.mkdtemp(); os.environ['HOME'] = t
open(t + '/Montre68k.bin', 'wb').write(bytes(h) + rf + bytes(-len(rf) % 128))
m = Mac(t + '/Montre68k.bin', '800x600'); time.sleep(3)
def photo(nom):
    time.sleep(0.7); r = m.cmd('frame'); i = Image.frombytes('RGBA', (r['width'], r['height']), base64.b64decode(r['data'])).convert('RGB'); i.save(os.path.join(photos, nom + '.png')); return i
photo('1-panneau')
ou = dict(x=10 + 480, y=30 + 414)
print(m.cmd('move', **ou), m.cmd('down', **ou)); photo('2-menu'); print(m.cmd('up', **ou))
m.cmd('key', name='c'); a = photo('3-message')
m.cmd('key', name='i'); b = photo('4-icone')
rouges = sum(1 for p in b.get_flattened_data() if p[0] > 180 and p[1] < 60 and p[2] < 60)
print('points rouges', rouges); vivant = m.p.poll() is None; m.cmd('key', name='q'); time.sleep(1.5); fin = m.p.poll(); m.fin()
ok = vivant and fin == 0 and rouges > 300
print('BON' if ok else 'FAUX', '(vivant %s, fin %s)' % (vivant, fin)); sys.exit(not ok)
