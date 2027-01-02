#!/usr/bin/env python3
# labo.py - UX fixer dans le vrai Mac OS 9 (d12 ; choix techniques, 9j) :
# ShapeShiftShaver (SSS) sur Linux, dans un écran virtuel ; souris et clavier
# simulés, écran relu, variables de l'INIT lues dans la mémoire de l'émulateur.
#
#   labo.py gestes GRAINE MINUTES [dr]   gestes au hasard ; s'arrête si l'INIT se bloque
#   labo.py sorties [dr]                 façons de quitter le bureau dégagé, puis aller-retour
#   labo.py allers [dr]                  40 allers-retours, Éteindre, disque vérifié
#   labo.py expose GRAINE MINUTES [dr] [base2]   d14 : Exposé (coin haut-droit) au hasard, trois programmes ouverts ;
#                                        d15, base2 : base.dsk éteint avec « app » et un dossier ouverts l'un sur l'autre
#
# Rien de privé ici. La ROM et le disque restent chez Alex : dans le dossier
# $LABO (/tmp/lab), jamais dans un dépôt :
#   sss         SSS compilé pour Linux : ./configure --with-gtk=gtk3 --enable-nozero
#   prefs       ses préférences : disque $LABO/travail.dsk, écran win/1024/768,
#               sssw true, rightbutton ctrlclick, bootdriver 0
#   base.dsk    disque 9.0.4 qui démarre sur le Finder, un dossier « app » ouvert,
#               « UX fixer » dans Tableaux de bord (fourche allongée de zéros)
#   init        fragment avec ses symboles (build/ux-fixer/init)
#   rsrc        la fourche à essayer (build/ux-fixer/UXfixer.rsrc)
#   sss-src     les sources de SSS (tools/lab/hfsplus_ls.py)
# Demande : Xvfb :78 -screen 0 1280x1024x24, xdotool, xwininfo, hfsprogs, et
# python3 avec numpy, Pillow, mss. Les endroits où cliquer sont ceux du disque d'Alex.
import glob, os, random, re, struct, subprocess, sys, time
import numpy as np
from mss import mss
from PIL import Image

LABO = os.environ.get('LABO', '/tmp/lab')
NM = os.environ.get('NM', 'powerpc-apple-macos-nm')
os.environ['DISPLAY'] = ':78'
L, H = 1024, 768
ETATS = ['RIEN', 'PASSE', 'MASQUE', 'LIBRE', 'RETOUR', 'MONTRE', 'ORDRE']      # bureau.c
TAILLE = 104                                         # d'une ligne de fens (interne.h, Fenetre)
BUREAUX, ARRET = 404, 416                            # dans la Fiche (ux_fixer.h)
MENU = dict(finder=82, omnis=100, xpress=119, resedit=137, simpletext=155, uxfixer=173)      # menu Application

def sh(*a): return subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout

def poser(disque, fourche):                          # remplace la fourche, sur place
    sys.path.insert(0, LABO + '/sss-src/tools/lab')
    from hfsplus_ls import Vol, u16, u32
    v = Vol(disque)
    rec = next(r for n, r in v.children(v.find('System Folder/Control Panels')) if n == 'UX fixer' and u16(r, 0) == 2)
    taille, morceaux = v.fork(rec[168:248], u32(rec, 8), 0xff); d = open(fourche, 'rb').read(); d += bytes(taille - len(d)); pos = 0
    with open(disque, 'r+b') as f:
        for debut, n in morceaux:
            f.seek(v.base + debut * v.bs); f.write(d[pos:pos + n * v.bs]); pos += n * v.bs

