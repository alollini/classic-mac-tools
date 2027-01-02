#!/usr/bin/env python3
# Essai de l'INIT de UX fixer dans un petit Mac OS 9 simulé
# (mac_simule.py) : les coins, voir le bureau, Exposé, avec et sans
# ShapeShiftShaver, les cas prévus, les pannes, puis des actions au hasard.
#   python3 -I ux-fixer/tests/essai_init.py <init.pef> <panneau.pef> [--vues dossier] [--hasard n] [--depart graine]
import os, random, signal, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mac_simule as ms
from mac_simule import Mac, Faute, LARGEUR, HAUTEUR, mouseDown, keyDown, activateEvt, hautNiveau

args = sys.argv[1:]
vues = hasard = None
if '--vues' in args: k = args.index('--vues'); vues = args[k + 1]; del args[k:k + 2]
if '--hasard' in args: k = args.index('--hasard'); hasard = int(args[k + 1]); del args[k:k + 2]
depart = 1000
if '--depart' in args: k = args.index('--depart'); depart = int(args[k + 1]); del args[k:k + 2]
PEF, PANNEAU = (open(a, 'rb').read() for a in args[:2])
signal.alarm(3600)                                   # une boucle sans fin dans l'INIT : l'essai s'arrête là
echecs = 0

def verifier(ok, quoi):
    global echecs
    print('%s : %s' % ('ok' if ok else 'ÉCHEC', quoi))
    if not ok: echecs += 1

CHAMPS = dict(langue=(270, 'B'), plein=(8, 'B'), redessiner=(9, 'B'), rhote=(10, 'B'), expose=(11, 'B'), bureau=(12, 'B'), anime=(13, 'B'),
              pleins=(272, 'I'), hote=(372, 'I'), hotes=(376, 'I'), refus=(380, 'I'), exposes=(388, 'I'), fenetres=(392, 'I'),
              entieres=(396, 'I'), exposeArret=(400, 'I'), bureaux=(404, 'I'), masques=(408, 'I'), poussees=(412, 'I'),
              bureauArret=(416, 'I'), erreurAE=(420, 'i'), sans=(271, 'B'), tournees=(440, 'I'))
SANS_MASQUES, SANS_ENTIERES = 1, 2                  # d15 : fiche.r.sans
MODALE, VIDE, EXCLU, FINDER, DELAI, AE, HOTE = range(1, 8)
BUREAU, EXPOSE, MILIEU = (LARGEUR - 1, HAUTEUR - 1), (LARGEUR - 1, 0), (600, 400)

class Monde(Mac):
    """Finder (deux dossiers, un onglet), Photoshop, SimpleText (rien en
    arrière-plan), XPress devant (deux documents, deux palettes)."""
    def __init__(s, peuple=True, **k):
        super().__init__(PEF, **k)
        s.demarrer()
        if not peuple: return
        f = s.f = s.lancer('Finder', 'MACS', 'FNDR')
        s.fond = f.fenetre('Bureau', (0, 0, HAUTEUR, LARGEUR), 'bureau', False)
        s.onglet = f.fenetre('Lanceur', (HAUTEUR - 18, 30, HAUTEUR, 110), 'onglet')
        s.hd = f.fenetre('Macintosh HD', (60, 60, 400, 560)); s.tourner(3)
        s.docs = f.fenetre('Documents', (200, 300, 600, 860)); s.tourner(3)
        s.p = s.lancer('Adobe Photoshop™ 5.5', '8BIM'); s.ariane = s.p.fenetre('Ariane.tif', (100, 200, 700, 980)); s.tourner(3)
        s.t = s.lancer('SimpleText', 'ttxt', fond=False); s.lisez = s.t.fenetre('Lisez-moi', (120, 500, 500, 1000)); s.tourner(3)
        s.x = s.lancer('QuarkXPress™', 'XPR3')
        s.revue = s.x.fenetre('Revue 84', (40, 20, 740, 800)); s.tourner(3)
        s.cata = s.x.fenetre('Catalogue', (70, 60, 760, 900)); s.tourner(3)
        s.x.fenetre('Outils', (60, 960, 300, 1020), 'palette'); s.x.fenetre('Mesures', (690, 200, 740, 790), 'palette')
        s.lancer('Folder Actions', 'fold', 'appe', faceless=True)
        s.tourner(6); s.vider()
    def lire(s, n):
        a, t = CHAMPS[n]; return s.lit(s.fiche + a, '>' + t)[0]
    def regler(s, n, v): s.ecrit(s.fiche + CHAMPS[n][0], '>B', v)
    def exclure(s, t): s.ecrit_pstr(s.fiche + 14, t)
    def vider(s):
        for p in s.tous: p.vus = []
    def etat(s): return [(p.nom, p.cache, [(g.titre, tuple(g.r), g.active) for g in p.fens]) for p in s.couches]
    def places(s): return {g.titre: tuple(g.r) for p in s.couches for g in p.fens}
    def ordre(s): return [p.nom for p in s.couches if not p.cache]
    def jusque(s, cond, n=200):                      # tours jusqu'à la condition ; -1 si jamais
        for i in range(n):
            if cond(): return i
            s.tour()
        return -1
    def coin(s, c): s.aller(*c)
    def degage(s):                                   # le bureau est dégagé
        return (s.devant() is s.f and all(p.cache for p in s.couches if p is not s.f and p.fens)
                and not any(g.genre == 'doc' and g.r[0] < HAUTEUR for g in s.f.fens))
    def degager(s):
        s.coin(BUREAU); n = s.jusque(s.degage); s.tourner(12); s.aller(*MILIEU); s.tourner(6); return n
    def calme(s, n=60): s.tourner(n); return s
    def montrees(s):                                 # {titre: place} des fenêtres montrées par Exposé
        num = {}
        for p in s.tous:
            for g in p.fens: num[g.adr] = g
        ids = s.numeros()
        return {ids[n].titre: (t, l, b, r) for n, t, l, b, r in s.fiches if n in ids}
    def numeros(s):                                  # numéro d'image -> fenêtre, lu dans la table de l'INIT
        d = bytes(s.uc.mem_read(ms.DONNEES, 0x8000)); res = {}
        for adr, g in s.fenetres.items():
            m = adr.to_bytes(4, 'big'); i = d.find(m)
            while i >= 0:
                n = int.from_bytes(d[i + 8:i + 12], 'big')
                if i % 4 == 0 and 16 <= n < 5000 and int.from_bytes(d[i + 4:i + 6], 'big') < 32 and d[i + 44] <= 1 and d[i + 45] <= 1: res[n] = g
                i = d.find(m, i + 1)
        return res

