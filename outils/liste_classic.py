#!/usr/bin/env python3
# liste_classic.py : une seule liste de l'inutile, nettoyeur/known.h (ORCHESTRE 007, 2b). Classic propre est un seul
# fichier, lancé par le Python 2.3 de Tiger : il ne peut pas la lire. Ce script la lui recopie, pour Classic, entre
# deux repères ; c'est le C lui-même, compilé, qui la dit (ses règles, ses raisons, sa façon de lire un nom).
#   python3 -I outils/liste_classic.py             recopie (après chaque changement de known.h)
#   python3 -I outils/liste_classic.py --verifier  dit seulement si la copie est à jour (essais, GitHub)
import os, re, subprocess, sys, tempfile

ici = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
cible = os.path.join(ici, 'classic-propre', 'classic-propre.command')
C = r'''
#include <stdio.h>
#include <string.h>
#include "known.h"
int main(void) { unsigned k; int c;
	for (c = 0; c < 256; c++) printf("%d ", (unsigned char)plain(c));
	puts("");
	for (k = 0; k < sizeof known / sizeof *known; k++) if (known[k].where & CLASSIC)
		printf("%d\t%d\t%s\t%s\t%s\n", !!(known[k].where & CHOICE), !!(known[k].where & EXACT), known[k].type_creator ? known[k].type_creator : "", known[k].names ? known[k].names : "", reasons[known[k].why][1]);
	return 0; }
'''
with tempfile.TemporaryDirectory() as t:
    open(t + '/l.c', 'w').write(C)
    subprocess.run(['cc', '-w', '-I', os.path.join(ici, 'nettoyeur'), t + '/l.c', '-o', t + '/l'], check=True)
    table, *regles = subprocess.run([t + '/l'], check=True, stdout=subprocess.PIPE).stdout.decode('mac_roman').splitlines()

def texte(s): return "'%s'" % s.replace('\\', '\\\\').replace("'", "\\'")
lettres = [int(x) for x in table.split()]
bloc = ['# >>> nettoyeur/known.h, recopié par outils/liste_classic.py : ne rien changer ici',
        '# la lettre simple de chaque lettre MacRoman, de 80 à FF (point : elle ne compte pas)',
        "SIMPLE = %s" % texte(''.join(chr(x) if x else '.' for x in lettres[128:])),
        'KNOWN = ( # au choix ; nom entier ; type et créateur ; débuts de noms ; pourquoi']
assert ord('.') not in lettres[128:] and lettres[:128] == [ord(chr(i).lower()) for i in range(128)]
for r in regles:
    choix, entier, tc, noms, why = r.split('\t')
    tete = "    (%s, %s, %s, " % (choix, entier, texte(tc))
    mots, lignes, l = noms.split('|') if noms else [], [], ''
    for i, m in enumerate(mots):
        m += '|' if i < len(mots) - 1 else ''
        if len(l) + len(m) > 84: lignes.append(l); l = ''
        l += m
    lignes.append(l)
    bloc.append(tete + ('\n' + ' ' * 8).join(texte(x) for x in lignes) + ', ' + texte(why) + '),')
bloc += [')', '# <<<']
bloc = '\n'.join(bloc)
s = open(cible, encoding='utf-8').read()
m = re.search(r'# >>> nettoyeur/known\.h.*?\n# <<<', s, re.S)
if not m: sys.exit('repères introuvables dans ' + cible)
if m.group(0) == bloc: print('Classic propre a la liste du nettoyeur (%d règles)' % len(regles)); sys.exit()
if '--verifier' in sys.argv: sys.exit('ÉCHEC : la liste de Classic propre n\'est plus celle de nettoyeur/known.h : python3 -I outils/liste_classic.py')
open(cible, 'w', encoding='utf-8').write(s[:m.start()] + bloc + s[m.end():])
print('liste recopiée dans Classic propre : %d règles' % len(regles))
