#!/usr/bin/env python3
# Gaia r29 — l'essai NIVEAU (ORCHESTRE 005) : deux journaux comparés, SSS et PP au même niveau ou non.
#   python3 Outils/niveau.py journal1.txt journal2.txt [> table.txt]
#   python3 Outils/niveau.py "PP p4=Classic12251535.txt" ...      (r30 : un nom pour celui qui ne se nomme pas)
# Chaque journal : celui de Gaia rNN (Mac OS 9, Classic ou vrai Mac), qui contient les lignes « LEVEL nom nombre unité ».
# « égal » : le plus lent des deux fait au moins 90 % du plus rapide. Plus grand = plus rapide, partout.
import re
import sys

SEUIL = 0.90
# 40 : journaux en anglais (« LEVEL », « # end LEVEL », point décimal) ; ceux d'avant, en français, se comparent encore
MOTS = {'entier.': 'integer.', 'branche.': 'branch.', 'appel.': 'call.', 'memoire.copie_': 'memory.copy_', 'memoire.': 'memory.', 'monde.etoiles': 'world.stars', 'monde.carte': 'world.map',
        'monde.orbite': 'world.orbit', '.chaine': '.chain', '_64ko': '_64kb', '_4mo': '_4mb', 'copybits_memoire': 'copybits_memory', 'copybits_ecran': 'copybits_screen', 'quickdraw.texte': 'quickdraw.text',
        'rave.moteur': 'rave.engine', 'rave.logiciel_apple': 'rave.apple_software', 'animation.images': 'animation.frames', 'animation.tenue': 'animation.held', 'animation.etoiles': 'animation.stars',
        'animation.debit': 'animation.rate', 'Mappels/s': 'Mcalls/s', 'kappels/s': 'kcalls/s', 'Msauts/s': 'Mjumps/s', 'Mo/s': 'MB/s', 'kcar/s': 'kchars/s', 'ketoiles/s': 'kstars/s', 'images/s': 'frames/s'}
LIGNES = (('# NIVEAU ', '# LEVEL '), ('# fin NIVEAU', '# end LEVEL'), ('ARRETE par', 'STOPPED by'), ('# systeme :', '# system:'), ('# emulateur :', '# emulator:'), ('# ecran :', '# screen:'),
          ('# machine :', '# machine:'), ('# empreintes :', '# fingerprints:'), ('# horloges :', '# clocks:'), ('# rave.moteur :', '# rave.engine:'), ('# FAUX :', '# WRONG:'), ('# FPSCR :', '# FPSCR:'))
def traduire(texte):
    for a, b in LIGNES: texte = texte.replace(a, b)
    def nom(m):
        l = m[2]
        for a, b in MOTS.items(): l = l.replace(a, b)
        return 'LEVEL ' + l
    return re.sub(r'(?m)^(NIVEAU|LEVEL) (.*)$', nom, texte)


def lire(chemin):
    nom, _, chemin = chemin.rpartition('=')
    texte = open(chemin, 'rb').read().decode('ascii', 'replace').replace('\r\n', '\n').replace('\r', '\n')
    texte = traduire(texte)
    sections = texte.split('# LEVEL ')[1:]
    if not sections:
        sys.exit("%s : pas d'essai NIVEAU dans ce journal (Gaia r29 ou plus récent, case « Niveau »)" % chemin)
    j = {'fichier': re.split(r'[\\/]', chemin)[-1], 'mesures': {}, 'unites': {}, 'faux': set(), 'tete': {}, 'notes': [], 'fin': False}
    monde = list({l.split()[1]: l for l in texte.split('\n') if re.match(r'LEVEL (world|animation)\.', l)}.values())      # r32 : l'essai MONDE ; r36 : l'animation ; le dernier de chaque nom
    for l in monde + sections[-1].split('\n'):                         # s'il y en a plusieurs : le dernier
        m = re.match(r'LEVEL (\S+) (?:absent|([0-9]+(?:[.,][0-9]+)?) (.+))$', l.rstrip())
        if m:
            j['mesures'][m[1]] = float(m[2].replace(',', '.')) if m[2] else None
            if m[3]:
                j['unites'][m[1]] = m[3]
            continue
        m = re.match(r'# (machine|system|emulator|screen|fingerprints|clocks|rave\.engine): (.*)', l)
        if m:
            j['tete'][m[1]] = m[2]
        m = re.match(r'# (WRONG|FPSCR): ([^,]+), (.*)', l)
        if m:
            j['notes'].append('%s : %s, %s' % (m[1], m[2], m[3]))
            if m[1] == 'WRONG':
                j['faux'].add(m[2])
        if l.startswith('# end LEVEL'):
            j['fin'] = 'STOPPED' not in l
            break
    e = j['tete'].get('emulator', '')
    m = re.match(r'(ShapeShiftShaver|Ptolemy-Ports|Ptolemy|Basilisk II) (\S+)', e)
    j['nom'] = {'ShapeShiftShaver': 'SSS ', 'Ptolemy-Ports': 'PP ', 'Ptolemy': 'Ptolemy ', 'Basilisk II': 'BII '}[m[1]] + m[2] if m else 'Classic' if 'Classic' in e else 'vrai Mac'
    j['nom'] = nom or j['nom']
    h = [float(x.replace(',', '.')) for x in re.findall(r'([0-9]+[.,][0-9]+) s', j['tete'].get('clocks', ''))]
    if len(h) == 2 and h[0] > 1 and abs(h[1] / h[0] - 1) > 0.02:
        j['notes'].append('HORLOGES en désaccord (%s) : vitesses douteuses' % j['tete']['clocks'])
    if not j['fin']:
        j['notes'].append('essai INCOMPLET (arrêté par quelqu\'un, ou par un plantage)')
    return j


