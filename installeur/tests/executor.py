#!/usr/bin/env python3
# executor.py : l'installeur entier, avec son vrai paquet et sa vraie fenêtre, dans Executor (émulateur libre, sans
# ROM ; outils/banc/pilote.py). Executor n'est pas Mac OS : il montre la fenêtre et fait vivre les vrais appels du
# 68k ; il ne remplace ni 8.1, ni 9.0.4, ni Classic (labos de SSS et de PP).
#
#   EXECUTOR=<executor/build/executor> python3 installeur/tests/executor.py <Installer.bin> <dossier des photos>
#
# Installer.bin : compilé avec -DFEINT_PPC (Executor se dit 68k) et, pour les photos en français, -DFRANCAIS=1.
# Le disque d'Executor est la racine de Linux : l'essai crée /Applications, et l'enlève s'il l'a créé.
import base64, importlib.util, os, shutil, struct, sys, tempfile, time
ici = os.path.dirname(os.path.abspath(__file__)); racine = os.path.join(ici, '..', '..')
def module(n, c):
    s = importlib.util.spec_from_file_location(n, os.path.join(racine, c)); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); return m
faire = module('faire', 'outils/faire_installeur.py')
from PIL import Image

def crc(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xffff
    return c
def macbinaire(nom, donnees, r):
    h = bytearray(128); h[1] = len(nom); h[2:2 + len(nom)] = nom; h[65:73] = b'APPLCMTi'; h[73] = 0x20
    struct.pack_into('>IIII', h, 83, len(donnees), len(r), faire.DATE, faire.DATE); h[122] = h[123] = 129; struct.pack_into('>H', h, 124, crc(bytes(h[:124])))
    return b''.join(x + bytes(-len(x) % 128) for x in (bytes(h), donnees, r))

app, photos = sys.argv[1], sys.argv[2]; os.makedirs(photos, exist_ok=True)
t = tempfile.mkdtemp(); os.environ['HOME'] = t; S = t + '/.executor/System Folder'
pilote = module('pilote', 'outils/banc/pilote.py')
donnees, parties, fichiers = faire.paquet(os.path.join(racine, 'downloads'), 'c2')
open(t + '/Installer.bin', 'wb').write(macbinaire(b'Installer', donnees, faire.sit.lire_macbinary(app)[1]))
fautes, debut = 0, 40 + 36 * len(parties) + 76 * len(fichiers)     # debut : où commencent les fourches dans le paquet
def verifier(vrai, quoi):
    global fautes
    if not vrai: fautes += 1; print('  FAUTE :', quoi)
def lancer(): m = pilote.Mac(t + '/Installer.bin', '800x600', extra=('--system', '9.0.4')); time.sleep(3); return m
def photo(m, nom):
    r = m.cmd('frame'); Image.frombytes('RGBA', (r['width'], r['height']), base64.b64decode(r['data'])).convert('RGB').save('%s/%s.png' % (photos, nom))
def vus(d): return sorted(n for n in os.listdir(d) if n[0] not in '%.') if os.path.isdir(d) else []
cree = not os.path.exists('/Applications')
try:
    m = lancer(); m.fin()                                   # la première fois, Executor déballe son Dossier Système
    for d in ('Control Panels', 'Extensions', 'Kaleidoscope Schemes'): os.makedirs(S + '/' + d, exist_ok=True)
    os.makedirs('/Applications', exist_ok=True)
    open(S + '/Control Panels/Power Windows', 'w').write('x')
    m = lancer(); photo(m, '1-au-lancement'); m.cmd('key', name='Return'); time.sleep(8); photo(m, '2-installe'); m.fin()
    A = '/Applications/Classic Mac Tools'
    print('Tableaux de bord :', vus(S + '/Control Panels')); print('Désactivés :', vus(S + '/Control Panels (Disabled)')); print('Thèmes :', vus(S + '/Kaleidoscope Schemes'))
    print('Classic Mac Tools :', vus(A)); print('Guides :', vus(A + '/Guides'))
    attendus = {0: S + '/Control Panels', 1: A, 2: A + '/Guides', 3: S + '/Kaleidoscope Schemes'}
    for f in fichiers:
        if f[1] == 4: continue
        c = attendus[f[1]] + '/' + f[12]; a = debut + f[9]; d = donnees[a:a + f[5]]
        verifier(os.path.exists(c), 'absent : ' + f[12]); verifier(not os.path.exists(c) or open(c, 'rb').read() == d, 'données différentes : ' + f[12])
        r = donnees[a + f[5]:a + f[5] + f[6]]; double = attendus[f[1]] + '/%' + f[12]
        verifier(not r or (os.path.exists(double) and r in open(double, 'rb').read()), 'ressources différentes : ' + f[12])
    verifier(vus(S + '/Control Panels') == ['UX fixer'], 'Power Windows encore en service')
    note = S + '/Preferences/Classic Mac Tools'
    print(open(note, encoding='mac_roman', newline='').read().replace('\r', '\n') if os.path.exists(note) else 'pas de note')
    m = lancer(); photo(m, '3-relance'); m.cmd('click', x=174, y=456); time.sleep(5); photo(m, '4-retire'); m.fin()
    print('Après « Tout retirer » :', vus(S + '/Control Panels'), vus('/Applications'))
    verifier(vus(S + '/Control Panels') == ['Power Windows'] and not vus('/Applications') and not os.path.exists(note), 'tout n\'est pas comme avant')
    verifier(not os.path.isdir(S + '/Control Panels (Disabled)') and not os.path.isdir(S + '/Kaleidoscope Schemes/Old versions'), 'un dossier vide est resté')
finally:
    if cree: shutil.rmtree('/Applications', ignore_errors=True)
    shutil.rmtree(t, ignore_errors=True)
print(fautes, 'fautes'); sys.exit(fautes != 0)
