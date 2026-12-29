#!/usr/bin/env python3
# GaiaBench_68k : les deux façons de compiler (pont68k.h) ne se mélangent pas. Refuse la compilation si :
#   1. une instruction du coprocesseur (mots 0xF...) se trouve hors des fichiers du 68040, de fpu68k.c et de s68_courir_fpu, s68_capture_fpu ;
#   2. le 68040 sait faire dans le désordre : un fichier du 68040 appelle dehors une fonction qui n'est pas dans la liste (elle rendrait
#      peut-être un nombre à virgule dans d0, attendu dans fp0), ou l'inverse ;
#   3. une instruction que le 68040 n'a pas (fsin, fintrz... : Mac OS les imite, lentement).
#   python3 verifier.py <m68k-apple-macos-objdump> GaiaBench_68k.code.bin.gdb <dossier des .obj>
import glob, os, re, subprocess, sys
objdump, gdb, dossier = sys.argv[1:4]
nm = objdump[:-len('objdump')] + 'nm'
def sortie(*a): return subprocess.run(a, capture_output=True, text=True, check=True).stdout
DEHORS = set('''memset memcpy strlen __udivdi3 __umoddi3 mac68_horloge pf_alloc pf_free pf_afficher pf_ecran pf_ecran_plein pf_ecrire pf_effacer
    pf_empreintes pf_essais pf_image pf_infos pf_interrompu pf_lire pf_lire_integre pf_message pf_nom pf_nom_horloge2 pf_note_affichage
    t_ajout t_entier t_init t_ligne t_reel'''.split())                    # aucune ne rend de nombre à virgule
DEDANS = set('''mac68_coprocesseur monde_attendu monde_creer monde_detruire sonde_bilan sonde_ciel sonde_ciel_rendre sonde_dessin sonde_etape
    sonde_etoiles sonde_gaz sonde_ips sonde_lancer sonde_orbite sonde_passes_max sonde_performance sonde_rave sonde_reduites sonde_tenue sonde_visuel'''.split())
objets = {os.path.basename(o): o for o in glob.glob(dossier + '/**/*.obj', recursive=True)}
durs = {'pont68k.c.obj', 'noyau.c.obj', 'monde.c.obj', 'maths.c.obj', 'sonde.c.obj'}
assert durs < set(objets) and len(objets) > 14, sorted(objets)
def noms(o, drapeaux): return {l.split()[-1] for l in sortie(nm, *drapeaux, objets[o]).split('\n') if l.strip()}
definis = {o: noms(o, ['-g', '--defined-only']) for o in objets}
la = set().union(*(definis[o] for o in durs)); fautes = []
for o in objets:
    v = noms(o, ['-u'])
    mauvais = (v - la - DEHORS) if o in durs else (v & la - DEDANS)
    if mauvais: fautes.append('%s appelle %s' % (o, ', '.join(sorted(mauvais))))
tout_la = set().union(*({l.split()[-1] for l in sortie(nm, '--defined-only', objets[o]).split('\n') if l.strip()} for o in durs))
ou, lignes, calculs = '?', 0, 0
for l in sortie(objdump, '-d', gdb).split('\n'):
    m = re.match(r'[0-9a-f]+ <(.+)>:$', l)
    if m: ou = m[1]
    m = re.match(r'\s+[0-9a-f]+:\t[0-9a-f ]+\t(\w+)', l)                  # (les mots de suite n'ont pas de nom d'instruction)
    if not m: continue
    lignes += 1
    if m[1][0] != 'f': continue
    calculs += 1
    f68 = re.match(r's68_(courir|capture)_fpu$|f68_|v_f(add|mul|div|sqrt|sin)$|v_produit$|empreinte$', ou)
    if not f68 and ou not in tout_la: fautes.append('coprocesseur dans %s : %s' % (ou, l.strip()))
    if not f68 and not re.match(r'f([sd]?(move|add|sub|mul|div|sqrt|abs|neg)|movem|cmp|tst|b[a-z]+|s[a-z]+|nop|sgl(mul|div))([bwlsdxp])?$', m[1]) or m[1][:4] in ('fsin', 'fint') and not f68:
        fautes.append('absente du 68040 dans %s : %s' % (ou, l.strip()))
if lignes < 10000 or calculs < 1000: sys.exit('verifier.py : desassemblage incomplet (%d lignes, %d du coprocesseur)' % (lignes, calculs))
if fautes: sys.exit('verifier.py : %d FAUTES\n  %s' % (len(fautes), '\n  '.join(fautes[:15])))
print('verifier.py : %d instructions, %d du coprocesseur, toutes dans les fichiers du 68040' % (lignes, calculs))
