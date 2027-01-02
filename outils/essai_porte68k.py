#!/usr/bin/env python3
# essai_porte68k.py : ce que dit chaque application PowerPC sur un 68k (porte68k.py), dans Executor (outils/banc/LISEZMOI.txt). Executor sait
# aussi le PowerPC : la ressource 'cfrg' est ôtée de la copie essayée, pour qu'il prenne le chemin d'un 68k, et la mémoire demandée ramenée à 1 Mo. Photo de chaque alerte ; Retour la ferme.
#   EXECUTOR=<build/executor> python3 outils/essai_porte68k.py <dossier des photos> <archive.sit ou .bin> [...]
import base64, os, struct, sys, tempfile, time
ici = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [ici, os.path.join(ici, 'banc')]
import paquet_sit as sit, porte68k as p, importlib.util
from PIL import Image
from pilote import Mac
s = importlib.util.spec_from_file_location('faire', os.path.join(ici, 'faire_installeur.py')); faire = importlib.util.module_from_spec(s); s.loader.exec_module(faire)
photos = sys.argv[1]; os.makedirs(photos, exist_ok=True); fautes = 0
apps = []
for a in sys.argv[2:]:
    if a.endswith('.bin'): apps.append((os.path.basename(a)[:-4], sit.lire_macbinary(a)[1]))
    else: apps += [(n, f[3]) for n, f in faire.lire_sit(a).items() if f[0] == b'APPL' and any(r[0] == b'cfrg' for r in p.lire(f[3]))]
for nom, rf in apps:
    res = [(*r[:4], r[4][:2] + struct.pack('>II', 1 << 20, 1 << 20)) if r[0] == b'SIZE' else r for r in p.lire(rf) if r[0] != b'cfrg']; r = p.ecrire(res); h = bytearray(128); n = nom.encode('mac_roman'); c = 0
    h[1] = len(n); h[2:2 + len(n)] = n; h[65:73] = b'APPL????'; struct.pack_into('>II', h, 83, 0, len(r)); h[122] = h[123] = 129
    for b in h[:124]:
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    struct.pack_into('>H', h, 124, c); t = tempfile.mkdtemp(); os.environ['HOME'] = t; open(t + '/a.bin', 'wb').write(bytes(h) + r + bytes(-len(r) % 128))
    m = Mac(t + '/a.bin', '640x480'); time.sleep(3); f = m.cmd('frame')
    i = Image.frombytes('RGBA', (f['width'], f['height']), base64.b64decode(f['data'])).convert('RGB'); i.save(os.path.join(photos, nom + '.png'))
    vivant = m.p.poll() is None; blancs = sum(1 for q in i.crop((120, 60, 520, 260)).get_flattened_data() if q == (255, 255, 255)); m.cmd('key', name='Return'); time.sleep(1.5); fin = m.p.poll(); m.fin()
    ok = vivant and blancs > 25000 and fin == 0; fautes += not ok
    print('%s : %s (alerte %s, sortie %s)' % ('ok' if ok else 'FAUX', nom, blancs, fin))
print('FAUX' if fautes or not apps else 'BON'); sys.exit(bool(fautes or not apps))