def scenario(titre, f, **k):
    # (d14 : Exposé vit dans le vrai modèle ; l'ancien, « partout », n'est plus demandé)
    # d15 : la tournée (fenêtres qui passent devant pour leur image) a ses propres scénarios ; ailleurs elle est coupée,
    # pour que ceux d'avant disent toujours la même chose
    tournee = k.pop('tournee', False)
    if os.environ.get('SEUL') and os.environ['SEUL'] not in titre: return      # pour chercher : un scénario à la fois
    try:
        m = Monde(**k)
        if not tournee and k.get('peuple', True): m.regler('sans', SANS_ENTIERES)
        r = f(m)
    except Faute as e: r = 'FAUTE : %s' % e
    except Exception as e: r = 'INATTENDU : %r' % (e,)
    verifier(r is True or r is None, titre + ('' if r in (True, None) else ' -> %s' % (r,)))

def egal(*c):                                        # (nom, obtenu, attendu)...
    d = ['%s = %s au lieu de %s' % x for x in c if x[1] != x[2]]
    return True if not d else ' ; '.join(d)

# ------------------------------------------------------------------ voir le bureau
print('- Voir le bureau')
def b_aller_retour(m):
    av = m.etat(); n = m.degager()
    r = egal(('dégagé', n > 0, True), ('onglet laissé', m.onglet.r[0], HAUTEUR - 18), ('bureaux', m.lire('bureaux'), 1),
             ('masqués', m.lire('masques'), 3), ('écartées', m.lire('poussees'), 2), ('arrêt', m.lire('bureauArret'), 0))
    if r is not True: return r
    m.coin(BUREAU); n2 = m.jusque(lambda: m.etat() == av)
    m.calme()
    print('    %d ticks pour dégager (dont 16 de délai), %d pour revenir%s' % (n, n2, ', photo de l\'écran pendant le passage' if m.version else ''))
    return egal(('revenu', n2 > 0, True), ('comme avant', m.etat(), av), ('incidents', m.incidents, []), ('photo retirée', m.gele, None))
scenario('coin bas-droit : le bureau ; même coin : tout comme avant (places, ordre, fenêtre active)', b_aller_retour)
scenario('de même dans ShapeShiftShaver', b_aller_retour, hote=1)

def b_masque(m):
    visibles = lambda: [e for e in m.etat() if not e[1]]
    m.p.cache = True; m.calculer(); av = visibles(); m.degager()
    r = egal(('masqués', m.lire('masques'), 2)); m.coin(BUREAU); m.calme(80)
    return r if r is not True else egal(('Photoshop toujours masqué', m.p.cache, True), ('les autres comme avant', visibles(), av))
scenario('un programme déjà masqué le reste au retour', b_masque)

def b_delais(m):
    av = m.etat(); m.coin(BUREAU); m.tourner(12); m.aller(*MILIEU); m.calme()
    r = egal(('passage bref', m.etat(), av)); 
    m.aller(900, 700); m.bouton = True; m.coin(BUREAU); m.calme(); m.bouton = False; m.calme()
    r2 = egal(('bouton enfoncé, puis relâché dans le coin', m.etat(), av)); m.aller(*MILIEU); m.tourner(4)
    m.ecrit(0x0BAA, '>h', 0); m.coin(BUREAU); m.calme(); m.ecrit(0x0BAA, '>h', 20); m.aller(*MILIEU); m.tourner(4)
    r3 = egal(('sans barre des menus (jeu)', m.etat(), av))
    m.regler('bureau', 0); m.coin(BUREAU); m.calme(); r4 = egal(('case décochée', m.etat(), av))
    return next((x for x in (r, r2, r3, r4) if x is not True), True)
scenario('coin sans effet : passage bref, bouton enfoncé, barre des menus absente, case décochée', b_delais)

def b_modale(m):
    m.x.fenetre('Imprimer', (200, 200, 400, 600), 'dialogue_titre', False); m.tourner(5); av = m.etat(); m.coin(BUREAU); m.calme()
    return egal(('rien', m.etat(), av), ('raison', m.lire('bureauArret'), MODALE))
scenario('un dialogue attend une réponse : rien', b_modale)

def b_esc(m):
    av = m.etat(); m.degager(); m.vider(); m.touche(27, 0x35); m.calme()
    return egal(('comme avant', m.etat(), av), ('Esc avalée', [v for v in m.f.vus if v[0] == keyDown], []))
scenario('Esc : retour, et le Finder ne la voit pas', b_esc)

def b_esc_tot(m):                                    # pendant que le bureau se dégage
    av = m.etat(); m.coin(BUREAU); m.jusque(lambda: any(p.cache for p in m.couches)); m.aller(*MILIEU); m.vider(); m.touche(27, 0x35); m.calme(90)
    return egal(('comme avant', m.etat(), av), ('Esc avalée', [v for v in m.f.vus if v[0] == keyDown], []), ('photo', m.gele, None))
scenario('Esc pendant que le bureau se dégage : retour aussi', b_esc_tot, hote=1)

def b_change_tot(m):                                 # Commande-Tab pendant que le bureau se dégage
    av = m.places(); m.coin(BUREAU); m.jusque(lambda: any(p.cache for p in m.couches)); m.aller(*MILIEU); m.bascule = m.p; m.calme(120)
    return egal(('Photoshop devant', m.devant() is m.p, True), ('les autres revenus', any(p.cache for p in m.couches), False), ('places', m.places(), av), ('photo', m.gele, None))
scenario('passer dans un autre programme pendant que le bureau se dégage : tout revient', b_change_tot, hote=1)

def b_parti(m):                                      # le Finder devant, et l'utilisateur ailleurs juste après le coin
    m.bascule = m.f; m.calme(10); m.coin(BUREAU); m.jusque(lambda: m.lire('masques') == 0 and m.gele); m.f.dort = m.ticks + 500; m.bascule = m.p; m.aller(*MILIEU); m.tourner(12)
    return egal(('Photoshop devant', m.devant() is m.p, True), ('rien de caché', any(p.cache for p in m.couches), False), ('photo retirée tout de suite', m.gele, None), ('Documents', m.places()['Documents'], (200, 300, 600, 860)))
scenario('l\'utilisateur quitte le Finder juste après le coin : abandon immédiat', b_parti, hote=1)

def b_touche(m):
    av = m.etat(); m.degager(); m.vider(); m.touche(ord('w'), 0x0D, 0x100); m.calme()
    return egal(('comme avant', m.etat(), av), ('avalée', [v for v in m.f.vus if v[0] == keyDown], []))
