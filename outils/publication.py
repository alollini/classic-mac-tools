#!/usr/bin/env python3
# publication.py - prépare la publication GitHub (« release ») : UNE seule
# archive, classic-mac-tools.sit, qui réunit les archives testées du dossier
# downloads/ : Plume dNN.sit, PlumeWeb bN.sit, Iconizer dN.sit, Alex grey.sit,
# UX fixer dN.sit et Convertir-WebP-vN.zip (macOS, Linux), plus un « Lisez-moi
# - Read me.txt ».
# Fabrique, dans le dossier de sortie : classic-mac-tools.sit, notes.md (texte
# de la publication) et etiquette.txt (nom de la version).
# Les archives sont mises telles quelles (mêmes octets que ceux essayés sur
# les Mac) : StuffIt Expander ouvre l'archive, puis celles qu'elle contient.
# Pourquoi les archives de downloads/ et pas une compilation dans le nuage :
# Plume, PlumeWeb et Iconizer se compilent avec les Universal Interfaces
# d'Apple, que l'on n'a pas le droit de redistribuer.
# Usage : python3 -I outils/publication.py <downloads> <sortie>
import hashlib, importlib.util, os, re, sys

src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
noms = sorted(os.listdir(src))
ici = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('paquet_sit', os.path.join(ici, 'paquet_sit.py'))
sit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sit)

def trouver(motif):
    t = [n for n in noms if re.fullmatch(motif, n)]
    if len(t) != 1:
        sys.exit('downloads/ : il faut exactement un fichier « %s » (trouvés : %s)' % (motif, t))
    return t[0]

plume = trouver(r'Plume d(\d+)\.sit')
web = trouver(r'PlumeWeb b(\d+)\.sit')
iconizer = trouver(r'Iconizer d(\d+)\.sit')
webp = trouver(r'Convertir-WebP-v(\d+)\.zip')
grey = trouver(r'Alex grey\.sit')
ux = trouver(r'UX fixer d(\d+)\.sit')
vp = re.match(r'Plume (d\d+)', plume).group(1)
vb = re.match(r'PlumeWeb (b\d+)', web).group(1)
vi = re.match(r'Iconizer (d\d+)', iconizer).group(1)
vw = re.match(r'Convertir-WebP-(v\d+)', webp).group(1)
vu = re.match(r'UX fixer (d\d+)', ux).group(1)
etiquette = 'plume-%s_plumeweb-%s_iconizer-%s_webp-%s_alexgrey_uxfixer-%s' % (vp, vb, vi, vw, vu)
titre = 'Plume %s, PlumeWeb %s, Iconizer %s, Convertir WebP %s, Alex grey, UX fixer %s' % (vp, vb, vi, vw, vu)

def lire(n):
    with open(os.path.join(src, n), 'rb') as f:
        return f.read()

fichiers = [(n, lire(n)) for n in (plume, web, iconizer, webp, grey, ux)]
for n, b in fichiers:
    if n.endswith('.sit') and not (b.startswith(b'SIT!') or b[10:14] == b'rLau'):
        sys.exit('%s : ce n\'est pas une archive StuffIt' % n)
    if n.endswith('.zip') and not b.startswith(b'PK'):
        sys.exit('%s : ce n\'est pas un zip' % n)

empreintes = '\n'.join('  %s  %s' % (hashlib.sha256(b).hexdigest(), n) for n, b in fichiers)

