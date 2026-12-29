#!/usr/bin/env python3
"""essai_enchainement.py — sous Linux : tout Gaia pour Mac OS 9 d'un bout à l'autre (r36), en code PowerPC dans qemu-ppc.
   Le vrai programme (fenêtre, monde, orbite, animation, visuel ; main_sonde_mac9.c, sonde.c, noyau.c, monde.c, visuel_rave.c),
   une fausse boîte à outils (essai_enchainement.c) dont chaque image est un bloc gardé : écrire à côté arrête tout, comme sur le Mac.
   Né le 27 déc. 2026 : de la r33 à la r35, l'orbite du début laissait l'écran muet et des images trop petites aux essais suivants ;
   chaque essai était bon tout seul, l'enchaînement non, et rien ici ne le jouait.
     python3 -I Outils/essai_enchainement.py [-v] [68k] [mot du titre d'un scénario]   10 minutes en tout ; finit par « BON » ou s'arrête à la première erreur
   « 68k » : GaiaBench_68k, dans qemu-m68k, compilé comme lui (deux façons : mac68k/pont68k.h) ; 4 minutes ; m68k-linux-gnu-gcc.
   Il faut powerpc-linux-gnu-gcc et qemu-ppc (paquets gcc-powerpc-linux-gnu et qemu-user)."""
import os, re, subprocess, sys, tempfile
ici = os.path.dirname(os.path.abspath(__file__))
P = os.path.join(ici, '../Portable')
bavard = '-v' in sys.argv; m68k = '68k' in sys.argv; choix = [a for a in sys.argv[1:] if a not in ('-v', '68k')]
tmp = tempfile.mkdtemp()
for h in 'Quickdraw Windows Menus Fonts TextEdit Dialogs Events Files Gestalt Timer Processes Memory ToolUtils TextUtils Resources QDOffscreen OSUtils MacTypes'.split():
    open(os.path.join(tmp, h + '.h'), 'w').write('#include "Mac.h"\n')
open(os.path.join(tmp, 'Mac.h'), 'w').write(open(os.path.join(ici, 'faux_mac.h'), encoding='utf-8').read())
s = open(os.path.join(P, 'mac9/main_sonde_mac9.c'), encoding='utf-8').read()
s = re.sub(r'(CHAINE\[\] = )"\\p([^"]*)"', lambda m: '%s"\\%03o" "%s"' % (m[1], len(m[2]), m[2]), s)      # « \p » : chaînes Pascal, refaites ici
s = re.sub(r'"\\p((?:[^"\\]|\\.)*)"((?: GB_NOM)?)', r'PAS("\1"\2)', s)
s = s.replace('int main(void) {', 'int gaia(void) {')
s = s.replace('#include "commun_mac9.h"', '#include "commun_mac9.h"\nstatic unsigned char *PAS(const char *t) { static Str255 p[6]; static int k; k = (k + 1) % 6; pascal_mac(t, p[k]); return p[k]; }\n'
              'OSErr FlushCodeCacheRange(void *a, unsigned long n) { return 0; }', 1)
open(os.path.join(tmp, 'main_sonde.c'), 'w', encoding='utf-8').write(s)
f = open(os.path.join(P, 'mac9/fenetres.c'), encoding='utf-8').read().replace(r'"\p\024"', r'"\001\024"'); f = re.sub(r'"\\p([^"]*)"', lambda m: '"\\%03o" "%s"' % (len(m[1]), m[1]), f)
open(os.path.join(tmp, 'fenetres.c'), 'w', encoding='utf-8').write(f)
INC = ['-O2', '-g', '-static', '-w', '-I' + tmp, '-I' + P, '-I' + P + '/mac9']
if m68k:                                                       # comme mac68k/CMakeLists.txt : le 68040 pour les calculs, aucune instruction du coprocesseur ailleurs
    CC = ['m68k-linux-gnu-gcc'] + INC; Q = ['qemu-m68k', '-cpu', 'm68040']
    DUR = ['-m68040', '-ffp-contract=off', '-fcall-used-fp2', '-fcall-used-fp3', '-include', P + '/mac68k/pont68k.h']; MOU = ['-m68020', '-msoft-float']
    F = [(P + '/' + f, DUR) for f in ('noyau.c', 'monde.c', 'maths.c', 'sonde.c', 'mac68k/pont68k.c')] + [(f, MOU) for f in (tmp + '/main_sonde.c', tmp + '/fenetres.c')] \
        + [(P + '/' + f, MOU) for f in ('mac9/essai_monde.c', 'mac9/composants.c', 'mac9/crc68k.c', 'mac68k/texte68k.c', 'mac68k/remplacants68k.c')]
    # la fausse boîte à outils se sert de printf : compilée pour le coprocesseur ; ses deux horloges, seules à rendre un nombre à virgule, passent par un pont
    F.append((ici + '/essai_enchainement.c', ['-m68020', '-Dpf_secondes=l_secondes'])); F.append((ici + '/flottants68k.c', ['-m68020', '-fno-builtin']))
    open(tmp + '/horloge.c', 'w').write('void l_us(long *s, long *u); double pf_secondes(void) { long s, u; l_us(&s, &u); return (double)s + (double)u * 1e-6; }\n'); F.append((tmp + '/horloge.c', MOU))