class Labo:
    def __init__(s, dr=False, base='base.dsk'):
        s.arreter(); travail = LABO + '/travail.dsk'
        subprocess.run(['cp', LABO + '/' + base, travail], check=True); os.chmod(travail, 0o644); poser(travail, LABO + '/rsrc')
        t = re.sub(r'^jit68k .*$', 'jit68k ' + ('true' if dr else 'false'), open(LABO + '/prefs').read(), flags=re.M)
        os.makedirs(LABO + '/maison/.config/ShapeShiftShaver', exist_ok=True); open(LABO + '/maison/.config/ShapeShiftShaver/prefs', 'w').write(t)
        s.p = subprocess.Popen([LABO + '/sss'], env=dict(os.environ, HOME=LABO + '/maison', SSS_NO_ALERTS='1', SDL_AUDIODRIVER='dummy'),
                               stdout=open(LABO + '/journal', 'wb'), stderr=subprocess.STDOUT, preexec_fn=os.setsid)
        s.m, s.x, s.y = mss(), 0, 0; t0 = time.time(); avant, calme = None, 0
        while time.time() - t0 < 60 and calme < 5:   # prêt quand l'écran ne change plus
            time.sleep(.5); s.fenetre(); a = s.vue(); calme = calme + 1 if avant is not None and time.time() - t0 > 12 and s.ecart(a, avant) < 60 else 0; avant = a
        # les variables de l'INIT : sa fiche (signature, format) donne l'adresse des données
        s.v = {m.group(2): int(m.group(1), 16) for m in re.finditer(r'([0-9a-f]+) [bB] (\S+)', sh(NM, '-n', LABO + '/init'))}
        s.v['etat'] = min(int(m.group(1), 16) for m in re.finditer(r'([0-9a-f]+) b etat', sh(NM, '-n', LABO + '/init')))
        s.mem = open('/proc/%d/mem' % s.p.pid, 'rb', 0); s.mem.seek(0x10000000); i = re.search(rb'UXfx\0[\x01-\x20]\0\0[\0\1]{6}', s.mem.read(0x10000000)).start()
        s.base = 0x10000000 + i - s.v['fiche']
    def arreter(s):
        subprocess.run(['pkill', '-f', '^' + LABO + '/sss'])
        while sh('pgrep', '-f', '^' + LABO + '/sss'): time.sleep(.2)
    def fenetre(s):
        r = re.search(r'"ShapeShiftShaver.*?%dx%d\+-?\d+\+-?\d+\s+\+(-?\d+)\+(-?\d+)' % (L, H), sh('xwininfo', '-root', '-tree'))
        if r: s.x, s.y = int(r.group(1)), int(r.group(2))
    def lire(s, nom, k=0, n=4): s.mem.seek(s.base + s.v[nom] + k); return int.from_bytes(s.mem.read(n), 'big')
    def etat(s): return ETATS[s.lire('etat', 0, 2)]
    def vivant(s): return s.p.poll() is None
    def plantages(s): return [x for x in open(LABO + '/journal', 'rb').read().decode('latin1').splitlines() if 'crashed' in x or 'Quitting' in x or 'stuck' in x]
    # écran
    def vue(s, nom=None):
        g = s.m.grab(dict(left=s.x, top=s.y, width=L, height=H)); a = np.frombuffer(g.bgra, np.uint8).reshape(H, L, 4)[:, :, 2::-1].copy()
        if nom: Image.fromarray(a).save(LABO + '/%s.png' % nom)
        return a
    def ecart(s, a, b): d = (a != b).any(axis=2); d[:20, 840:960] = False; return int(d.sum())       # sans l'heure
    # souris, clavier
    def aller(s, x, y): sh('xdotool', 'mousemove', str(s.x + x), str(s.y + y))
    def clic(s, x, y, n=1, bouton=1): s.aller(x, y); time.sleep(.15); sh('xdotool', 'click', '--repeat', str(n), '--delay', '110', str(bouton))
    def touche(s, k): sh('xdotool', 'key', '--delay', '50', k); time.sleep(.12)
    def ecrire(s, t): sh('xdotool', 'type', '--delay', '70', t)
    def tirer(s, a, b, n=8):
        s.aller(*a); time.sleep(.25); sh('xdotool', 'mousedown', '1'); time.sleep(.2)
        for i in range(1, n + 1): s.aller(a[0] + (b[0] - a[0]) * i // n, a[1] + (b[1] - a[1]) * i // n); time.sleep(.02)
        time.sleep(.2); sh('xdotool', 'mouseup', '1')
    def menu(s, x, xi, yi): s.aller(x, 9); time.sleep(.4); sh('xdotool', 'mousedown', '1'); time.sleep(.8); s.aller(xi, yi); time.sleep(.5); sh('xdotool', 'mouseup', '1')
    def devant(s, prog): s.menu(985, 900, MENU[prog]); time.sleep(1.2)
    def coin(s, t=0): s.aller(L - 1, H - 1); time.sleep(t)
    def hors(s): s.aller(600, 500); time.sleep(.25)
    def attendre(s, etat, maxi=8):
        t = time.time()
        while time.time() - t < maxi:
            if s.etat() == etat: time.sleep(.1); return time.time() - t
            time.sleep(.02)
        return 0
    def programmes(s):                               # SimpleText, XPress, ResEdit (68k), Omnis 7, puis le tableau de bord
        d = lambda x, y, t: (s.clic(x, y, 2), time.sleep(t)); c = lambda x, y, t: (s.clic(x, y), time.sleep(t)); k = lambda n, t: (s.touche(n), time.sleep(t))
        d(145, 100, 2.2); d(210, 270, 2.5); s.ecrire('bonjour'); time.sleep(.4)
        c(700, 200, 1.2); d(243, 216, 2); d(467, 232, 7); k('super+n', 1.8); k('Return', 2)
        c(800, 757, 1.2); c(276, 57, 1); d(400, 216, 2.5); c(200, 35, 1); d(213, 100, 2.5); d(852, 440, 2); d(151, 372, 3.5); c(500, 400, 1.8)
        k('Return', 1.2); s.ecrire('Si'); time.sleep(.8); k('Return', 2.5); c(700, 350, 1); d(659, 258, 6)
        s.aller(22, 9); time.sleep(.4); sh('xdotool', 'mousedown', '1'); time.sleep(.6)
        for x, y, t in ((90, 104, 1.2), (260, 104, .5), (246, 471, .6)): s.aller(x, y); time.sleep(t)
        sh('xdotool', 'mouseup', '1'); time.sleep(3.5)

def gestes(l, graine, minutes):
    A = random.Random(graine); journal, arrets, n, menus, vu, t0 = [], {}, 0, 0, 0, time.time()
    pt = lambda: (A.randrange(5, 1015), A.randrange(25, 760)); barre = lambda: (A.choice([100, 300, 600, 900]), A.choice([35, 40, 57, 88, 297, 305, 334]))
    def g_coin():
        l.coin(A.choice([.1, .3, .5, .8, 1.2, 1.8]))
        if A.random() < .8: l.aller(*pt()); time.sleep(A.choice([0, .05, .2]))
    def g_expose(): l.aller(L - 1, 0); time.sleep(.5); l.aller(*pt())
    def g_menu(): l.aller(A.choice([53, 90, 130, 185, 230, 985]), 9); time.sleep(.3); sh('xdotool', 'mousedown', '1'); time.sleep(.3); l.aller(*pt()); sh('xdotool', 'mouseup', '1')
    jeu = [(g_coin, 40), (g_expose, 2), (lambda: l.clic(*pt()), 8), (lambda: l.clic(*pt(), 2), 2), (lambda: l.clic(*barre()), 8), (lambda: (l.clic(*pt(), 1, 3), l.clic(*pt())), 3),
           (lambda: l.touche('super+Tab'), 9), (lambda: l.touche('Escape'), 4), (lambda: l.tirer(barre(), pt()), 8), (g_menu, 4), (lambda: l.menu(985, 900, A.choice(list(MENU.values()))), 6),
           (lambda: l.menu(985, 900, A.choice([27, 45, 61, 61])), 4), (lambda: l.clic(*A.choice([(975, 48), (975, 105), (690, 490)]), 2), 3), (lambda: l.ecrire(A.choice(['a', 'bon'])), 2)]
    sac = [(i, g) for i, (g, p) in enumerate(jeu) for _ in range(p)]
    while time.time() - t0 < minutes * 60:
        i, g = A.choice(sac); journal.append(i); n += 1; g(); time.sleep(A.choice([0, 0, .1, .3])); t = time.time()
        bloque = lambda: l.vivant() and l.etat() not in ('RIEN', 'LIBRE')
        while bloque() and time.time() - t < 6: time.sleep(.05)
        if bloque(): l.vue('bloque'); l.clic(700, 420); time.sleep(3); menus += 1     # un menu resté déroulé arrête tout, c'est normal
        if l.plantages() or not l.vivant() or bloque(): print('ARRÊT après', n, 'gestes', l.plantages(), l.vivant() and l.etat(), journal[-15:]); return 1
        k = l.lire('fiche', BUREAUX), l.lire('fiche', ARRET)
        if k != vu and k[1]: arrets[k[1]] = arrets.get(k[1], 0) + 1
        vu = k
    print('%d gestes, dont %d fois le coin ; bureau dégagé %d fois ; menus refermés : %d ; arrêts signalés : %s' % (n, journal.count(0), l.lire('fiche', BUREAUX), menus, arrets)); return 0

def scene(l):                                        # d14 : le Finder et 4 fenêtres, SimpleText, XPress avec un document et ses palettes
    d = lambda x, y, t: (l.clic(x, y, 2), time.sleep(t)); k = lambda n, t: (l.touche(n), time.sleep(t))
    k('Return', 1.5); d(145, 100, 3); d(210, 270, 3.5); l.ecrire('bonjour'); time.sleep(.5); l.clic(700, 600); time.sleep(1.5)
    d(243, 216, 3); d(466, 232, 10); k('super+n', 2); k('Return', 3)

def scene2(l):                                       # d15, base2.dsk : trois fenêtres du Finder l'une sur l'autre dès le démarrage, jamais vues entières
    d = lambda x, y, t: (l.clic(x, y, 2), time.sleep(t)); k = lambda n, t: (l.touche(n), time.sleep(t))
    k('Return', 2); l.clic(270, 57); time.sleep(1); d(210, 294, 4); l.ecrire('bonjour'); time.sleep(.5); l.clic(700, 600); time.sleep(1.5)
    l.clic(270, 57); time.sleep(1); d(243, 216, 3); d(466, 232, 10); k('super+n', 2); k('Return', 3)

def oublier(l, tout=False):                          # d15 : plus aucune image n'est dite entière ; d16, tout : l'hôte n'en a plus aucune (autres numéros)
    with open('/proc/%d/mem' % l.p.pid, 'r+b', 0) as f:
        for i in range(80):
            a = l.base + l.v['fens'] + TAILLE * i; f.seek(a); d = f.read(12)
            if d[:4] == bytes(4): continue
            if tout: f.seek(a + 8); f.write(struct.pack('>I', struct.unpack('>I', d[8:])[0] + 1000)); f.seek(a + 45); f.write(bytes(2))
            else: f.seek(a + 46); f.write(b'\0')

def expose(l, graine, minutes):                      # d14 : Exposé au hasard, au milieu d'autres gestes ; s'arrête s'il ne se referme pas
    A = random.Random(graine); journal, n, menus, t0 = [], 0, 0, time.time()
    pt = lambda: (A.randrange(5, 1015), A.randrange(25, 760)); haut = lambda: (l.aller(L - 1, 0), time.sleep(A.choice([.35, .6, 1, 1.6])))
    def e_clic(): haut(); l.clic(*pt())
    def e_esc(): haut(); l.touche('Escape')
    def e_coin(): haut(); l.aller(*pt()); time.sleep(.2); haut()
    def e_rien(): haut()                             # le geste suivant arrive pendant qu'il est ouvert
    def e_bas(): haut(); l.coin(A.choice([.2, .6]))  # l'autre coin pendant qu'il est ouvert
    def e_touches(): haut(); l.ecrire('ab'); l.touche('Return'); l.clic(*pt())
    def e_tournee(): oublier(l, A.random() < .7); l.aller(L - 1, 0); time.sleep(A.choice([.25, .3, .4, .6, 1.2, 3])); A.choice([lambda: l.clic(*pt()), lambda: l.touche('Escape'), lambda: None, lambda: l.clic(*pt(), 2)])()
    jeu = [(e_tournee, 12), (e_clic, 14), (e_esc, 6), (e_coin, 6), (e_rien, 6), (e_bas, 3), (e_touches, 3), (lambda: l.clic(*pt()), 6), (lambda: l.touche('super+Tab'), 6),
           (lambda: l.tirer((A.choice([100, 300, 600, 900]), A.choice([30, 35, 53, 57, 300])), pt()), 5), (lambda: l.menu(985, 900, A.choice([27, 45, 61, 61, 82, 100, 119])), 8),
           (lambda: (l.coin(A.choice([.3, .8, 1.5])), l.aller(*pt())), 4), (lambda: l.touche('Escape'), 2), (lambda: l.clic(*pt(), 2), 2)]
    sac = [(i, g) for i, (g, p) in enumerate(jeu) for _ in range(p)]
    ouvert = lambda: l.vivant() and (l.lire('exposeAttend', 0, 1) or l.etat() not in ('RIEN', 'LIBRE'))
    while time.time() - t0 < minutes * 60:
        i, g = A.choice(sac); journal.append(i); n += 1; g(); time.sleep(A.choice([0, .1, .3])); t = time.time()
        if journal[-1] == 4 and A.random() < .7: continue
        while ouvert() and time.time() - t < 6: time.sleep(.05)
        if ouvert(): l.vue('bloque'); l.clic(700, 420); time.sleep(3); menus += 1            # Exposé resté ouvert sans souris : un clic le ferme, c'est normal
        if l.plantages() or not l.vivant() or ouvert(): print('ARRÊT après', n, 'gestes', l.plantages(), l.vivant() and (l.etat(), l.lire('exposeAttend', 0, 1)), journal[-15:]); return 1
    print('%d gestes ; Exposé ouvert %d fois, dont %d avec une tournée ; la dernière %d fenêtres dont %d entières ; refermés par un clic : %d' % (n, l.lire('fiche', 388), l.lire('fiche', 440), l.lire('fiche', 392), l.lire('fiche', 396), menus)); return 0

def sorties(l):
    mauvais = []; tab = lambda: l.touche('super+Tab')
    def tour(t):                                     # après quoi un aller-retour rend le même écran
        l.hors(); a = l.vue(); l.coin(); o = l.attendre('LIBRE'); l.hors(); l.coin(); r = l.attendre('RIEN'); l.hors(); time.sleep(.3); d = l.ecart(a, l.vue()); ok = o and r and d < 700
        print('   aller %.2f s, retour %.2f s, écart %d%s' % (o, r, d, '' if ok else '  <<<<<'))
        if not ok: mauvais.append(t)
    def essai(t, prog, f, delai=None):               # delai : agir pendant que le bureau se dégage
        l.devant('simpletext' if prog != 'simpletext' else 'resedit'); l.devant(prog); l.hors(); l.coin()
        if delai: time.sleep(delai)
        elif not l.attendre('LIBRE'): mauvais.append(t)
        l.aller(700, 420); f(); r = l.attendre('RIEN'); time.sleep(1); print('%-46s remis en %.2f s' % (t, r))
        if not r or l.plantages(): mauvais.append(t); print('<<<<<', l.etat(), l.plantages())
        tour(t)
    for p in ('xpress', 'resedit', 'simpletext', 'omnis', 'uxfixer', 'finder'): essai(p + ', Commande-Tab', p, tab)
    for p in MENU: essai('menu Application : ' + p, 'xpress', lambda: l.menu(985, 900, MENU[p]))
    essai('Esc', 'xpress', lambda: l.touche('Escape')); essai('clic sur le bureau, Commande-Tab', 'xpress', lambda: (l.clic(620, 300), time.sleep(.4), tab()))
    for d in (.35, .6, .9):
        for t, f in (('Esc', lambda: l.touche('Escape')), ('Commande-Tab', tab), ('barre des menus', lambda: (l.clic(150, 9), time.sleep(.5), l.clic(700, 500)))): essai('%s à %.2f s' % (t, d), 'xpress', f, d)
    print('mauvais :', mauvais); return len(mauvais)

def allers(l):
    l.hors(); a = l.vue(); ko = 0
    for k in range(40): l.coin(); o = l.attendre('LIBRE'); l.hors(); l.coin(); r = l.attendre('RIEN'); l.hors(); ko += not o or not r or l.ecart(a, l.vue()) > 40
    print('40 allers-retours, mauvais :', ko, l.plantages()); l.menu(182, 207, 120); t = time.time()
    while l.vivant() and time.time() - t < 30: time.sleep(.5)
    print('éteint' if not l.vivant() else 'PAS ÉTEINT', sh('fsck.hfsplus', '-n', '-f', LABO + '/travail.dsk').strip().splitlines()[-1:]); return ko

if __name__ == '__main__':
    quoi = sys.argv[1] if len(sys.argv) > 1 else ''
    if quoi not in ('gestes', 'sorties', 'allers', 'expose'): sys.exit('gestes GRAINE MINUTES [dr] | sorties [dr] | allers [dr] | expose GRAINE MINUTES [dr]')
    l = Labo('dr' in sys.argv, 'base2.dsk' if 'base2' in sys.argv else 'base.dsk')
    if quoi == 'expose': (scene2 if 'base2' in sys.argv else scene)(l)
    elif quoi != 'allers': l.programmes()
    r = gestes(l, int(sys.argv[2]), float(sys.argv[3])) if quoi == 'gestes' else expose(l, int(sys.argv[2]), float(sys.argv[3])) if quoi == 'expose' else sorties(l) if quoi == 'sorties' else allers(l)
    l.arreter(); sys.exit(bool(r))
