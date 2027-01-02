#!/usr/bin/env python3
# executor.py : l'installeur entier, avec les vrais dossiers à côté de lui et sa vraie fenêtre, dans Executor (émulateur libre, sans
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
liste, parties, fichiers, clair = faire.paquet(os.path.join(racine, 'downloads'), 'c5')
os.makedirs(t + '/c2'); open(t + '/c2/Installer.bin', 'wb').write(macbinaire(b'Installer', liste, faire.avec_icones(faire.sit.lire_macbinary(app)[1])))
tout = {}                                                          # (dossier, nom) -> (données, ressources) ; sur le disque : le fichier, et ses ressources dans « %nom » (AppleDouble)
for d, contenu in clair:
    os.makedirs(t + '/c2/' + d)
    for typ, cre, drap, n, r, dn, a, b in contenu:
        tout[d, n] = dn, r; open('%s/c2/%s/%s' % (t, d, n), 'wb').write(dn)
        open('%s/c2/%s/%%%s' % (t, d, n), 'wb').write(struct.pack('>II16xH', 0x51607, 0x20000, 2) + struct.pack('>IIIIII', 9, 50, 32, 2, 82, len(r)) + typ + cre + struct.pack('>H22x', drap) + r)
fautes = 0
def verifier(vrai, quoi):
    global fautes
    if not vrai: fautes += 1; print('  FAUTE :', quoi)
def patienter(fini, apres=2, au_plus=40):
    # Une attente fixe (5 s) a donné deux fois, sur neuf, « tout n'est pas comme avant » : Executor n'avait pas fini de
    # retirer quand on regardait (30 et 31 déc. ; jamais en le relançant). On attend ce qui doit arriver, puis un peu.
    t = time.time()
    while not fini() and time.time() - t < au_plus: time.sleep(0.25)
    time.sleep(apres)

def lancer(): m = pilote.Mac(t + '/c2/Installer.bin', '800x600', extra=('--system', '9.0.4')); time.sleep(3); return m
def photo(m, nom):
    r = m.cmd('frame'); Image.frombytes('RGBA', (r['width'], r['height']), base64.b64decode(r['data'])).convert('RGB').save('%s/%s.png' % (photos, nom))
def fini_seul():                                                   # ouvert, puis plus touché : quitte-t-il de lui-même ?
    m = pilote.Mac(t + '/c2/Installer.bin', '800x600', extra=('--system', '9.0.4'))
    for _ in range(40):
        time.sleep(0.5)
        try: m.cmd('frame')
        except (OSError, ValueError): m.fin(); return True
    m.fin(); return False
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
    noms = dict(parties)
    for f in fichiers:
        if f[1] == 4 or f[1] & faire.POUR_68K: continue             # Tiger ; et GaiaBench_68k : cet Installer se croit sur PowerPC
        c = attendus[f[1] & 255] + '/' + f[11]; d, r = tout[noms[f[0]], f[12]]
        verifier(os.path.exists(c), 'absent : ' + f[11]); verifier(not os.path.exists(c) or open(c, 'rb').read() == d, 'données différentes : ' + f[11])
        double = attendus[f[1] & 255] + '/%' + f[11]
        verifier(not r or (os.path.exists(double) and r in open(double, 'rb').read()), 'ressources différentes : ' + f[11])
    verifier(vus(S + '/Control Panels') == ['UX fixer'], 'Power Windows encore en service')
    # l'icône du dossier (c4) : PPC ici ; invisible, de type « icon », et le dossier dit qu'il en a une
    faire.avec_icones(faire.sit.lire_macbinary(app)[1]); import icones_plateforme as ip
    ppc = ip.fichier_icone('PPC', faire.DATE)[4]; b = open(A + '/%Icon\r', 'rb').read() if os.path.exists(A + '/%Icon\r') else b''
    verifier(ppc[:16] + ppc[256:] in b[:0] + b''.join([b[i:i + 16] + b[i + 256:] for i in [b.find(ppc[:16])] if i >= 0]) and b'iconMACS' in b and struct.pack('>H', 0x4000) == b[b.find(b'iconMACS') + 8:][:2], 'l\'icône du dossier')
    print('Icône du dossier :', len(b), 'octets')
    note = S + '/Preferences/Classic Mac Tools'
    print(open(note, encoding='mac_roman', newline='').read().replace('\r', '\n') if os.path.exists(note) else 'pas de note')
    m = lancer(); photo(m, '3-relance'); m.cmd('click', x=174, y=488); patienter(lambda: not os.path.exists(note)); photo(m, '4-retire'); m.fin()
    print('Après « Tout retirer » :', vus(S + '/Control Panels'), vus('/Applications'))
    verifier(vus(S + '/Control Panels') == ['Power Windows'] and not vus('/Applications') and not os.path.exists(note), 'tout n\'est pas comme avant')
    # sans personne (c4) : il travaille dès qu'il s'ouvre, écrit son compte rendu à côté de lui, et quitte
    open(t + '/c2/Installer orders', 'w').write('install\rquit'); verifier(fini_seul(), 'sans personne : il ne quitte pas')
    r = [x for x in os.listdir(t + '/c2') if x.startswith('Installer-report')]; texte = open(t + '/c2/' + r[0], encoding='mac_roman', newline='').read().replace('\r', '\n') if r else ''
    print('Sans personne :', r, texte.split('\n')[:2], vus(S + '/Control Panels')); verifier('result = done' in texte and 'UX fixer' in vus(S + '/Control Panels'), 'sans personne : pas fait')
    os.remove(t + '/c2/' + r[0]) if r else None; open(t + '/c2/Installer orders', 'w').write('remove\rquit'); verifier(fini_seul(), 'sans personne : il ne quitte pas après le retrait')
    verifier(vus(S + '/Control Panels') == ['Power Windows'] and not vus('/Applications'), 'sans personne : pas retiré')
    verifier(not os.path.isdir(S + '/Control Panels (Disabled)') and not os.path.isdir(S + '/Kaleidoscope Schemes/Old versions'), 'un dossier vide est resté')
finally:
    if cree: shutil.rmtree('/Applications', ignore_errors=True)
    shutil.rmtree(t, ignore_errors=True)
print(fautes, 'fautes'); sys.exit(fautes != 0)
