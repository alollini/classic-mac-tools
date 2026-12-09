#!/usr/bin/env python3
# publication.py - prépare une publication GitHub (« release ») à partir des
# archives testées du dossier downloads/ : Plume dNN.sit, Iconizer dN.sit,
# Convertir-WebP-vN.zip, Alex grey.sit (thème Kaleidoscope, version finale :
# pas de numéro), UX fixer dN.sit (tableau de bord), Super alias dN.sit
# (icônes qui connectent un volume AppleShare).
# Fabrique, dans le dossier de sortie :
#   - ces six fichiers, tels quels (mêmes octets que ceux essayés sur les Mac) ;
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
grey = trouver(r'Alex grey\.sit')
ux = trouver(r'UX fixer d(\d+)\.sit')
sa = trouver(r'Super alias d(\d+)\.sit')
vp = re.match(r'Plume (d\d+)', plume).group(1)
vi = re.match(r'Iconizer (d\d+)', iconizer).group(1)
vw = re.match(r'Convertir-WebP-(v\d+)', webp).group(1)
vu = re.match(r'UX fixer (d\d+)', ux).group(1)
vs = re.match(r'Super alias (d\d+)', sa).group(1)
etiquette = 'plume-%s_iconizer-%s_webp-%s_alexgrey_uxfixer-%s_superalias-%s' % (vp, vi, vw, vu, vs)
titre = 'Plume %s, Iconizer %s, Convertir WebP %s, Alex grey, UX fixer %s, Super alias %s' % (vp, vi, vw, vu, vs)

def lire(n):
    with open(os.path.join(src, n), 'rb') as f:
        return f.read()

fichiers = [(n, lire(n)) for n in (plume, iconizer, webp, grey, ux, sa)]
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
%s   Mac OS 8.5 a 9.2.2, Classic (PowerPC), SheepShaver
               Tableau de bord : deplacer les fenetres avec leur contenu
               (version d'essai). / Control panel: live window dragging.
%s   Mac OS 9 (PowerPC), SheepShaver
               Une icone qui connecte un volume AppleShare par TCP/IP, nom
               et mot de passe chiffres (version d'essai). / One-click
               AppleShare volume over TCP/IP, encrypted login.

Les .sit s'ouvrent avec StuffIt Expander (Mac OS 9, Classic, Tiger) :
ils gardent les fourches de ressources des applications. Chaque archive
contient son mode d'emploi (francais et anglais).
The .sit files open with StuffIt Expander (Mac OS 9, Classic, Tiger):
they keep the applications' resource forks. Each archive holds its guide.

Plume, Iconizer, UX fixer et Super alias sont pour PowerPC (pas 68k).
Plume, Iconizer, UX fixer and Super alias are for PowerPC (not 68k).

SHA-256
%s
''' % (titre, plume.ljust(14), iconizer.ljust(14), webp.ljust(14), grey.ljust(14), ux.ljust(14), sa.ljust(14), empreintes)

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
| `%s` | Mac OS 9 control panel (PowerPC, test version): windows move with their contents instead of the grey outline |
| `%s` | Mac OS 9 application (PowerPC, test version): makes icons that mount an AppleShare volume over TCP/IP in one double-click, login encrypted with a key that stays on the Mac |
| `%s` | all six together, with a short read-me |

Plume, Iconizer, UX fixer and Super alias are for **PowerPC**. Open the `.sit` archives with StuffIt Expander (Mac OS 9, Classic or Tiger) so the resource forks survive. Each archive contains its guide (Plume, Iconizer: French and English; Alex grey: English; UX fixer, Super alias: French).

Alex grey is drawn entirely by `alex-grey/faire_alex_grey.py` (nothing copied from Kaleidoscope); the workflow checks that the published archive holds exactly what that script makes.

How these files were made: Plume and Iconizer are compiled with [Retro68](https://github.com/autc04/Retro68) and Apple's Universal Interfaces 3.4.2, which cannot be redistributed, so they are not rebuilt on GitHub's servers: the archives here are the ones compiled and tested on SheepShaver and on G4/G5 Macs (same bytes as in `downloads/`). UX fixer and Super alias are compiled with Retro68 and the open-source Multiversal Interfaces; their resources are assembled by `ux-fixer/outils/faire_tdb.py` and `super-alias/outils/faire_super_alias.py`, and the workflow checks each published archive against its script (Super alias also runs whole on a simulated Mac). Before publishing, this workflow runs the Linux test suites of all the tools.

SHA-256:
```
%s
```
''' % (titre, plume, iconizer, webp, grey, ux, sa, nom_zip, empreintes)

with open(os.path.join(out, 'notes.md'), 'w') as f:
    f.write(notes)
with open(os.path.join(out, 'etiquette.txt'), 'w') as f:
    f.write(etiquette + '\n' + titre + '\n')
print(etiquette)
print(titre)
for n in sorted(os.listdir(out)):
    print('  %8d  %s' % (os.path.getsize(os.path.join(out, n)), n))
