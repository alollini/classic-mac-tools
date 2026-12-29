#!/usr/bin/env python3
# publication.py - prépare la publication GitHub (« release ») : DEUX fichiers,
#   classic-mac-tools.sit   l'installeur, avec tous les outils de Mac OS 8 et 9, et
#                           Classic propre à côté de lui (outils/faire_installeur.py) ;
#   Convertir-WebP-vN.zip   pour macOS et Linux, à part.
# Fabrique aussi notes.md (texte de la publication) et etiquette.txt (nom de la version).
# Les outils sont ceux de downloads/, octet pour octet : Plume, PlumeWeb et Iconizer se
# compilent avec les Universal Interfaces d'Apple, que l'on n'a pas le droit de mettre ici.
# Usage : python3 -I outils/publication.py <downloads> <sortie> [--publier]
# --publier : refuse une archive que personne n'a encore essayée dans un vrai Mac OS
# (installeur/ESSAIS.txt).
import hashlib, importlib.util, os, re, shutil, sys

src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
ici = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('faire_installeur', os.path.join(ici, 'faire_installeur.py'))
inst = importlib.util.module_from_spec(spec)
spec.loader.exec_module(inst)

chemin, numero, parties, fichiers = inst.faire(src, out)
sortie = os.path.join(out, 'classic-mac-tools.sit')
os.replace(chemin, sortie)
webp = inst.trouver(src, r'Convertir-WebP-v\d+\.zip')
with open(os.path.join(src, webp), 'rb') as f:
    if f.read(2) != b'PK': sys.exit('%s : ce n\'est pas un zip' % webp)
shutil.copyfile(os.path.join(src, webp), os.path.join(out, webp))

def sha(p):
    with open(p, 'rb') as f: return hashlib.sha256(f.read()).hexdigest()
empreinte = sha(sortie)
essais = open(os.path.join(ici, '..', 'installeur', 'ESSAIS.txt'), encoding='utf-8').read()
essaye = re.search(r'^bon %s\b' % empreinte, essais, re.M)
if '--publier' in sys.argv[3:] and not essaye:
    sys.exit('PAS PUBLIÉ : classic-mac-tools.sit (%s, SHA-256 %s) n\'a pas encore tourné dans un vrai Mac OS (installeur/ESSAIS.txt).' % (numero, empreinte))

titre = 'Classic Mac Tools %s' % numero
noms = dict(parties)
notes = '''**%s**

For Mac OS 9 (SheepShaver, ShapeShiftShaver) and Classic in Mac OS X Tiger: one file, `classic-mac-tools.sit`. Open it with StuffIt Expander **on the Mac**, then open **Installer**: it knows the system, puts each tool where it belongs, and says why a tool does not suit this Mac. Nothing is overwritten or deleted; "Remove All" puts everything back.

Tried on Mac OS 9.0.4 and in Classic 9.2.2. **Mac OS 8.1: not yet.** There the installer stops at System Folder Cleaner with a message, and nothing is lost; c2 will correct it.

| | |
|---|---|
| %s | windows move with their contents; bottom-right corner: show the desktop. Takes the place of Power Windows (PowerPC, 8.5 or later) |
| %s | Claude on Mac OS 9: chat, translation, rewriting, text-mode web, images (PowerPC, 8.5 or later) |
| %s | a light web browser for today's sites, no JavaScript; a trial (PowerPC, 8.5 or later) |
| %s | droplet: icons for pictures, WebP to JPG or PNG, Mac OS 9 names (PowerPC, Mac OS 9) |
| %s | what the System Folder lacks or has damaged; repairs, sets needless drivers aside (68k and PowerPC) |
| %s | a scheme for Kaleidoscope 2: quiet grey Platinum |
| %s | first aid for Classic, also beside the installer: open `Classic propre.term` in Tiger when Classic no longer starts (in French) |

For modern macOS and Linux, apart: `%s`, WebP and AVIF to JPG or PNG.

The installer, System Folder Cleaner and Classic propre are under the GNU GPL 2 or later, the other tools under the MIT licence.

SHA-256 of `classic-mac-tools.sit`: `%s`
''' % (titre, *('**%s**' % noms[c] for c in ('uxfx', 'plum', 'plwb', 'icnz', 'clea', 'grey', 'clpr')), webp, empreinte)
with open(os.path.join(out, 'notes.md'), 'w', encoding='utf-8') as f: f.write(notes)
with open(os.path.join(out, 'etiquette.txt'), 'w', encoding='utf-8') as f: f.write('%s\n%s\n' % (numero, titre))
print('%s\n%s\n%9d  classic-mac-tools.sit  SHA-256 %s%s\n%9d  %s' % (numero, titre, os.path.getsize(sortie), empreinte,
    '' if essaye else '  (pas encore essayé dans un vrai Mac OS)', os.path.getsize(os.path.join(out, webp)), webp))