scenario('Commande-W alors qu\'une fenêtre écartée est active : elle revient, la touche est avalée', b_touche)

def b_bureau_utilisable(m):
    m.degager(); m.clic(700, 300); m.tourner(10); m.vider(); m.touche(ord('a')); m.tourner(10)
    r = egal(('toujours dégagé', m.degage(), True), ('touche vue', len([v for v in m.f.vus if v[0] == keyDown]), 1))
    if r is not True: return r
    vu = []; m.f.sur[keyDown] = lambda e: vu.append(m.places()['Documents'][0]) or True
    m.touche(ord('n'), 0x2D, 0x100); m.calme()
    return egal(('Documents rentrée avant la commande', vu, [200]), ('Finder devant', m.devant() is m.f, True), ('XPress visible', m.x.cache, False))
scenario('bureau cliqué : on y tape ; une commande fait d\'abord rentrer les fenêtres', b_bureau_utilisable)

def b_menu(m):
    m.degager(); vu = []; m.f.sur[mouseDown] = lambda e: vu.append((e[2][1] < 20, m.places()['Macintosh HD'][0], m.gele)) or True
    m.clic(100, 8); m.calme()
    return egal(('fenêtres rentrées avant le menu', vu, [(True, 60, None)]), ('Finder devant', m.devant() is m.f, True),
                ('les autres revenus', any(p.cache for p in m.couches), False), ('incidents', m.incidents, []))
scenario('barre des menus : les fenêtres rentrent avant que le menu se déroule ; le Finder reste devant', b_menu, hote=1)

def b_menu_application(m):
    m.degager(); m.f.sur[mouseDown] = lambda e: setattr(m, 'bascule', m.p) or True          # il y choisit Photoshop
    m.clic(1000, 8); m.calme(120)
    return egal(('Photoshop devant', m.devant() is m.p, True), ('les autres revenus', any(p.cache for p in m.couches), False),
                ('Documents rentrée', m.places()['Documents'][0], 200))
scenario('menu Application : le programme choisi reste devant, le reste revient derrière', b_menu_application)

def b_ailleurs(m, qui=None):                         # Commande-Tab, clic sur une fenêtre... : le Finder reste derrière
    q = getattr(m, qui or 'p'); av = m.places(); m.degager(); devants = []; m.bascule = q
    for i in range(90): m.tour(); devants.append(m.devant().nom)
    suite = [n for i, n in enumerate(devants) if i == 0 or devants[i - 1] != n]
    return egal(('devant', suite, [q.nom] if q.ae else [q.nom, 'Finder', q.nom]), ('les autres revenus', any(p.cache for p in m.couches), False),
                ('places', m.places(), av), ('photo retirée', m.gele, None), ('incidents', m.incidents, []), ('arrêt', m.lire('bureauArret'), 0))
scenario('passer dans un autre programme : tout revient derrière lui, il ne quitte pas le premier plan', b_ailleurs)
scenario('de même dans ShapeShiftShaver', b_ailleurs, hote=1)
def b_ailleurs_ancien(m): m.t.ae = False; return b_ailleurs(m, 't')
scenario('... un programme sans Apple events : le Finder passe devant un instant', b_ailleurs_ancien)

def b_deplacee(m):                                   # la table ne le sait pas encore
    m.lisez.r = [420, 30, 700, 330]; m.lisez.ecrire(); m.p.cache = True; m.calculer(); av = m.etat(); n = m.degager()
    r = egal(('dégagé', n > 0, True), ('masqués', m.lire('masques'), 2)); m.coin(BUREAU); m.calme(80)
    return r if r is not True else egal(('comme avant', [e for e in m.etat() if not e[1]], [e for e in av if not e[1]]), ('Photoshop toujours masqué', m.p.cache, True))
scenario('fenêtre déplacée à l\'insu de la table : masquée quand même, et elle revient', b_deplacee)

def b_refus_devant(m):                               # un dialogue que nous n'avons pas reconnu garde le premier plan
    f = m.x.fenetre('Étrange', (200, 200, 400, 600), 'dialogue'); m.tourner(2)
    m.ecrit(f.adr + 112, '>B', 1); av = m.etat(); m.coin(BUREAU); m.calme(200); r = egal(('rien', m.etat(), av), ('raison', m.lire('bureauArret'), 5))
    m.x.fens.remove(f); m.calculer(); m.aller(*MILIEU); m.bascule = m.f; m.calme(60)
    return r if r is not True else egal(('le Finder devant : rien ne se passe après coup', [p.cache for p in m.couches], [False] * 4), ('Documents', m.places()['Documents'], (200, 300, 600, 860)))
scenario('le Finder ne peut pas passer devant : abandon, et rien ne se passe plus tard', b_refus_devant)

def b_change(m):
    m.degager(); m.touche(27, 0x35); m.tourner(3); m.bascule = m.p; m.calme(120)
    return egal(('Photoshop devant', m.devant() is m.p, True), ('les autres revenus', any(p.cache for p in m.couches), False))
scenario('passer dans un autre programme pendant le retour : il reste devant', b_change)

def b_dossier(m):
    m.degager()
    def ouvre(e):
        if m.sous(e[2]).genre == 'bureau':
            m.entrer(m.f); m.i_SelectWindow(m.hd.adr); m.activer_dus(m.f); return True
    m.f.sur[mouseDown] = ouvre; m.clic(700, 300); m.calme()
    return egal(('Macintosh HD', (tuple(m.hd.r), m.hd.active), ((60, 60, 400, 560), True)), ('Finder devant', m.devant() is m.f, True),
                ('les autres revenus', any(p.cache for p in m.couches), False))
scenario('ouvrir un dossier dont la fenêtre est écartée : elle revient, active', b_dossier)

def b_nouvelle(m):
    av = m.places(); m.degager(); m.clic(700, 300); m.tourner(8); w = m.f.fenetre('Dossier neuf', (300, 300, 500, 700)); m.calme(20)
    r = egal(('toujours ouvert', all(p.cache for p in (m.x, m.p, m.t)), True)); m.coin(BUREAU); m.calme(90); ap = m.places()
    return r if r is not True else egal(('nouvelle fenêtre en place', ap.pop('Dossier neuf'), (300, 300, 500, 700)), ('les autres', ap, av), ('XPress devant', m.devant() is m.x, True))
scenario('ouvrir un autre dossier : le bureau reste dégagé ; au retour, la nouvelle fenêtre garde sa place', b_nouvelle)

