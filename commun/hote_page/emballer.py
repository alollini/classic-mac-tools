#!/usr/bin/env python3
# emballer.py DOSSIER_DES_PROGRAMMES SORTIE.zip [Plume signé par Mozilla.xpi] : l'archive « Plume pour Firefox », toujours les mêmes octets.
# DOSSIER : relais-linux-intel, relais-linux-arm, relais-mac-intel, relais-mac-arm. Compilés d'ici, sans rien d'autre que zig
# (python3 -m pip install ziglang ; il porte les bibliothèques de chaque système) :
#   emballer.py --compiler DOSSIER
import io, os, subprocess, sys, zipfile
ici = os.path.dirname(os.path.abspath(__file__)); D = (2026, 12, 31, 12, 0, 0)
CIBLES = {'relais-linux-intel': 'x86_64-linux-musl', 'relais-linux-arm': 'aarch64-linux-musl', 'relais-mac-intel': 'x86_64-macos.11.0', 'relais-mac-arm': 'aarch64-macos.11.0'}
if sys.argv[1] == '--compiler':
    os.makedirs(sys.argv[2], exist_ok=True)
    for n, c in CIBLES.items(): subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target', c, '-Os', '-s', '-Wall', '-Wextra', '-o', os.path.join(sys.argv[2], n), ici + '/relais.c'], check=True)
    sys.exit()
def mettre(z, nom, d, mode=0o644):
    i = zipfile.ZipInfo(nom, D); i.external_attr = (0o100000 | mode) << 16; i.create_system = 3; i.compress_type = zipfile.ZIP_DEFLATED; z.writestr(i, d)
lire = lambda f: open(f, 'rb').read()
x = io.BytesIO()
with zipfile.ZipFile(x, 'w') as z:
    for n in ('manifest.json', 'fond.js', 'page.js'): mettre(z, n, lire(ici + '/extension/' + n))
with zipfile.ZipFile(sys.argv[2], 'w') as z:
    R = 'Plume pour Firefox/'
    mettre(z, R + 'LISEZMOI.txt', lire(ici + '/LISEZMOI.txt')); mettre(z, R + 'installer.sh', lire(ici + '/installer.sh'), 0o755)
    mettre(z, R + 'Plume.xpi', lire(sys.argv[3]) if len(sys.argv) > 3 else x.getvalue()); mettre(z, R + 'pour-tous.sh', lire(ici + '/pour-tous.sh'), 0o755); mettre(z, R + 'programmes/relais.c', lire(ici + '/relais.c'))
    for n in CIBLES: mettre(z, R + 'programmes/' + n, lire(os.path.join(sys.argv[1], n)), 0o755)
print(sys.argv[2], os.path.getsize(sys.argv[2]), 'octets')