else:
    CC = ['powerpc-linux-gnu-gcc'] + INC; Q = ['qemu-ppc', '-cpu', '7447A_v1.2']
    F = [(ici + '/essai_enchainement.c', []), (tmp + '/main_sonde.c', []), (tmp + '/fenetres.c', []), (P + '/mac9/essais_altivec.c', ['-maltivec', '-fno-tree-vectorize']), (P + '/noyau.c', ['-ffp-contract=off']), (P + '/monde.c', ['-ffp-contract=off'])] \
        + [(P + '/' + f, []) for f in ('mac9/essai_monde.c', 'mac9/visuel_rave.c', 'mac9/composants.c', 'sonde.c', 'maths.c')]                             # comme mac9/CMakeLists.txt
for f, o in F: subprocess.run(CC + o + ['-c', f, '-o', tmp + '/' + os.path.basename(f) + '.o'], check=True)
subprocess.run(CC + [tmp + '/' + os.path.basename(f) + '.o' for f, o in F] + ['-o', tmp + '/gaia', '-lm'], check=True)
def lancer(nom, dossier=None, code=0, **o):
    """o : r=moteur RAVE, s=[gestes], c=[cases à basculer], e=écran, x=ce qui manque au Dossier Système ; rend (sortie, journal, dossier)"""
    d = dossier or tempfile.mkdtemp(dir=tmp); a = []
    for k, v in o.items():
        for x in (v if isinstance(v, (list, tuple)) else [v]): a += [k[0], x]
    print('--', nom, a, flush=True)
    r = subprocess.run(Q + [tmp + '/gaia', P + '/Monde.bin'] + a + (['v', '1'] if bavard else []), cwd=d, capture_output=True, text=True, errors='replace', timeout=600)
    j = sorted(x for x in os.listdir(d) if x.startswith('J')); t = open(os.path.join(d, j[-1]), 'rb').read().decode('utf-8', 'replace').replace('\r', '\n') if j else ''
    if bavard or r.returncode != code or 'FAUX' in r.stdout: print(r.stdout, r.stderr[-2000:]); print(t[:6000])
    if r.returncode != code: sys.exit('FAUX : %s : code %d (attendu %d)' % (nom, r.returncode, code))
    if 'FAUX' in r.stdout: sys.exit('FAUX : ' + nom)
    return r.stdout, t, d
