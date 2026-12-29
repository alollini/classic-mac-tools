#!/usr/bin/env python3
"""essai_executor.py — la vraie application GaiaBench_68k dans Executor (Mac 68k libre, sans ROM ni coprocesseur ; outils/banc/LISEZMOI.txt).
   Niveau et la Sonde 68k, puis, si Executor lui-même tombe pendant la Sonde (le 29 déc. : groupe « exceptions »), le lancement d'après, qui
   doit reprendre et sauter ce groupe. Ni monde ni images : il leur faut un 68040 complet (essai_enchainement.py 68k, et le labo).
     EXECUTOR=<.../build/executor> python3 gaiabench/Outils/essai_executor.py <GaiaBench_68k.bin> [dossier des photos]      BON, ou FAUX"""
import base64, glob, os, shutil, sys, tempfile, time
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici + '/../../outils/banc')
from pilote import Mac
from PIL import Image
app = os.path.abspath(sys.argv[1]); photos = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp()
d = tempfile.mkdtemp(); os.environ['HOME'] = d + '/home'; os.makedirs(d + '/home'); os.makedirs(d + '/app'); shutil.copy(app, d + '/app/GaiaBench_68k.bin')
def journal():
    j = glob.glob(d + '/app/68k*'); return open(j[0], 'rb').read().decode('latin-1').replace('\r', '\n') if j else ''
def passage(n):
    m = Mac(d + '/app/GaiaBench_68k.bin', '800x600'); time.sleep(4)
    def photo(nom):
        r = m.cmd('frame'); Image.frombytes('RGBA', (r['width'], r['height']), base64.b64decode(r['data'])).convert('RGB').save('%s/%d-%s.png' % (photos, n, nom))
    photo('lancement'); m.cmd('key', name='Return'); t = time.time(); code = None
    while time.time() - t < 240 and m.p.poll() is None:
        time.sleep(2)
        if '\n# done\n' in journal(): time.sleep(2); photo('fini'); m.cmd('key', name='q'); time.sleep(3); break
    code = m.p.poll(); m.fin(); return code
code = passage(1); print('premier passage : code', code)
if os.path.exists(d + '/app/Gaia etat 68k.txt'): print('Executor est tombe : on relance'); code = passage(2); print('second passage : code', code)
j = journal(); r = {l[:15].strip(): l[17:].strip() for l in j.split('\n') if l[15:17] == ': '}
print(r.get('NIVEAU')); print(r.get('SONDE 68K'))
ok = code == 0 and 'fait en' in r.get('NIVEAU', '') and '1 justes, 0 fausse' in r['NIVEAU'] and '11685 cas, 0 instable' in r.get('SONDE 68K', '') and 'etape 4 sur 4' in j and not glob.glob(d + '/app/*etat*')
print('BON' if ok else 'FAUX'); print('photos :', photos); sys.exit(not ok)