def b_lancer(m):
    av = m.places(); m.degager(); w = m.lancer('Omnis 7', 'Q7$$'); w.fenetre('Clients', (50, 50, 500, 700)); m.calme(120); ap = m.places(); ap.pop('Clients')
    return egal(('Omnis devant', m.devant() is w, True), ('places', ap, av), ('masqués', any(p.cache for p in m.couches), False), ('photo retirée', m.gele, None))
scenario('ouvrir un document du bureau : son programme reste devant, tout revient derrière lui', b_lancer, hote=1)

def b_eteindre(m):
    av = m.places(); m.degager(); vu = []
    m.f.sur[hautNiveau] = lambda e: e[2] == b'quit' and (vu.append(m.places()['Documents'][0]) or True)
    m.f.evts.append((hautNiveau, 0x61657674, b'quit', 0, None)); m.calme()
    return egal(('rentrées avant que le Finder quitte', vu, [200]), ('places', m.places(), av), ('masqués', any(p.cache for p in m.couches), False))
scenario('le Finder quitte (extinction) : ses fenêtres sont rentrées avant', b_eteindre)

def b_ae(m):
    av = m.etat(); m.ae_refuse = -903; m.coin(BUREAU); m.calme(80); r = egal(('erreur', m.lire('erreurAE'), -903), ('raison', m.lire('bureauArret'), AE))
    m.aller(*MILIEU); m.tourner(5); m.coin(BUREAU); m.calme(90)
    return r if r is not True else egal(('comme avant', m.etat(), av))
scenario('Apple events refusés : dit au tableau de bord, et le retour marche', b_ae)
def b_ae_sans_effet(m):
    av = m.etat(); m.ae_perdus = True; m.coin(BUREAU); m.calme(80); m.aller(*MILIEU); m.tourner(5); m.coin(BUREAU); m.calme(90)
    return egal(('comme avant', m.etat(), av))
scenario('Apple events sans effet : le retour marche', b_ae_sans_effet)
def b_ae_direct(m):
    av = m.etat(); m.ae_direct = True; n = m.degager(); r = egal(('dégagé', m.degage(), True), ('arrêt', m.lire('bureauArret'), 0))
    m.coin(BUREAU); m.calme(120); return r if r is not True else egal(('comme avant', m.etat(), av))
scenario('Apple events traités aussitôt, sans passer par la file : marche aussi', b_ae_direct)
def b_coercion(m): m.coercion = False; return egal(('dégagé', m.degager() > 0, True))
scenario('désignation d\'objet sans conversion par Mac OS : dégagé quand même', b_coercion)

def b_finder_sourd(m):
    av = m.etat(); m.coin(BUREAU); m.jusque(lambda: m.docs.r[0] > 1000); m.f.bloque = True; m.tourner(900); m.f.bloque = False; m.aller(*MILIEU); m.calme(150)
    if m.degage(): m.coin(BUREAU); m.calme(150)
    return egal(('aucune fenêtre perdue', m.places(), {t: r for _, _, l in av for t, r, _ in l}), ('masqués', any(p.cache for p in m.couches), False))
scenario('le Finder ne répond plus pendant 15 s au pire moment : rien n\'est perdu', b_finder_sourd, hote=1)

def b_quitte(m):
    m.degager(); m.quitter(m.p); m.coin(BUREAU); m.calme(100)
    return egal(('incidents', m.incidents, []), ('ordre', m.ordre(), ['QuarkXPress™', 'SimpleText', 'Finder']))
scenario('un programme quitte pendant ce temps : le retour s\'en passe', b_quitte)

def b_finder_devant(m):
    m.bascule = m.f; m.calme(10); av = m.etat(); m.degager(); m.coin(BUREAU); m.calme(90)
    return egal(('comme avant', m.etat(), av), ('Finder devant', m.devant() is m.f, True))
scenario('depuis le Finder : il est encore devant au retour', b_finder_devant)

def b_vide(m):
    for p in (m.x, m.p, m.t): m.quitter(p)
    m.f.fens = [m.onglet, m.fond]; m.calculer(); m.tourner(5); m.coin(BUREAU); m.calme()
    return egal(('raison', m.lire('bureauArret'), VIDE), ('photo', m.gele, None), ('bureaux', m.lire('bureaux'), 0))
scenario('bureau déjà libre : rien à faire', b_vide, hote=1)

def b_classic(m):
    return egal(('pas de tâche', m.vbl, None))
def b_amorce(m):
    m.pm = False; p = ms.Programme(m, 'Extension', 'INIT'); m.couches.append(p)
    m.i_GetCurrentProcess = lambda a: (_ for _ in ()).throw(Faute('Process Manager absent'))
    for w in (mouseDown, keyDown, 0, 15): m.filtre(p, w)
scenario('avant le Process Manager (extensions) : ses fonctions ne sont pas appelées', b_amorce, peuple=False)

# ------------------------------------------------------------------ Exposé
print('- Exposé')
def e_sans(m):
    av = m.etat(); m.coin(EXPOSE); m.calme(80)
    return egal(('rien', m.etat(), av), ('exposes', m.lire('exposes'), 0), ('opérations de la version 2', [o for o in m.journal if o > 5], []))
scenario('sans ShapeShiftShaver : rien', e_sans)
scenario('ShapeShiftShaver, interface 1 : rien, et aucune demande de la version 2', e_sans, hote=1)

def photos_justes(m):                                # chaque point connu est bien celui de la fenêtre
    f = []
    for n, g in m.numeros().items():
        if n in m.photos and g.genre in ('doc', 'nue') and g.prog.vivant and g in g.prog.fens:
            im, connu = m.photos[n]
            if im.shape != g.image().shape: continue
            bon = (im == g.image()).all(axis=2)
            for q in g.prog.fens:                    # ses palettes sont prises avec elle
                if q.genre == 'palette':
                    t, l = q.r[0] - g.r[0], q.r[1] - g.r[1]
                    bon[max(0, t):max(0, t + q.r[2] - q.r[0]), max(0, l):max(0, l + q.r[3] - q.r[1])] = True
            coins = 4                                # l'ombre : deux points hors de la fenêtre
            if int((connu & ~bon).sum()) > coins: f.append('%s : %d points faux' % (g.titre, int((connu & ~bon).sum())))
    return f

def ouvrir(m, f=None, attente=54):                   # ouvre Exposé ; f est joué une fois les fenêtres en place
    m.coin(EXPOSE)
    if f: m.dans(attente, f)

