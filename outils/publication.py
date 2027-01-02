#!/usr/bin/env python3
# publication.py - prépare la publication GitHub (« release ») : TROIS fichiers,
#   classic-mac-tools.sit   un dossier en clair : l'installeur, et un sous-dossier par outil de Mac OS 8,
#                           9 et Classic, avec son Lisez-moi (outils/faire_installeur.py) ;
#   Convertir-WebP-vN.zip   pour macOS et Linux, à part ;
#   Plume-pour-Firefox-N.zip  pour le Firefox de l'ordinateur qui émule le Mac (Alex, 2 janv. 2027 : il essaie depuis la publication ; tout y est donc).
# Fabrique aussi notes.md (texte de la publication) et etiquette.txt (nom de la version).
# Les outils sont ceux de downloads/, octet pour octet : Plume et PlumeWeb se compilent
# avec les Universal Interfaces d'Apple, que l'on n'a pas le droit de mettre ici.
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

chemin, numero, parties, clair = inst.faire(src, out)
sortie = os.path.join(out, 'classic-mac-tools.sit')
os.replace(chemin, sortie)
webp = inst.trouver(src, r'Convertir-WebP-v\d+\.zip')
with open(os.path.join(src, webp), 'rb') as f:
    if f.read(2) != b'PK': sys.exit('%s : ce n\'est pas un zip' % webp)
shutil.copyfile(os.path.join(src, webp), os.path.join(out, webp))
renard = inst.trouver(src, r'Plume-pour-Firefox-\d+[.]\d+\.zip')
shutil.copyfile(os.path.join(src, renard), os.path.join(out, renard))

def sha(p):
    with open(p, 'rb') as f: return hashlib.sha256(f.read()).hexdigest()
empreinte = sha(sortie)
essais = open(os.path.join(ici, '..', 'installeur', 'ESSAIS.txt'), encoding='utf-8').read()
essaye = re.search(r'^bon %s\b' % empreinte, essais, re.M)
# Règle d'Alex, 30 déc. : pour avoir des essayeurs, on publie ; sans « bon », c'est une « pre-release » de GitHub, qui le dit en
# tête, et la dernière publication essayée reste « Latest ». Avec « bon », une publication ordinaire.
dit = re.search(r'^note %s  (.+)$' % empreinte, essais, re.M)      # où ce tirage a tourné, et ce qui ne l'est pas (Coordination, 29 déc.)
if '--publier' in sys.argv[3:] and essaye and not dit: sys.exit('PAS PUBLIÉ : installeur/ESSAIS.txt ne dit pas où ce tirage a tourné (ligne « note »).')

titre = 'Classic Mac Tools %s' % numero
noms = dict(parties)
notes = '''**%s**

For Mac OS 8.1 to 9.2.2, Basilisk II, SheepShaver, ShapeShiftShaver, and Classic in Mac OS X Tiger: one file, `classic-mac-tools.sit`. Open it with StuffIt Expander **on the Mac**: one folder for each tool, ready to open, with its Read Me. Use them from there, or open **Installer**: it knows the system, puts each tool where it belongs, and says why a tool does not suit this Mac. Nothing is overwritten or deleted; "Remove All" puts everything back.

%s

**New since c1** (c2, c3 and c4 were never published). UX fixer shows all windows at once (Exposé, top-right corner, in ShapeShiftShaver) and says so when the Control key kept it from loading. PlumeWeb shows the tabs of the host computer's Firefox, with their colours and columns. System Folder Cleaner knows the marks of the old Mac viruses; it is not an antivirus. Mac OS 8.1 is served too. Everything lies in the open in the .sit, nothing compressed twice; folders say M68K, PPC or UNIX, and so does the folder that the installer makes in Applications. GaiaBench is new here: its 68k pictures are no longer black. System Folder Cleaner knows the reference versions of 8.1, 9.0.4 and 9.2.2, repairs from a disk named "Reference...", and tells the remains of the nVIR virus. For labs and scripts, the installer works with nobody there (`doc/Installeur.txt`, 2e, in French).

**Languages.** Iconizer and GaiaBench are in English. UX fixer and System Folder Cleaner have a Language menu (English, French), Plume and PlumeWeb a choice in their Preferences.

**On a 68k Mac** (Basilisk II): System Folder Cleaner, GaiaBench_68k and Alex grey. The others say in plain English that they need a PowerPC, instead of "damaged"; UX fixer shows its icon crossed out in red, and does nothing.

| | |
|---|---|
| %s | windows move with their contents; bottom-right corner: show the desktop. Takes the place of Power Windows (PowerPC, 8.5 or later) |
| %s | Claude on Mac OS 9: chat, translation, rewriting, text-mode web, images (PowerPC, 8.5 or later) |
| %s | a light web browser for today's sites, no JavaScript; a trial (PowerPC, 8.5 or later) |
| %s | droplet: icons for pictures, WebP to JPG or PNG, Mac OS 9 names (PowerPC, Mac OS 9) |
| %s | what the System Folder lacks or has damaged; repairs, sets needless drivers aside (68k and PowerPC, 8.1 or later) |
| %s | is this Mac, or this emulator, right and fast? `GaiaBench_Altivec` (PowerPC, 8.5 or later) and `GaiaBench_68k` (68020 to 68040; its pictures need a 68040 with its coprocessor) |
| %s | a scheme for Kaleidoscope 2: quiet grey Platinum |
| %s | first aid for Classic: open `Classic propre.term` in Tiger when Classic no longer starts (in French) |

For modern macOS and Linux, apart: `%s`, WebP and AVIF to JPG or PNG.

For the Firefox of the computer that emulates the Mac (Linux, macOS): `%s`; PlumeWeb then shows its tabs. Its LISEZMOI.txt (French) says how. The extension is not signed by Mozilla yet: Firefox forgets it when it quits. PlumeWeb works without it.

The installer, System Folder Cleaner, GaiaBench and Classic propre are under the GNU GPL 2 or later, the other tools under the MIT licence.

Star data in GaiaBench: ESA/Gaia/DPAC (Gaia DR4); clusters: Hunt and Reffert 2024. Crab Nebula after a Hubble image: NASA, ESA and Allison Loll/Jeff Hester (Arizona State University), Davide De Martin (ESA/Hubble), CC BY 4.0.

SHA-256 of `classic-mac-tools.sit`: `%s`
''' % (titre, '**Tried.** This very file was tried in: ' + dit.group(1) if essaye and dit else '**For testers.** Tried only in our own lab so far: ' + dit.group(1) + ' Try it on a copy of your disk first, and tell us in an issue what you saw. The last release that was tried stays beside this one.' if dit else '**For testers: not tried yet in a real Mac OS.** Try it on a copy of your disk first, and tell us in an issue what you saw. The last release that was tried stays beside this one.', *('**%s**' % noms[c] for c in ('uxfx', 'plum', 'plwb', 'icnz', 'clea', 'gaia', 'grey', 'clpr')), webp, renard, empreinte)
with open(os.path.join(out, 'notes.md'), 'w', encoding='utf-8') as f: f.write(notes)
with open(os.path.join(out, 'etiquette.txt'), 'w', encoding='utf-8') as f: f.write('%s\n%s\n%s\n' % (numero, titre, '' if essaye else 'prerelease'))   # 3e ligne : lue par publier.yml
print('%s\n%s\n%9d  classic-mac-tools.sit  SHA-256 %s%s\n%9d  %s' % (numero, titre, os.path.getsize(sortie), empreinte,
    '' if essaye else '  (pas encore essayé dans un vrai Mac OS)', os.path.getsize(os.path.join(out, webp)), webp))
