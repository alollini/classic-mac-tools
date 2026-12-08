#!/usr/bin/env python3
# publication.py - prépare une publication GitHub (« release ») à partir des
# archives testées du dossier downloads/ : Plume dNN.sit, Iconizer dN.sit,
# Convertir-WebP-vN.zip, Alex grey vN.sit (thèmes Kaleidoscope).
# Fabrique, dans le dossier de sortie :
#   - ces quatre fichiers, tels quels (mêmes octets que ceux essayés sur les Mac) ;
#   - un zip qui les réunit, avec un « Lisez-moi - Read me.txt » ;
#   - notes.md (texte de la publication) et etiquette.txt (nom de la version).
# Pourquoi les archives de downloads/ et pas une compilation dans le nuage :
# Plume et Iconizer se compilent avec les Universal Interfaces d'Apple, que
# l'on n'a pas le droit de redistribuer ; les archives publiées sont donc
# celles qui ont été compilées, puis essayées sous SheepShaver et sur G4/G5.
# Usage : python3 -I outils/publication.py <downloads> <sortie>
import hashlib, os, re, sys, zipfile

src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
noms = sorted(os.listdir(src))

def trouver(motif):
    t = [n for n in noms if re.fullmatch(motif, n)]
    if len(t) != 1:
        sys.exit('downloads/ : il faut exactement un fichier « %s » (trouvés : %s)' % (motif, t))
    return t[0]

plume = trouver(r'Plume d(\d+)\.sit')
iconizer = trouver(r'Iconizer d(\d+)\.sit')
webp = trouver(r'Convertir-WebP-v(\d+)\.zip')
grey = trouver(r'Alex grey v(\d+)\.sit')
vp = re.match(r'Plume (d\d+)', plume).group(1)
vi = re.match(r'Iconizer (d\d+)', iconizer).group(1)
vw = re.match(r'Convertir-WebP-(v\d+)', webp).group(1)
vg = re.match(r'Alex grey (v\d+)', grey).group(1)
etiquette = 'plume-%s_iconizer-%s_webp-%s_alexgrey-%s' % (vp, vi, vw, vg)
titre = 'Plume %s, Iconizer %s, Convertir WebP %s, Alex grey %s' % (vp, vi, vw, vg)

def lire(n):
    with open(os.path.join(src, n), 'rb') as f:
        return f.read()

fichiers = [(n, lire(n)) for n in (plume, iconizer, webp, grey)]
for n, b in fichiers:
    if n.endswith('.sit') and not (b.startswith(b'SIT!') or b[10:14] == b'rLau'):
        sys.exit('%s : ce n\'est pas une archive StuffIt' % n)
    if n.endswith('.zip') and not b.startswith(b'PK'):
        sys.exit('%s : ce n\'est pas un zip' % n)
    with open(os.path.join(out, n), 'wb') as f:
        f.write(b)

empreintes = '\n'.join('  %s  %s' % (hashlib.sha256(b).hexdigest(), n) for n, b in fichiers)

lisez = '''CLASSIC MAC TOOLS - %s
https://github.com/alollini/classic-mac-tools

%s   Mac OS 8.5 a 9.2.2, Classic (PowerPC), SheepShaver
               Claude sur Mac OS 9 : chat, traduction, reformulation,
               web en texte, images. / Claude on Mac OS 9.
%s   Mac OS 9.0.4 a 9.2.2, Classic (PowerPC), SheepShaver
               Droplet : icones 32 x 32, WebP -> JPG/PNG, noms Mac OS 9.
%s   macOS (Apple Silicon, Intel) et Linux
               Droplet et script : WebP/AVIF -> JPG ou PNG.
%s   Kaleidoscope 2.x, Mac OS 9 (essaye sur 9.0.4)
               Theme Platinum gris, sans rayures, propre des le demarrage,
               18 couleurs d'accent. / Grey Platinum scheme, 18 accents.

Les .sit s'ouvrent avec StuffIt Expander (Mac OS 9, Classic, Tiger) :
ils gardent les fourches de ressources des applications. Chaque archive
contient son mode d'emploi (francais et anglais).
The .sit files open with StuffIt Expander (Mac OS 9, Classic, Tiger):
they keep the applications' resource forks. Each archive holds its guide.

Plume et Iconizer sont des applications PowerPC (pas 68k).
Plume and Iconizer are PowerPC applications (not 68k).

SHA-256
%s
''' % (titre, plume.ljust(14), iconizer.ljust(14), webp.ljust(14), grey.ljust(14), empreintes)

nom_zip = 'Classic Mac Tools - %s.zip' % titre
with zipfile.ZipFile(os.path.join(out, nom_zip), 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for n, b in fichiers:
        z.writestr('Classic Mac Tools/' + n, b, compress_type=zipfile.ZIP_STORED if n.endswith('.zip') else zipfile.ZIP_DEFLATED)
    z.writestr('Classic Mac Tools/Lisez-moi - Read me.txt', lisez)

notes = '''**%s**

| | |
|---|---|
| `%s` | Claude on Mac OS 9 (8.5 to 9.2.2, Classic, SheepShaver): chat, translation, rewriting, text-mode web, images |
| `%s` | Mac OS 9 droplet: 32 x 32 custom icons, WebP to JPG/PNG, Mac OS 9 names |
| `%s` | macOS and Linux: WebP/AVIF to JPG or PNG |
| `%s` | Kaleidoscope 2 scheme for Mac OS 9: quiet grey Platinum, no stripes, plain scroll thumbs, clean from startup, all 18 accent colours (Sapphire recommended), optional green arrow |
| `%s` | all four together, with a short read-me |

Plume and Iconizer are **PowerPC** applications. Open the `.sit` archives with StuffIt Expander (Mac OS 9, Classic or Tiger) so the resource forks survive. Each archive contains its guide in French and English (Alex grey: a Read Me in English).

Alex grey is drawn entirely by `alex-grey/faire_alex_grey.py` (nothing copied from Kaleidoscope); the workflow checks that the published archive holds exactly what that script makes.

How these files were made: Plume and Iconizer are compiled with [Retro68](https://github.com/autc04/Retro68) and Apple's Universal Interfaces 3.4.2, which cannot be redistributed, so they are not rebuilt on GitHub's servers: the archives here are the ones compiled and tested on SheepShaver and on G4/G5 Macs (same bytes as in `downloads/`). Before publishing, this workflow runs the Linux test suites of all three tools.

SHA-256:
```
%s
```
''' % (titre, plume, iconizer, webp, grey, nom_zip, empreintes)

with open(os.path.join(out, 'notes.md'), 'w') as f:
    f.write(notes)
with open(os.path.join(out, 'etiquette.txt'), 'w') as f:
    f.write(etiquette + '\n' + titre + '\n')
print(etiquette)
print(titre)
for n in sorted(os.listdir(out)):
    print('  %8d  %s' % (os.path.getsize(os.path.join(out, n)), n))