def cliquer(m, titre):
    def g():
        t, l, b, r = m.montrees()[titre]; m.clic((l + r) // 2, (t + b) // 2)
    return g

def e_ouvre(m):
    av = m.etat(); vu = {}
    def regarde():
        vu.update(m.montrees()); m.photo_prise = photos_justes(m)
        if vues: m.vue().save(os.path.join(vues, 'expose.png'))
    ouvrir(m, regarde); m.dans(60, lambda: m.aller(5, 400)); m.dans(62, lambda: m.clic(5, 400)); m.calme(125)
    zs = list(vu.values())
    touche = any(a[1] < b[3] and b[1] < a[3] and a[0] < b[2] and b[0] < a[2] for i, a in enumerate(zs) for b in zs[:i])
    ech = lambda t: (vu[t][3] - vu[t][1]) / {g.titre: g.r[3] - g.r[1] for p in m.couches for g in p.fens}[t]
    return egal(('fenêtres', sorted(vu), ['Ariane.tif', 'Catalogue', 'Documents', 'Lisez-moi', 'Macintosh HD', 'Revue 84']),
                ('recouvrement', touche, False), ('images fausses', m.photo_prise, []),
                ('la plus récente la moins réduite', max(vu, key=ech), 'Catalogue'), ('la plus ancienne la plus réduite', min(vu, key=ech), 'Macintosh HD'),
                ('comme avant', m.etat(), av), ('image retirée', m.gele, None), ('clic avalé', [v for v in m.x.vus if v[0] == mouseDown], []),
                ('noms oubliés', [n for n in m.photos if n >= 0x40000000], []))
scenario('coin haut-droit : toutes les fenêtres, sans palettes, images justes ; clic à côté : tout comme avant', e_ouvre, hote=1002)

def e_flottante(m):                                  # une fenêtre flottante, inconnue de la table (programme de fond)
    b = next(p for p in m.tous if p.faceless); b.fenetre('Barre', (100, 100, 300, 160), 'palette'); m.p.fenetre('Neuve.tif', (90, 90, 600, 800)); m.bascule = m.p; m.calme(20)
    ouvrir(m, lambda: m.touche(27, 0x35)); m.calme(100)
    return egal(('images fausses', photos_justes(m), []), ('image de Neuve.tif', any(g.titre == 'Neuve.tif' and n in m.photos for n, g in m.numeros().items()), True))
scenario('fenêtre flottante d\'un programme de fond : elle n\'est pas prise pour le contenu', e_flottante, hote=1002)

def e_clic(m):
    ouvrir(m, cliquer(m, 'Documents')); m.calme(150)
    return egal(('Finder devant', m.devant() is m.f, True), ('Documents active', m.docs.active, True), ('ordre', m.ordre()[:2], ['Finder', 'QuarkXPress™']),
                ('image retirée', m.gele, None), ('XPress n\'a pas vu le clic', [v for v in m.x.vus if v[0] == mouseDown], []), ('arrêt', m.lire('exposeArret'), 0),
                ('places', m.places()['Documents'], (200, 300, 600, 860)), ('noms oubliés', [n for n in m.photos if n >= 0x40000000], []))
scenario('clic sur une fenêtre d\'un autre programme : il passe devant, elle est active', e_clic, hote=1002)
def e_clic2(m):
    ouvrir(m, cliquer(m, 'Macintosh HD')); m.calme(150)
    return egal(('Finder devant', m.devant() is m.f, True), ('fenêtre active', [g.titre for g in m.f.fens if g.active], ['Macintosh HD']),
                ('ordre des fenêtres', [g.titre for g in m.f.fens][:3], ['Macintosh HD', 'Documents', 'Lanceur']))
scenario('... même si ce n\'était pas la première de ce programme', e_clic2, hote=1002)
def e_clic3(m):
    ouvrir(m, cliquer(m, 'Lisez-moi')); m.calme(150)
    return egal(('SimpleText devant', m.devant() is m.t, True), ('image retirée', m.gele, None))
scenario('... et si ce programme ne travaille pas en arrière-plan', e_clic3, hote=1002)

def e_palettes(m):
    m.vider(); ouvrir(m, cliquer(m, 'Revue 84')); m.calme(150)
    return egal(('fenêtres de XPress', [(g.titre, g.active) for g in m.x.fens], [('Mesures', True), ('Outils', True), ('Revue 84', True), ('Catalogue', False)]),
                ('événements d\'activation', [v for v in m.x.vus if v[0] == activateEvt], [(activateEvt, m.cata.adr), (activateEvt, m.revue.adr)]), ('image retirée', m.gele, None))
scenario('XPress, autre document : activé, les palettes restent devant', e_palettes, hote=1002)

def sans_effet(agir):
    def g(m):
        av = m.etat(); m.vider(); ouvrir(m, lambda: agir(m)); m.calme(120); k = m.montres; m.calme(60)
        return egal(('ouvert', m.lire('exposes'), 1), ('comme avant', m.etat(), av), ('refermé', (m.gele, m.montres), (None, k)),
                    ('rien de vu', [v for v in m.x.vus if v[0] in (mouseDown, keyDown)], []), ('incidents', m.incidents, []))
    return g
scenario('Esc : tout comme avant', sans_effet(lambda m: m.touche(27, 0x35)), hote=1002)
def meme_coin(m): m.aller(700, 300); m.dans(10, lambda: m.coin(EXPOSE))
scenario('même coin : tout comme avant', sans_effet(meme_coin), hote=1002)
def e_glisse(m):                                     # bouton enfoncé sur une fenêtre, relâché ailleurs : sans effet
    av = m.etat(); vu = []
    def a():
        t, l, b, r = m.montrees()['Documents']; m.aller((l + r) // 2, (t + b) // 2); m.appuyer(); m.dans(3, lambda: m.aller(3, 700)); m.dans(6, m.relacher)
        m.dans(10, lambda: vu.append(m.gele)); m.dans(12, lambda: m.touche(27, 0x35))
    ouvrir(m, a); m.calme(120)
    return egal(('toujours ouvert après', vu, ['montre']), ('comme avant', m.etat(), av))
scenario('bouton relâché ailleurs : sans effet', e_glisse, hote=1002)
def e_oubli(m):
    av = m.etat(); d = m.ticks; m.coin(EXPOSE); m.dans(30, lambda: m.aller(*MILIEU)); m.jusque(lambda: m.lire('exposes') and m.gele is None, 400)
    return egal(('refermé après une minute', 3600 < m.ticks - d < 3800, True), ('comme avant', m.etat(), av), ('chien de garde', m.incidents, []))
scenario('une minute sans rien : refermé', e_oubli, hote=1002)

def e_modale(m):
    m.x.fenetre('Enregistrer', (200, 200, 400, 600), 'dialogue', False); m.tourner(5); m.coin(EXPOSE); m.calme()
    return egal(('exposes', m.lire('exposes'), 0), ('raison', m.lire('exposeArret'), MODALE))
scenario('un dialogue attend une réponse : rien', e_modale, hote=1002)
def e_modale_ailleurs(m):
    m.p.fenetre('Taille de l\'image', (200, 200, 400, 600), 'dialogue_titre', False).active = False; m.tourner(5)
    ouvrir(m, cliquer(m, 'Ariane.tif')); m.calme(150)
    return egal(('Photoshop devant', m.devant() is m.p, True), ('son dialogue reste le premier', m.p.fens[0].titre, 'Taille de l\'image'), ('image retirée', m.gele, None))
scenario('le programme choisi a un dialogue ouvert : il passe devant, le dialogue reste le premier', e_modale_ailleurs, hote=1002)

def e_exclu(m):
    m.exclure('Photoshop'); vu = []; ouvrir(m, lambda: (vu.extend(m.montrees()), m.touche(27, 0x35))); m.calme(100)
    r = egal(('Ariane absente', 'Ariane.tif' in vu, False), ('les autres', len(vu), 5))
    m.exclure('xpress'); m.aller(*MILIEU); m.tourner(5); m.coin(EXPOSE); m.calme()
    return r if r is not True else egal(('exclu devant : rien', m.lire('exposes'), 1), ('raison', m.lire('exposeArret'), EXCLU))
scenario('programmes exclus : absents d\'Exposé ; devant, rien ne se passe', e_exclu, hote=1002)
def e_nue(m):                                        # Omnis : fenêtre sans barre de titre ni case de fermeture
    o = m.lancer('Omnis 7', 'Q7$$'); n = o.fenetre('Clients', (60, 60, 500, 800), 'nue', False); m.tourner(5)
    vu = []; ouvrir(m, lambda: (vu.extend(m.montrees()), m.touche(27, 0x35))); m.calme(100)
    m.aller(*MILIEU); m.tourner(5); r = egal(('montrée', 'Clients' in vu, True), ('les autres', len(vu), 7), ('arrêt', m.lire('exposeArret'), 0))
    m.coin(BUREAU); m.calme(80); return r if r is not True else egal(('bureau dégagé', m.degage(), True), ('arrêt', m.lire('bureauArret'), 0))
scenario('fenêtre sans barre de titre (Omnis) devant : ni dialogue ni palette', e_nue, hote=1002)
def e_masque(m):
    m.p.cache = True; m.calculer(); vu = []; ouvrir(m, lambda: (vu.extend(m.montrees()), m.touche(27, 0x35))); m.calme(100)
    return egal(('Ariane absente', 'Ariane.tif' in vu, False), ('les autres', len(vu), 5))
scenario('programme masqué, case « Programmes masqués » décochée : absent d\'Exposé, comme dans Tiger', lambda m: (m.regler('sans', SANS_MASQUES | SANS_ENTIERES), e_masque(m))[1], hote=1002)
def e_masque_montre(m):                              # d15 : par défaut il est montré, avec sa dernière image ; un clic le fait revenir
    m.bascule = m.p; m.basculer(); m.tourner(330); m.bascule = m.x; m.basculer(); m.tourner(8)       # Photoshop a été devant plus de 5 s : il a son image
    m.p.cache = True; m.calculer(); m.tourner(4); vu = []
    ouvrir(m, lambda: (vu.extend(m.montrees()), cliquer(m, 'Ariane.tif')())); m.calme(150)
    return egal(('Ariane montrée', 'Ariane.tif' in vu, True), ('toutes', len(vu), 6), ('Photoshop devant, remontré', (m.couches[0].nom, m.p.cache), ('Adobe Photoshop™ 5.5', False)))
scenario('programme masqué : montré quand même, et un clic le fait revenir', e_masque_montre, hote=1002)
def e_tournee(m):                                    # d15 : derrière l'image, chaque fenêtre couverte passe devant, est prise, retourne à sa place
    av = m.etat(); k = len(m.x.vus)
    ouvrir(m, lambda: m.touche(27, 0x35), attente=260); m.calme(140); m.regler('sans', SANS_ENTIERES); m.aller(*MILIEU); m.calme(30); ouvrir(m, lambda: m.touche(27, 0x35)); m.calme(100)
    act = [v[1] for v in m.x.vus[k:] if v[0] == 8]
    return egal(('une tournée', m.lire('tournees'), 1), ('toutes entières', (m.lire('fenetres'), m.lire('entieres')), (6, 6)), ('tout comme avant', m.etat(), av),
                ('images fausses', photos_justes(m), []), ('XPress : autant de fenêtres désactivées qu\'activées, la dernière activée est celle d\'avant', (len(act) % 2, act[-1:] if act else [m.cata.adr]), (0, [m.cata.adr])))
scenario('la tournée : toutes les images entières, programmes et fenêtres dans le même ordre après', e_tournee, hote=1002, tournee=True)
def e_tournee_clic(m):                               # un clic pendant la tournée : elle rentre d'abord, puis le clic vaut comme dans Exposé
    av = m.etat(); m.coin(EXPOSE); m.dans(24, lambda: m.clic(5, 400)); m.calme(260)
    return egal(('tout comme avant', m.etat(), av), ('refermé', m.gele, None), ('clic avalé', [v for v in m.x.vus if v[0] == mouseDown], []))
scenario('... un clic à côté pendant la tournée : elle rentre, tout est comme avant, le clic n\'atteint aucune fenêtre', e_tournee_clic, hote=1002, tournee=True)
def e_tournee_lance(m):                              # un programme jamais vu devant : on ne sait pas qui est sur qui, on ne visite personne
    q = m.lancer('Derrière', 'DERR'); g = q.fenetre('Lancé derrière', (300, 100, 500, 400)); m.couches.remove(q); m.couches.append(q)
    g.active = False; g.ecrire(); m.cata.active = True; m.cata.ecrire(); m.calculer(); m.tourner(4)
    av = m.etat(); ouvrir(m, lambda: m.touche(27, 0x35), attente=200); m.calme(140)
    return egal(('tout comme avant', m.etat(), av))
scenario('... un programme lancé derrière, jamais vu devant : aucun programme n\'est visité', e_tournee_lance, hote=1002, tournee=True)

def e_rapide(m):                                     # SimpleText ne répond pas : attendu une fois, pas deux
    t = []
    for _ in range(2):
        k = m.lire('exposes'); m.coin(EXPOSE); d = m.ticks; m.dans(60, lambda: m.touche(27, 0x35)); m.dans(1, lambda: None)
        m.dans(16, lambda: None); m.debut = None
        def sonde(m=m, d=d):
            if m.gele == 'montre': t.append(m.ticks - d)
            else: m.dans(1, sonde)
        m.dans(1, sonde); m.calme(130); m.aller(*MILIEU); m.calme(620)
    print('    première image %d ticks après l\'arrivée dans le coin, puis %d la fois suivante (dont 16 de délai)' % tuple(t))
    return egal(('plus vite', t[1] <= t[0] and t[1] <= 22, True))
scenario('un programme qui ne répond pas n\'est attendu qu\'une fois', e_rapide, hote=1002)

def e_refus(m): m.millions = False; av = m.etat(); m.coin(EXPOSE); m.calme(); return egal(('raison', m.lire('exposeArret'), HOTE), ('comme avant', m.etat(), av), ('image', m.gele, None))
scenario('écran pas en millions de couleurs : l\'hôte refuse, rien ne reste affiché', e_refus, hote=1002)
def e_anime(m):
    m.regler('anime', 0); ouvrir(m, lambda: m.touche(27, 0x35)); m.calme(100); return egal(('ouvert', m.lire('exposes'), 1), ('peu d\'images', m.montres < 6, True))
scenario('animation décochée : tout de suite en place', e_anime, hote=1002)
def e_beaucoup(m):
    for i in range(70): m.f.fenetre('Dossier %d' % i, (50 + i * 5, 40 + i * 7, 250 + i * 5, 340 + i * 7)) if i < 40 else m.p.fenetre('Image %d' % i, (60 + i, 40 + i, 300 + i, 400 + i))
    m.tourner(20); vu = []; ouvrir(m, lambda: (vu.extend(m.montrees()), m.touche(27, 0x35)), 60); m.calme(140)
    return egal(('au plus 48', len(vu), 48), ('compte', m.lire('fenetres'), 48))
scenario('76 fenêtres : les 48 du dessus', e_beaucoup, hote=1002)
def e_fermee(m):
    n = {g.titre: k for k, g in m.numeros().items()}['Catalogue']; m.x.fens.remove(m.cata); m.calculer(); m.bascule = m.p; m.calme(10)
    return egal(('image oubliée', n in m.photos, False))
scenario('fenêtre fermée : son image est oubliée', e_fermee, hote=1002)
def e_coins_melanges(m):
    av = m.etat(); m.degager(); m.coin(EXPOSE); m.calme(); r = egal(('Exposé, bureau dégagé : rien', m.lire('exposes'), 0)); m.coin(BUREAU); m.calme(100)
    return r if r is not True else egal(('comme avant', m.etat(), av))
scenario('les deux coins ne se mélangent pas', e_coins_melanges, hote=1002)

# ------------------------------------------------------------------ d10 : le déplacement plein
print('- Déplacement d\'une fenêtre (d10)')
def d_glisser(m):
    m.bascule = m.p; m.calme(10); m.entrer(m.p); m.bouton = True; m.aller(300, 110); f = m.ariane
    for i in range(20): m.dans(i + 1, lambda i=i: m.aller(300 + 5 * i, 110 - 2 * i))
    m.dans(24, m.relacher)
    r = m.allouer(8); m.ecrit(r, '>4h', 24, 4, HAUTEUR - 4, LARGEUR - 4)
    m.appel(m.lit(m.traps[0xA925], '>I')[0], f.adr, 110 << 16 | 300, r, pile=m.p.pile)
    m.calme(20)
    return egal(('place', tuple(f.r), (100 - 38, 200 + 95, 700 - 38, 980 + 95)), ('plein', m.lire('pleins'), 1), ('image retirée', m.gele, None),
                ('mené par l\'hôte', m.lire('hotes'), 1 if m.version else 0), ('refus', m.lire('refus'), 0))
scenario('sans hôte : la fenêtre suit la souris', d_glisser)
scenario('mené par ShapeShiftShaver, interface 1', d_glisser, hote=1)
scenario('... et interface 2', d_glisser, hote=1002)

# ------------------------------------------------------------------ le tableau de bord
print('- Tableau de bord')
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'outils'))
import faire_tdb as tdb
N = {n: i + 1 for i, n in enumerate('plein redessiner hote ehote bureau ebureau expose anime eexpose texclues exclues etat aide version langue'.split())}

