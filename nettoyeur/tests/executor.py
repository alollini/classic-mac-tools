#!/usr/bin/env python3
# executor.py : le nettoyeur dans Executor (outils/banc/LISEZMOI.txt) : il s'ouvre en anglais, son menu Language passe tout en français, et il
# s'en souvient à l'ouverture suivante. Executor n'est pas Mac OS : les labos font le reste.
#   EXECUTOR=<build/executor> python3 nettoyeur/tests/executor.py <SystemFolderCleaner.bin> <dossier des photos>
import base64, glob, os, sys, tempfile, time
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici + '/../../outils/banc')
app, photos = os.path.abspath(sys.argv[1]), sys.argv[2]; os.makedirs(photos, exist_ok=True)
H = tempfile.mkdtemp(); os.environ['HOME'] = H; S = H + '/.executor/System Folder'
from pilote import Mac
from PIL import Image
def ouvrir(): m = Mac(app, '800x600', extra=('--system', '8.1')); time.sleep(3); return m
def photo(m, nom):
    time.sleep(0.7); r = m.cmd('frame'); i = Image.frombytes('RGBA', (r['width'], r['height']), base64.b64decode(r['data'])).convert('RGB'); i.save('%s/%s.png' % (photos, nom)); return i
ouvrir().fin()                                                 # Executor crée son Dossier Système
for d in ('Extensions', 'Control Panels', 'Preferences'): os.makedirs(S + '/' + d, exist_ok=True)
for n in ('USB Support', 'HID Library', 'Speech Manager', 'AppleShare'): open(S + '/Extensions/' + n, 'w').write('x')
m = ouvrir(); a = photo(m, '1-anglais')
m.cmd('move', x=130, y=10); m.cmd('down', x=130, y=10); photo(m, '2-menu'); m.cmd('move', x=130, y=42); time.sleep(0.4); m.cmd('up', x=130, y=42); b = photo(m, '3-francais')
m.cmd('key', name='q', modifiers=['command']); time.sleep(1); m.fin()
f = [x for x in glob.glob(S + '/Preferences/*language') if '/%' not in x]; lettre = open(f[0]).read() if f else None
m = ouvrir(); c = photo(m, '4-encore'); m.fin()
print('choix gardé :', f, lettre); ok = lettre == 'F' and a.tobytes() != b.tobytes() and b.crop((0, 0, 400, 20)).tobytes() == c.crop((0, 0, 400, 20)).tobytes()
print('BON' if ok else 'FAUX'); sys.exit(not ok)