if __name__ == '__main__':
    PETIT = '9000000'
    def r(j, essai): return next((l for l in j.split('\n') if l.startswith(essai.ljust(15) + ': ')), '')
    def exiger(ok, quoi, *t):
        if not ok: print(*t, sep='\n'); sys.exit('FAUX : ' + quoi)
    def oui(nom): return not choix or any(c in nom for c in choix)
    FINALE = 'VISUEL:4:c'
    if m68k:                                                   # 39 : GaiaBench_68k
        FIN = 'SONDE 68K:4:c'
        if oui('tout'):
            o, j, d = lancer('68040 : tout, un clic dans l\'animation', r='sss', m=PETIT, s=['ANIMATION:9:c', FINALE])
            exiger(j.startswith('GaiaBench_68k 39 - journal') and 'empreintes justes ; petit monde' in r(j, 'MONDE') and 'processeur 68k' in r(j, 'ORBITE') and 'fait en' in r(j, 'NIVEAU') and 'SAUTE par un clic' in r(j, 'ANIMATION')
                   and 'fait en' in r(j, 'SONDE 68K') and 'lance a' in r(j, 'VISUEL') and 'THEIERE' not in j and 'RAVECHECK' not in j, 'resume', j[:3500])
            exiger('  [x] Orbite' in o and 'fenetre 470' in o and 'GWorld restants' in o and 'etape 4 sur 4' in j and '68k : CRC-32 de 4 Ko' in j and re.search('CRC-32 de 4 Ko .* juste', j), 'journal', o[-900:], j[-1500:])
        if oui('sans coprocesseur'):
            o, j, d = lancer('Classic, SSS : sans coprocesseur : ni monde ni images, mais Niveau et la Sonde', r='ogl', f='0', s=[FIN])
            exiger(all("decoche d'office : pas de coprocesseur de 68040" in r(j, e) for e in ('MONDE', 'ORBITE', 'ANIMATION', 'VISUEL')) and 'fait en' in r(j, 'NIVEAU') and 'fait en' in r(j, 'SONDE 68K') and 'ni monde, ni images' in o, 'resume', o[:3000], j[:3500])
        if oui('lent'):
            o, j, d = lancer('un vrai 68040, bien plus lent : le petit monde, une seule fois', r='sss', z='12', c=['Orbite', 'Niveau :', 'Animation', 'Sonde'], s=[FINALE])
            exiger('Machine trop lente pour le monde entier' in j and 'empreintes justes ; petit monde' in r(j, 'MONDE'), 'lent', j[:3500])
        if oui('reprise'):
            d = lancer('arrêt brutal pendant la Sonde...', code=99, r='sss', m=PETIT, c=['Orbite', 'Animation'], s=['SONDE 68K:1:k'])[2]
            exiger(os.path.exists(d + '/Gaia etat 68k.txt') and os.path.exists(d + '/Sonde68k etat.txt'), 'etat', os.listdir(d))
            o, j, d = lancer('... puis Entrée : la Sonde est refaite (elle saute le groupe fautif), le reste se fait', d, r='sss', m=PETIT, s=[FINALE])
            exiger('sans bcd' in o and 'fait en' in r(j, 'SONDE 68K') and 'lance a' in r(j, 'VISUEL') and j.count('==== NIVEAU') == 1 and not os.path.exists(d + '/Gaia etat 68k.txt'), 'reprise', o[:3000], j[:3500])
        for e, l in (('640x480', '7000000'), ('1024x768', '7000000'), ('1024x768', '14000000'), ('1024x768', '22000000')):
            if oui('memoire'):                                 # peu de mémoire : moins, ou rien, mais jamais un plantage
                o, j, d = lancer('%s octets, écran %s' % (l, e), r='sss', e=e, l=l, c=['Niveau :', 'Sonde'], s=['ANIMATION:5:c', FINALE])
                for x in ('MONDE', 'ORBITE', 'ANIMATION', 'VISUEL'): print('    ', r(j, x).strip()[:150])
        for e in ('640x480', '800x600', '1024x768'):
            if oui('ecrans'): lancer('écran ' + e, r='sss', e=e, m=PETIT, c=['Niveau :', 'Sonde'], s=['ANIMATION:5:c', FINALE])
        if oui('monde entier'):
            o, j, d = lancer('le monde entier et toute l\'animation, sans un clic', r='sss', e='640x480', c=['Niveau :', 'Sonde'], s=[FINALE])
            exiger('empreintes justes' in r(j, 'MONDE') and '1103093 etoiles' in j and 'fait en' in r(j, 'ANIMATION'), 'empreintes', j[:3500]); print(r(j, 'ORBITE')); print(r(j, 'ANIMATION'))
        print('BON'); sys.exit()
    if oui('ptolemy'):
        o, j, d = lancer('Classic sans OpenGL (Ptolemy, 27 déc.) : tout, un clic dans l\'animation', r='ogl', m=PETIT, s=['ANIMATION:9:c', FINALE])
        for e in ('NIVEAU', 'THEIERE', 'RAVECHECK', 'BANC COMPLET', 'BANC GRAPHIQUE', 'SONDE SSS'): exiger('fait en' in r(j, e), e, r(j, e))
        exiger('processeur (OpenGLLibrary manque' in r(j, 'ORBITE') and 'SAUTE par un clic' in r(j, 'ANIMATION') and "decoche d'office : il manque OpenGL" in r(j, 'RAVEOGL') and 'lance a' in r(j, 'VISUEL'), 'resume', j[:3000])
        exiger(re.search('GWorld restants [04] ', o), 'images oubliées', o[-600:])
        fin = j[j.index('==== Fin du programme'):]              # 39 : la fin se note, même après le visuel ; la fenêtre oubliée est dite, et cachée
        exiger('FENETRES a la fin : ecran 1280 x 720 ; 1 qui ne sont pas a nous' in fin and '640 x 480 en 0, 0 ; visible ; sorte 0 ; refCon 7 ; je la cache' in fin and 'etape 4 sur 4' in fin, 'la fin', fin)
        exiger('manquants : OpenGLLibrary, OpenGLEngine, OpenGLMemory, OpenGLRenderer, OpenGLUtility (' in j and 'inutiles sur cette machine : 13 fichiers ; System Folder Cleaner' in j and ', Horloge r?seau, ' in j and 'Atiyah' not in j and '[ ] RAVEOGL' in o, 'bilan du Dossier Système', j[:2000], o[:2000])
    if oui('bilan'):                                           # r36 : le Dossier Système et les cases, sans aller plus loin que le monde
        COURT = ['Orbite', 'Niveau :', 'Animation', 'Banc complet', 'Banc graphique', 'Sonde', 'À la fin']
        for nom, o_, manque, inutile, cases in (
            ('SSS complet', dict(r='sss'), 'aucun\n', '13 fichiers ;', ['Th', 'RaveCheck']),
            ('SSS sans RAVE ni DrawSprocket', dict(r='aucun', x='d'), 'QuickDraw 3D RAVE (ni théière, ni RaveCheck, ni nébulosités), DrawSprocketLib (', '13 fichiers ;', []),
            ('Classic, petit écran, sans rien', dict(r='ogl', x='d', e='640x480'), 'OpenGLLibrary, OpenGLEngine', '13 fichiers ;', ['Th', 'RaveCheck'])):
            o, j, d = lancer('bilan : ' + nom, m=PETIT, c=COURT + cases, s=['MONDE:16:c', 'MONDE:45:c', 'MONDE:90:c'], **o_)      # un clic reçu avant la fin du monde ne compte pas
            exiger('manquants : ' + manque in j and 'inutiles sur cette machine : ' + inutile in j and 'fait en' in r(j, 'MONDE'), 'bilan', j[:2500])
            exiger(('decoche d\'office : il manque RAVE' in r(j, 'THEIERE') and 'decoche d\'office : il manque RAVE' in r(j, 'RAVECHECK')) == (o_['r'] == 'aucun'), 'cases', j[:2500])
        o, j, d = lancer('bilan : RAVEOGL recoché à la main, sans OpenGL : pas essayé, rien ne plante', r='ogl', m=PETIT, c=COURT + ['Th', 'RaveCheck', 'RAVEOGL'], s=['RAVEOGL:2:c'])
        exiger('pas essaye : OpenGL' in r(j, 'RAVEOGL'), 'recoché', j[:2500])
    if oui('sss'):
        o, j, d = lancer('SSS, RAVE : tout, un clic pendant Niveau puis pendant l\'animation', r='sss', e='1920x1080', m=PETIT, s=['MONDE:1:c', 'NIVEAU:1.5:c', 'ANIMATION:9:c', FINALE])
        exiger('fait en' in r(j, 'MONDE'), 'le monde ne se saute pas', r(j, 'MONDE'))
        exiger('RAVE, ShapeShiftShaver' in r(j, 'ORBITE') and 'SAUTE par un clic' in r(j, 'NIVEAU') and 'fait en' in r(j, 'THEIERE') and 'RAVE, Shape' in r(j, 'ANIMATION') and 'RAVE, Shape' in r(j, 'VISUEL'), 'resume', j[:3000])
        exiger('contextes RAVE ouverts 0, textures 0' in o and re.search('GWorld restants [04] ', o) and o.count('contexte RAVE') == 3 and 'contexte RAVE 960 x 540' in o, 'trois affichages par RAVE', o[-900:])
    if oui('plante'):
        o, j, d = lancer('Classic, OpenGL là, RAVEOGL plante : rattrapé une fois, puis le processeur', r='ogl+', m=PETIT, c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:6:c', FINALE])
        exiger(j.count('RAVE abandonne') == 1 and 'processeur (' in r(j, 'ANIMATION') and 'processeur (exception' in r(j, 'ORBITE') and 'processeur (exception' in r(j, 'VISUEL') and 'PLANTE' in r(j, 'RAVEOGL'), 'resume', j[:5000])
    if oui('perdu'):
        o, j, d = lancer('contexte RAVE perdu en route', r='perdu', m=PETIT, c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:6:c', FINALE])
        exiger(j.count('RAVE abandonne') == 1 and 'processeur (contexte RAVE perdu)' in r(j, 'ORBITE'), 'resume', j[:5000])
    if oui('points lents'):                                    # r36 : comme RAVEOGL sur le Mac Pro d'Alex : 2,8 microsecondes par point
        for m, facon in (('sss+', r'etoiles par carres \(ms les 9000 : points [2-9]\d,'), ('sss', 'etoiles par ')):
            o, j, d = lancer('points lents : la façon de dessiner la plus rapide, mesurée ; ' + m, r=m, m=PETIT, c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:6:c', FINALE])
            exiger(re.search(facon, j) and '; textures ' in j and 'RAVE, Shape' in r(j, 'ORBITE') and 'contextes RAVE ouverts 0, textures 0' in o and ' 0 hors de l' in o, 'façon', j[:4000], o[-600:])
    if oui('carte lente'):                                     # r36 (Alex) : 15 images/s au moins, quelle que soit la phase : moins d'étoiles et de gaz s'il le faut, et le journal le dit
        o, j, d = lancer('carte lente : 15 images/s quand même', r='sss-', m=PETIT, c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:30:c', FINALE])
        t = re.search(r'15 tenu a (\d+) %', r(j, 'ANIMATION')); m = re.search(r'monde.orbite : (\d+) etoiles lues au lieu de 30000, (\d+) % du gaz', j)
        print('  ', r(j, 'ORBITE').strip()); print('  ', r(j, 'ANIMATION').strip()); print('  ', m and m[0], ';', re.search('taches de gaz : .*au moins', j)[0])
        exiger(t and int(t[1]) >= 90 and m, 'cadence', j[:6000])
    if oui('arreter'):
        o, j, d = lancer('q pendant Niveau : tout s\'arrête', r='sss', m=PETIT, s=['ORBITE:4:c', 'NIVEAU:1.5:q'])
        exiger('SAUTE par un clic' in r(j, 'ORBITE') and 'NIVEAU monde.orbite' not in j and 'ARRETE par' in r(j, 'NIVEAU') and 'pas fait' in r(j, 'THEIERE') and 'pas fait' in r(j, 'VISUEL'), 'resume', j[:3000])
    if oui('reprise'):
        d = lancer('arrêt brutal pendant l\'animation...', code=99, r='non', m=PETIT, c=['Th', 'RaveCheck', 'Banc complet', 'Banc graphique'], s=['ANIMATION:5:k'])[2]
        o, j, d = lancer('... puis Entrée : le monde est refait, le reste se fait', d, r='non', m=PETIT, s=[FINALE])
        exiger('PLANTE (arret brutal)' in r(j, 'ANIMATION') and 'fait en' in r(j, 'MONDE') and 'fait en' in r(j, 'NIVEAU') and 'fait en' in r(j, 'SONDE SSS') and 'lance a' in r(j, 'VISUEL') and j.count('==== MONDE') == 2 and j.count('==== NIVEAU') == 1, 'resume', j[:3000])
    for e, m in (('640x480', 'sss'), ('800x600', 'non'), ('960x540', 'sss'), ('960x540', 'non'), ('1024x768', 'non')):
        if oui('ecrans'):
            o, j, d = lancer('écran ' + e, r=m, e=e, m=PETIT, c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:5:c', FINALE])
            exiger(re.search('GWorld restants [04] ', o) and ('RAVE, Shape' if m == 'sss' else 'processeur (aucun') in r(j, 'ANIMATION'), 'écran', o[-800:], j[:3000])
    if oui('monde entier'):
        o, j, d = lancer('le monde entier, sous PP : empreintes', r='ogl', c=['Niveau :', 'Th', 'RaveCheck', 'Banc complet', 'Banc graphique', 'Sonde'], s=['ANIMATION:8:c', FINALE])
        exiger('empreintes justes' in r(j, 'MONDE') and '1103093 etoiles' in j and 'B1118CD4' in j, 'empreintes', j[:3000])
    print('BON')