def panneau(m, messages):                            # (message, élément)... ; rend le dialogue
    m.textes_str = {-4064: tdb.TEXTES, -4063: tdb.TEXTES_FR}
    if not hasattr(m, 'panneau'):
        m.panneau = m.charger(PANNEAU, ms.CODE + 0x40000, ms.DONNEES + 0x40000); m.dialogue, m.gris = {}, {}; m.entrer(m.tous[0])
    for msg, item in messages: m.appel(m.panneau, msg, item + 5, 5, 0, 0, 0, 0x3000, pile=m.tous[0].pile)
    return {n: m.dialogue.get(i + 5) for n, i in N.items()}, {n: m.gris.get(i + 5) for n, i in N.items()}
OUVRE, CLIC, REPOS = 0, 1, 3

def t_sans(m):
    d, g = panneau(m, [(OUVRE, 0)]); print('    Exposé : « %s »' % d['eexpose']); m.degager(); d, _ = panneau(m, [(REPOS, 0)]); print('    Bureau : « %s »' % d['ebureau'])
    return egal(('cases', [d[n] for n in ('plein', 'hote', 'bureau', 'expose', 'anime')], [1] * 5), ('Exposé grisé', (g['expose'], g['anime'], g['bureau']), (True, True, False)),
                ('pourquoi', 'ShapeShiftShaver r80' in d['eexpose'], True), ('bureau', '3 programmes masqués, 2 fenêtres' in d['ebureau'], True))