# ASCII pur : le Lisez-moi est lu par SimpleText (MacRoman, retours chariot).
lisez = '''CLASSIC MAC TOOLS - %s
https://github.com/alollini/classic-mac-tools

Ouvrir cette archive avec StuffIt Expander (Mac OS 9, Classic, Tiger), puis
ouvrir celle des outils voulus : elles gardent les fourches de ressources.
Open this archive with StuffIt Expander (Mac OS 9, Classic, Tiger), then
open the ones you want: they keep the resource forks.

%s Mac OS 8.5 a 9.2.2, Classic (PowerPC), SheepShaver
               Claude sur Mac OS 9 : chat, traduction, reformulation,
               web en texte, images. / Claude on Mac OS 9.
%s Mac OS 8.5 a 9.2.2, Classic (PowerPC), SheepShaver
               Navigateur leger, sans JavaScript (version d'essai).
               / A light web browser, no JavaScript (trial version).
%s Mac OS 9.0.4 a 9.2.2, Classic (PowerPC), SheepShaver
               Droplet : icones 32 x 32, WebP -> JPG/PNG, noms Mac OS 9.
%s macOS (Apple Silicon, Intel) et Linux
               Droplet et script : WebP/AVIF -> JPG ou PNG.
%s Kaleidoscope 2.x, Mac OS 9 (essaye sur 9.0.4)
               Theme Platinum gris, sans rayures, 18 couleurs d'accent.
               / Grey Platinum scheme, 18 accents.
%s Mac OS 8.5 a 9.2.2, Classic (PowerPC), SheepShaver
               Tableau de bord : deplacer les fenetres avec leur contenu
               (remplace Power Windows).
               / Control panel: live window dragging (replaces Power Windows).

Plume, PlumeWeb, Iconizer et UX fixer sont pour PowerPC (pas 68k).
Plume, PlumeWeb, Iconizer and UX fixer are for PowerPC (not 68k).
Chaque archive contient son mode d'emploi. / Each archive holds its guide.

SHA-256
%s
''' % (titre, plume.ljust(14), web.ljust(14), iconizer.ljust(14), webp.ljust(14), grey.ljust(14), ux.ljust(14), empreintes)

elements = [(b'TEXT', b'ttxt', 0, 'Lisez-moi - Read me.txt', b'',
             lisez.replace('\n', '\r').encode('mac_roman'))]
for n, b in fichiers:
    typ, cre = (b'ZIP ', b'SIT!') if n.endswith('.zip') else (b'SIT!', b'SIT!')
    elements.append((typ, cre, 0, n, b'', b))
sortie = os.path.join(out, 'classic-mac-tools.sit')
sit.archive(sortie, 'Classic Mac Tools', elements)
with open(sortie, 'rb') as f:
    empreinte_totale = hashlib.sha256(f.read()).hexdigest()

notes = '''**%s**

One archive, `classic-mac-tools.sit`. Open it with StuffIt Expander (Mac OS 9, Classic or Tiger), then open the archive of the tool you want (so the resource forks survive). It holds:

| | |
|---|---|
| `%s` | Claude on Mac OS 9 (8.5 to 9.2.2, Classic, SheepShaver): chat, translation, rewriting, text-mode web, images; pictures can be dragged to the Finder |
| `%s` | A light web browser for Mac OS 9 (8.5 to 9.2.2, Classic, SheepShaver): today's sites over https, laid out again in the system's fonts, no JavaScript, tabs kept on disk, pictures dragged to the desktop ready for Photoshop. First public version, a trial |
| `%s` | Mac OS 9 droplet: 32 x 32 custom icons, WebP to JPG/PNG, Mac OS 9 names |
| `%s` | macOS and Linux: WebP/AVIF to JPG or PNG |
| `%s` | Kaleidoscope 2 scheme for Mac OS 9: quiet grey Platinum, no stripes, plain scroll thumbs, all 18 accent colours (Sapphire recommended), optional green arrow |
| `%s` | Mac OS 9 control panel (PowerPC): windows move with their contents instead of the grey outline; bottom-right corner: show the desktop. Recommended in place of Power Windows (tried with the Finder and QuarkXPress 3.32 on Mac OS 9.0.4) |

Plume, PlumeWeb, Iconizer and UX fixer are for **PowerPC**. Each archive contains its guide (Plume, PlumeWeb: French and English; Iconizer, UX fixer: French; Alex grey: English).

In [ShapeShiftShaver](https://github.com/alollini/ShapeShiftShaver) r80 or later, the host computer does the encryption for Plume and PlumeWeb, with its own certificates (their Preferences say so). On a real Mac they do it themselves (TLS 1.2).

Plume, PlumeWeb and Iconizer are compiled with [Retro68](https://github.com/autc04/Retro68) and Apple's Universal Interfaces 3.4.2, which cannot be redistributed, so they are not rebuilt on GitHub's servers: the archives here are the ones of `downloads/`, same bytes. Before publishing, the workflow runs the Linux test suites of all the tools.

SHA-256:
```
%s
  %s  classic-mac-tools.sit
```
''' % (titre, plume, web, iconizer, webp, grey, ux, empreintes, empreinte_totale)

with open(os.path.join(out, 'notes.md'), 'w') as f:
    f.write(notes)
with open(os.path.join(out, 'etiquette.txt'), 'w') as f:
    f.write(etiquette + '\n' + titre + '\n')
print(etiquette)
print(titre)
for n in sorted(os.listdir(out)):
    print('  %8d  %s' % (os.path.getsize(os.path.join(out, n)), n))
