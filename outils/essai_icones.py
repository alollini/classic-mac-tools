#!/usr/bin/env python3
# essai_icones.py <Classic Mac Tools cN.sit> : les icônes de plateforme (icones_plateforme.py), relues par un autre que nous (lsar, unar).
# Chaque dossier du premier niveau : drapeau « icône personnalisée », un fichier Icon + retour, invisible, avec la famille entière, de la
# bonne plateforme ; chaque GaiaBench : la sienne. Ne dit pas ce qu'en fait StuffIt Expander : c'est à voir dans un vrai Mac OS.
import json, os, subprocess, sys, tempfile
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici)
import icones_plateforme as ip, porte68k
ATTENDU = {'UX fixer': 'PPC', 'Plume': 'PPC', 'PlumeWeb': 'PPC', 'Iconizer': 'PPC', 'System Folder Cleaner': 'M68K', 'GaiaBench': None, 'Alex grey': None, 'Classic propre': 'UNIX'}
APPLIS = {'GaiaBench_68k': 'M68K', 'GaiaBench_Altivec': 'PPC'}
fautes = 0
def voir(ok, quoi):
    global fautes; fautes += not ok; print('ok :' if ok else 'FAUTE :', quoi)
def fourche(e, t):                                       # la fourche de ressources, sortie seule par unar
    d = tempfile.mkdtemp(dir=t); subprocess.run(['unar', '-q', '-i', '-k', 'visible', '-o', d, sys.argv[1], str(e['XADIndex'])], check=True, stdout=subprocess.DEVNULL)
    f = [os.path.join(r, n) for r, _, l in os.walk(d) for n in l]; b = open(f[0], 'rb').read(); n = int.from_bytes(b[24:26], 'big')
    for k in range(n):                                   # AppleDouble : l'entrée 2 est la fourche
        i, o, l = (int.from_bytes(b[26 + 12 * k + j:30 + 12 * k + j], 'big') for j in (0, 4, 8))
        if i == 2: return b[o:o + l]
def famille(rf): return {(r[0], r[4]) for r in porte68k.lire(rf) if r[1] == ip.NUMERO}
def voulue(forme, nom): return {(r[0], r[4]) for r in ip.famille(forme, nom)}
L = json.loads(subprocess.run(['lsar', '-j', sys.argv[1]], capture_output=True, check=True).stdout)['lsarContents']; vus = set()
with tempfile.TemporaryDirectory() as t:
    for e in L:
        c = e['XADFileName'].split('/'); drap = e.get('XADFinderFlags', 0)
        if e.get('XADIsDirectory') and len(c) == 2:
            nom = next((n for n in sorted(ATTENDU, key=len, reverse=True) if c[1].startswith(n)), None); vus.add(nom)
            icone = [x for x in L if x['XADFileName'] == e['XADFileName'] + '/Icon\r' and x.get('XADIsResourceFork')]
            voir(drap & 0x0400 and len(icone) == 1 and icone[0]['XADFinderFlags'] & 0x4000 and nom and famille(fourche(icone[0], t)) == voulue(ip.dossier, ATTENDU[nom]), '%s : %s' % (c[1], ATTENDU.get(nom) or 'neutre'))
        elif c[-1] in APPLIS and e.get('XADIsResourceFork'):
            vus.add(c[-1]); voir(drap & 0x0400 and famille(fourche(e, t)) == voulue(ip.application, APPLIS[c[-1]]), '%s : %s' % (c[-1], APPLIS[c[-1]]))
tous = set(ATTENDU) | set(APPLIS); voir(vus == tous, 'dix icônes, rien ne manque %s' % (sorted(map(str, tous ^ vus)) or ''))
print(fautes, 'fautes'); sys.exit(fautes > 0)