scenario('sans ShapeShiftShaver : Exposé grisé, avec la raison ; compteurs du bureau', t_sans)
def t_avec(m):
    panneau(m, [(OUVRE, 0)]); ouvrir(m, lambda: m.touche(27, 0x35)); m.calme(100); d, g = panneau(m, [(REPOS, 0)]); print('    Exposé : « %s »' % d['eexpose'])
    panneau(m, [(CLIC, N['expose']), (CLIC, N['anime'])])
    return egal(('Exposé permis', (g['expose'], g['anime']), (False, False)), ('compteurs', '1 fois.' in d['eexpose'] and '6 fenêtres' in d['eexpose'], True),
                ('décoché aussitôt dans l\'INIT', (m.lire('expose'), m.lire('anime'), m.lire('bureau')), (0, 0, 1)))
scenario('interface 2 : Exposé permis ; une case s\'applique tout de suite', t_avec, hote=1002)
def t_erreurs(m):
    m.ae_refuse = -903; m.coin(BUREAU); m.calme(60); d, _ = panneau(m, [(OUVRE, 0)]); print('    Bureau : « %s »' % d['ebureau'])
    return egal(('dit', 'refusé' in d['ebureau'] and '-903' in d['ebureau'], True))
scenario('ce qui a manqué est écrit', t_erreurs)
def t_langue(m):                                     # d13 : la langue du système, puis celle qu'on choisit
    def titres(): return m.titres.get(5 + N['plein']), m.dialogue.get(5 + N['aide'])
    m.pays = 0; m.titres = {}; panneau(m, [(OUVRE, 0)]); us, choix_us = titres(), m.dialogue[5 + N['langue']]
    m.pays = 1; panneau(m, [(OUVRE, 0)]); fr, choix_fr = titres(), m.dialogue[5 + N['langue']]; rien = m.lire('langue')
    m.dialogue[5 + N['langue']] = 1; d, _ = panneau(m, [(CLIC, N['langue'])]); en, garde = titres(), m.lire('langue')
    m.pays = 1; panneau(m, [(OUVRE, 0)]); encore = titres()
    return egal(('système anglais', us, (tdb.TEXTES[34], tdb.TEXTES[41])), ('menu', (choix_us, choix_fr), (1, 2)), ('système français', fr, (tdb.TEXTES_FR[34], tdb.TEXTES_FR[41])),
                ('pas de choix, rien de noté', rien, 0), ('anglais choisi : aussitôt', en, us), ('noté', garde, 1), ('ligne d\'état aussi', d['etat'].startswith('Loaded.'), True), ('gardé malgré le système', encore, us))