def nombre(v):
    return '-' if v is None else ('%.0f' % v if v >= 1000 else '%.1f' % v if v >= 10 else '%.2f' % v).replace('.', ',')


if len(sys.argv) != 3:
    sys.exit('usage : python3 Outils/niveau.py journal1.txt journal2.txt')
a, b = lire(sys.argv[1]), lire(sys.argv[2])
if a['nom'] == b['nom']:                                               # le même programme deux fois : on les distingue
    a['nom'] += ' (1)'
    b['nom'] += ' (2)'
print('NIVEAU : %s et %s (« égal » : le plus lent fait au moins %d %% du plus rapide)' % (a['nom'], b['nom'], round(SEUIL * 100)))
for j in (a, b):
    print('\n%s   (%s)' % (j['nom'], j['fichier']))
    for c in ('emulator', 'machine', 'system', 'screen', 'rave.engine', 'fingerprints'):
        if c in j['tete']:
            print('  %-11s : %s' % (c, j['tete'][c]))
    for n in j['notes']:
        print('  ! ' + n)
print('\n%-27s %-10s %11s %11s %8s   verdict' % ('mesure', 'unité', a['nom'][:11], b['nom'][:11], 'écart'))
egaux, ecarts, manque = 0, [], []
for nom in list(a['mesures']) + [n for n in b['mesures'] if n not in a['mesures']]:
    x, y = a['mesures'].get(nom), b['mesures'].get(nom)
    ecart, verdict = '', ''
    if nom in a['faux'] or nom in b['faux']:
        verdict = 'FAUX : ' + ' et '.join(j['nom'] for j in (a, b) if nom in j['faux'])
        ecarts.append((1e9, nom, verdict))
    elif x and y:
        rapport = max(x, y) / min(x, y)
        ecart = '%+.0f %%' % ((y / x - 1) * 100)
        if min(x, y) >= SEUIL * max(x, y):
            verdict = 'égal'
            egaux += 1
        else:
            verdict = '%s devant, %s fois plus vite' % (a['nom'] if x > y else b['nom'], ('%.1f' % rapport if rapport >= 1.15 else '%.2f' % rapport).replace('.', ','))
            ecarts.append((rapport, nom, verdict))
    else:
        verdict = 'absent : ' + ' et '.join(j['nom'] for j, v in ((a, x), (b, y)) if not v)
        manque.append(nom)
    print('%-27s %-10s %11s %11s %8s   %s' % (nom, a['unites'].get(nom) or b['unites'].get(nom, ''), nombre(x), nombre(y), ecart, verdict))
n = egaux + len(ecarts)
print('\n(écart : %s par rapport à %s)' % (b['nom'], a['nom']))
print('VERDICT : %d mesures égales sur %d%s.' % (egaux, n, ' ; %d absente%s' % (len(manque), 's' if len(manque) > 1 else '') if manque else ''), end='')
print(' Les deux sont au même niveau.' if not ecarts and not manque and n else '')
if ecarts:
    print('À reprendre, du plus grand écart au plus petit :')
    for r, nom, verdict in sorted(ecarts, reverse=True):
        print('  %-27s %s' % (nom, verdict))