scenario('la langue du système d\'abord ; un choix est gardé', t_langue)
def t_power():                                       # d13 : Power Windows actif : rien n'est installé, et le tableau de bord le dit
    rendus = []
    for dossiers, attendu in (({'ctrl': [('Memory', 'mmry'), ('Power Windows', 'pWin')]}, 4), ({'ctrl': [('Autre nom', 'pWin')]}, 4), ({'ctrl': [('Sound', 'soun')], 'extn': [('Power Windows 2.4.5', '????')]}, 4),
                              ({'ctrl': [('Power Windows', None), ('Memory', 'mmry')], 'extn': [('Kaleidoscope', 'Acid')]}, None)):
        m = Mac(PEF); m.dossiers = dossiers; m.appel(m.entree, pile=ms.PILES + 0x1F000)
        rendus.append(m.fiche == attendu if attendu else m.fiche > 255)
    return rendus == [True] * 4
print('%s : Power Windows actif : pas chargé ; un dossier de ce nom ne trompe pas' % ('ok' if t_power() else 'ÉCHEC')); echecs += not t_power()

def t_controle():                                    # d17 : Contrôle tenue : pas chargé, et une phrase, dans la langue du système ; sinon, rien
    r = []
    for pays, tenue, attendu in ((1, True, [tdb.TEXTES_FR[44]]), (0, True, [tdb.TEXTES[44]]), (1, False, None)):
        m = Mac(PEF); m.pays = pays; m.textes_str = {tdb.ID: tdb.TEXTES, tdb.ID + 1: tdb.TEXTES_FR}
        if tenue: m.touches.add(0x3B)
        m.appel(m.entree, pile=ms.PILES + 0x1F000); r.append((m.notes == attendu, (m.fiche < 256) == tenue))
    return r == [(True, True)] * 3
print('%s : Contrôle tenue au démarrage : pas chargé, et il le dit une fois' % ('ok' if t_controle() else 'ÉCHEC')); echecs += not t_controle()

# ------------------------------------------------------------------ au hasard
def hasards(graine, hote):
    m = Monde(hote=hote, graine=graine); R = random.Random(graine); ref = m.places(); fait = []
    def act(n, f): fait.append(n); f()
    for _ in range(45):
        c = R.random(); x, y = R.randint(0, LARGEUR - 1), R.randint(0, HAUTEUR - 1)
        if c < .2: act('bureau', lambda: m.coin(BUREAU))
        elif c < .4: act('exposé', lambda: m.coin(EXPOSE))
        elif c < .6: act('clic %d %d' % (x, y), lambda: m.clic(x, y))
        elif c < .7: act('touche', lambda: m.touche(R.choice([27, 97, 119]), R.choice([0x35, 0, 13]), R.choice([0, 0x100])))
        elif c < .75: act('devant', lambda: setattr(m, 'bascule', R.choice(m.couches)))
        elif c < .8: act('masque', lambda: m.couches[-1] is not m.devant() and (setattr(m.couches[-1], 'cache', not m.couches[-1].cache), m.calculer()))
        elif c < .84: act('sourd', lambda: (lambda p: (setattr(p, 'bloque', True), m.dans(R.randint(5, 200), lambda: setattr(p, 'bloque', False))))(R.choice(m.couches)))
        elif c < .88 and len(m.couches) > 2: act('quitte', lambda: m.quitter(R.choice([p for p in m.couches if p is not m.f])))
        elif c < .92: act('fenêtre', lambda: m.devant().fenetre('N%d' % len(fait), (y // 2 + 20, x // 2, y // 2 + 200, x // 2 + 300)))
        else: act('aller', lambda: m.aller(x, y))
        m.tourner(R.choice([1, 2, 5, 20, 40, 70]))
    for p in m.couches: p.bloque = False
    m.aller(*MILIEU); m.calme(200)
    if any(g.r[0] > 10000 for g in m.f.fens):        # resté dégagé : on revient
        m.coin(BUREAU); m.calme(250)
    perdues = [g.titre for p in m.couches for g in p.fens if g.r[0] > 10000]
    faux = photos_justes(m) if hote == 1002 else []
    if perdues or m.gele or faux: raise Faute('perdues %s, image %s, fausses %s ; %s' % (perdues, m.gele, faux, fait))

n = 24 if hasard is None else hasard
print('- Au hasard : %d suites de 45 actions' % n)
t0, bons = time.time(), 0
for g in range(n):
    h = (0, 1, 1002)[g % 3]
    try: hasards(depart + g, h); bons += 1
    except Faute as e: print('  suite %d (hôte %d) : %s' % (depart + g, h, e))
verifier(bons == n, '%d suites sans faute : ni fenêtre perdue, ni image restée, ni image fausse, ni mémoire, régions ou curseur oubliés' % bons)
print('INIT : %d échec(s)' % echecs if echecs else 'INIT : tout est bon')
sys.exit(1 if echecs else 0)
