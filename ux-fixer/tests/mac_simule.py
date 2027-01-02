# mac_simule.py - un petit Mac OS 9 simulé, pour essayer l'INIT de UX fixer tel
# qu'il est livré : le vrai fragment PowerPC (PEF) tourne dans un processeur
# émulé (Unicorn), et ce fichier joue le rôle du système : programmes, couches,
# fenêtres, régions, événements, Apple events, Finder, et l'interface 'SSSw' de
# ShapeShiftShaver (versions 1 et 2). Utilisé par essai_init.py.
#
# Ce n'est pas Mac OS : il fait ce que dit Inside Macintosh, et se plaint quand
# l'INIT demande autre chose (adresse hors mémoire, région ou curseur non rendu,
# appel interdit sous interruption, image prise au mauvais endroit...).
# Corrigé d'après le vrai 9.0.4 (d12, au labo) : le filtre d'événements n'est
# appelé que pour le programme de devant, et ne voit pas les osEvt ; la fenêtre
# du bureau n'a pas de structure, elle est sous toutes les couches ; DEBUT et
# COPIE perdent les registres du programme 68k. « partout » rend l'ancien
# modèle, faux ; plus rien n'en vit depuis d14 (Exposé : l'appel général se fait
# par Apple event, reçu derrière aussi).
import struct
import numpy as np
from unicorn import Uc, UcError, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE
from unicorn import ppc_const as P

LARGEUR, HAUTEUR, MENUS = 1024, 768, 20
CODE, DONNEES, TAS, IMPORTS, RETOUR, PILES = 0x100000, 0x180000, 0x400000, 0x31000000, 0x32000000, 0x2000000
nullEvent, mouseDown, mouseUp, keyDown, updateEvt, activateEvt, osEvt, hautNiveau = 0, 1, 2, 3, 6, 8, 15, 23


REGS68K, MOTIF = 0x68FFF740, bytes(range(1, 129))    # données de l'émulateur 68k (EmulatorData + 740)

class Faute(Exception):
    """L'INIT a fait quelque chose d'interdit."""


# --- régions : bandes (y0, y1, [x0, x1, x2, x3...]) ------------------------------
def rect_bandes(t, l, b, r):
    return [(t, b, [l, r])] if b > t and r > l else []

def dans(xs, x):
    n = 0
    for v in xs:
        if v <= x: n += 1
    return n & 1

def combiner(a, b, f):
    ys = sorted({y for s in (a, b) for (y0, y1, _) in s for y in (y0, y1)})
    res = []
    for y0, y1 in zip(ys, ys[1:]):
        xa = next((x for (p, q, x) in a if p <= y0 < q), [])
        xb = next((x for (p, q, x) in b if p <= y0 < q), [])
        out, avant = [], 0
        for x in sorted(set(xa) | set(xb)):
            v = 1 if f(dans(xa, x), dans(xb, x)) else 0
            if v != avant: out.append(x); avant = v
        if out:
            if res and res[-1][1] == y0 and res[-1][2] == out: res[-1] = (res[-1][0], y1, out)
            else: res.append((y0, y1, out))
    return res

def union(a, b): return combiner(a, b, lambda p, q: p or q)
def inter(a, b): return combiner(a, b, lambda p, q: p and q)
def moins(a, b): return combiner(a, b, lambda p, q: p and not q)
def decaler(a, dh, dv): return [(y0 + dv, y1 + dv, [x + dh for x in xs]) for y0, y1, xs in a]

def cadre(a):
    if not a: return (0, 0, 0, 0)
    return (a[0][0], min(x[0] for _, _, x in a), a[-1][1], max(x[-1] for _, _, x in a))

def coder(a):                                        # -> octets QuickDraw
    c = cadre(a)
    if len(a) <= 1 and (not a or len(a[0][2]) == 2):
        return struct.pack('>H4h', 10, *c)
    lignes, prec, fin = b'', [], None
    for y0, y1, xs in a:
        if fin is not None and fin != y0:
            lignes += struct.pack('>%dh' % (len(prec) + 2), fin, *prec, 0x7FFF); prec = []
        d = sorted(set(prec) ^ set(xs))
        if d: lignes += struct.pack('>%dh' % (len(d) + 2), y0, *d, 0x7FFF)
        prec, fin = xs, y1
    lignes += struct.pack('>%dh' % (len(prec) + 2), fin, *prec, 0x7FFF) + struct.pack('>h', 0x7FFF)
    return struct.pack('>H4h', 10 + len(lignes), *c) + lignes

def decoder(d):
    n = struct.unpack('>H', d[:2])[0]
    if n == 10: return rect_bandes(*struct.unpack('>4h', d[2:10]))
    v = struct.unpack('>%dh' % ((n - 10) // 2), d[10:n]); i, xs, y0, res = 0, [], 0, []
    while v[i] != 0x7FFF:
        y = v[i]; i += 1
        if xs: res.append((y0, y, xs))
        s = set(xs)
        while v[i] != 0x7FFF: s ^= {v[i]}; i += 1
        i += 1; xs, y0 = sorted(s), y
    return res


class Fenetre:
    def __init__(s, mac, prog, titre, r, genre='doc', case=True):
        s.mac, s.prog, s.titre, s.genre, s.case = mac, prog, titre, genre, case
        s.r = list(r)                                # cadre : haut, gauche, bas, droite
        s.haut = {'doc': 22, 'palette': 12, 'dialogue': 8, 'dialogue_titre': 22, 'bureau': 0, 'onglet': 18, 'nue': 1}[genre]
        s.bord = {'dialogue': 8, 'bureau': 0}.get(genre, 1)
        s.visible, s.active, s.enroulee = True, False, False
        s.adr = mac.allouer(156)
        s.rgn = {k: mac.nouvelle_region() for k in ('vis', 'struc', 'cont', 'maj')}
        s.teinte = tuple(int(x) for x in mac.alea.integers(60, 230, 3))
        s.dessin = None
        s.maj, s.vue = [], []                        # découvert, pas encore redessiné ; vu avant
        mac.fenetres[s.adr] = s
        s.ecrire()

    def struc(s):
        t, l, b, r = s.r
        if s.genre == 'bureau': return []            # vu dans le vrai 9.0.4 (d12) : pas de structure
        if s.genre == 'onglet' and b - t > 40:       # ouverte : l'onglet, puis la fenêtre
            return union(rect_bandes(t, l + 10, t + 18, l + 80), rect_bandes(t + 18, l, b, r))
        if s.genre in ('doc', 'palette') and b - t > 30:           # ombre : deux points de moins
            return union(rect_bandes(t, l, b - 1, r - 1), rect_bandes(t + 1, l + 1, b, r))
        return rect_bandes(t, l, b, r)

    def cont(s):
        if s.enroulee: return []
        t, l, b, r = s.r
        return rect_bandes(t + s.haut, l + s.bord, b - s.bord, r - s.bord)

    def emprise(s): return s.cont() if s.genre == 'bureau' else s.struc()
    def origine(s): return s.r[1] + s.bord, s.r[0] + s.haut          # h, v du contenu

    def ecrire(s):
        m, a = s.mac, s.adr
        h, v = s.origine()
        l, ht = s.r[3] - s.r[1] - 2 * s.bord, s.r[2] - s.r[0] - s.haut - s.bord
        m.ecrit(a + 8, '>4h', -v, -h, HAUTEUR - v, LARGEUR - h)       # portBits.bounds
        m.ecrit(a + 16, '>4h', 0, 0, max(0, ht), max(0, l))           # portRect
        m.ecrit(a + 24, '>I', s.rgn['vis'])
        m.ecrit(a + 108, '>h4B', 2 if s.genre.startswith('dialogue') else 8, s.visible, s.active, s.case, 0)
        m.ecrit(a + 114, '>3I', s.rgn['struc'], s.rgn['cont'], s.rgn['maj'])
        m.region(s.rgn['struc'], s.struc())
        m.region(s.rgn['cont'], s.cont())

    def image(s):                                    # ce que son programme y dessine
        if s.dessin is None or s.dessin.shape[:2] != (s.r[2] - s.r[0], s.r[3] - s.r[1]):
            h, l = s.r[2] - s.r[0], s.r[3] - s.r[1]
            d = np.empty((h, l, 3), np.uint8); d[:] = s.teinte
            d[::7, :] = 255 - np.array(s.teinte)
            d[:, ::11, 0] = np.arange(h)[:, None] % 256
            if s.haut: d[:s.haut] = (200, 200, 205)
            d[0], d[-1], d[:, 0], d[:, -1] = 0, 0, 0, 0
            s.dessin = d
        return s.dessin


class Programme:
    def __init__(s, mac, nom, sig, typ='APPL', fond=True, faceless=False, ae=True):
        s.mac, s.nom, s.sig, s.typ, s.fond, s.faceless, s.ae = mac, nom, sig, typ, fond, faceless, ae    # ae : connaît les Apple events
        s.poignees = {}                              # sa table d'Apple events : (classe, id) -> (routine, refcon)
        s.psn = (0, 0x2000 + len(mac.tous) * 7)
        s.pile = PILES + 0x20000 * (len(mac.tous) + 1) - 0x100
        s.fens, s.evts, s.cache, s.vivant, s.bloque = [], [], False, True, False
        s.dort = 0                                   # réveil : tick auquel il recevra un événement vide
        s.vus = []                                   # événements que le programme a vus, après le filtre
        s.sur = {}                                   # réactions : what -> fonction(evt)
        mac.tous.append(s)

    def fenetre(s, titre, r, genre='doc', case=True, dessous=False):
        f = Fenetre(s.mac, s, titre, r, genre, case)
        s.fens.insert(len(s.fens) if dessous else 0, f)
        if s is s.mac.devant() and genre != 'bureau':              # la nouvelle devient active
            for g in s.fens:
                if g is not f and g.active and g.genre != 'palette' and genre != 'palette':
                    g.active = False; g.ecrire(); s.evts.append((activateEvt, g.adr, None, 0))
            f.active = True; f.ecrire()
            if genre != 'palette': s.evts.append((activateEvt, f.adr, None, 1))
        s.mac.calculer()
        return f

    def premiere(s):
        return next((f for f in s.fens if f.visible and f.genre not in ('palette', 'bureau', 'onglet')), None)


class Mac:
    def __init__(s, pef, hote=0, millions=True, graine=1, partout=False):
        s.partout = partout
        s.alea = np.random.default_rng(graine)
        s.uc = uc = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        for a, n in ((0, 0x10000), (CODE, 0x100000), (TAS, 0x1800000), (PILES, 0x400000), (IMPORTS, 0x10000), (RETOUR, 0x1000), (0x68FFF000, 0x1000)):
            uc.mem_map(a, n)
        uc.reg_write(P.UC_PPC_REG_MSR, uc.reg_read(P.UC_PPC_REG_MSR) | 0x2000)       # flottants permis
        s.libre = TAS
        s.version, s.millions = hote, millions
        s.tous, s.couches, s.fenetres, s.ticks, s.fraction = [], [], {}, 1000, 0
        s.courant, s.port, s.interruption, s.profondeur = None, 0, False, 0
        s.curseur, s.regions, s.descs, s.gworlds, s.appels = 0, set(), {}, {}, {}
        s.souris, s.bouton, s.touches = [500, 400], False, set()
        s.file, s.scenario, s.bascule, s.vbl = [], [], None, None
        s.traps = {0xA925: 0x7001, 0xA905: 0x7002, 0xA8D3: 0x7003, 0xA88F: 0x7004, 0xA89F: 0x7005}
        s.pm, s.ae_refuse, s.ae_perdus, s.journal = True, 0, False, []
        s.incidents, s.images, s.photos, s.gele, s.fin_a, s.montres = [], [], {}, None, None, 0
        s.dernier_appel_hote = 0
        s.gestalt = {'bbox': None, 'os  ': 0x8, 'SSSw': None}
        s.ecran_rgn = s.nouvelle_region(rect_bandes(MENUS, 0, HAUTEUR, LARGEUR))
        pm = s.allouer(64); hpm = s.allouer(4); s.ecrit(hpm, '>I', pm)
        gd = s.allouer(64); s.gdevice = s.allouer(4); s.ecrit(s.gdevice, '>I', gd)
        s.ecrit(gd + 22, '>I', hpm); s.ecrit(gd + 34, '>4h', 0, 0, HAUTEUR, LARGEUR)
        s.ecrit(0x0BAA, '>h', MENUS); s.souris_basse()
        s.regions.clear()
        s.noms = []; s.vecteur_hote = s.vecteur('SSSw'); s.entree = s.charger(pef)
        uc.hook_add(UC_HOOK_CODE, lambda uc, a, n, u: uc.emu_stop(), None, IMPORTS, IMPORTS + 0xFFFF)

    # --- mémoire
    def allouer(s, n):
        a = s.libre; s.libre += (n + 31) & ~15
        if s.libre > TAS + 0x1800000: raise Faute('mémoire épuisée')
        return a
    def lit(s, a, f): return struct.unpack(f, bytes(s.uc.mem_read(a, struct.calcsize(f))))
    def ecrit(s, a, f, *v): s.uc.mem_write(a, struct.pack(f, *v))
    def pstr(s, a): n = s.uc.mem_read(a, 1)[0]; return bytes(s.uc.mem_read(a + 1, n)).decode('mac_roman')
    def ecrit_pstr(s, a, t): b = t.encode('mac_roman')[:255]; s.uc.mem_write(a, bytes([len(b)]) + b)
    def nouvelle_region(s, b=()):
        h = s.allouer(4 + 8); s.region(h, list(b)); s.regions.add(h); return h
    def region(s, h, b):                             # place : 600 octets, agrandie au besoin
        d = coder(b); p = s.lit(h, '>I')[0]
        if not p or len(d) > s.lit(h + 4, '>I')[0]:
            n = max(600, len(d)); p = s.allouer(n); s.ecrit(h, '>II', p, n)
        s.uc.mem_write(p, d)
    def bandes(s, h):
        p = s.lit(h, '>I')[0]; n = s.lit(p, '>H')[0]
        return decoder(bytes(s.uc.mem_read(p, n)))

    # --- un fragment PEF, placé comme CFM le fait pour une ressource accélérée ;
    #     rend le vecteur de son point d'entrée
    def vecteur(s, nom):                             # vecteur, puis « b . » où l'on s'arrête
        i = len(s.noms); s.noms.append(nom)
        s.ecrit(IMPORTS + 0x8000 + 8 * i, '>II', IMPORTS + 4 * i, 0); s.ecrit(IMPORTS + 4 * i, '>I', 0x48000000)
        return IMPORTS + 0x8000 + 8 * i
    def charger(s, pef, code=CODE, donnees=DONNEES):
        n = struct.unpack('>H', pef[32:34])[0]
        tetes = [struct.unpack('>iIIIIIBBBB', pef[40 + 28 * i:68 + 28 * i]) for i in range(n)]
        g = [h[6] for h in tetes]; c, dn, ch = g.index(0), g.index(1), g.index(4)
        s.uc.mem_write(code, pef[tetes[c][5]:tetes[c][5] + tetes[c][4]])
        d = bytearray(pef[tetes[dn][5]:tetes[dn][5] + tetes[dn][4]]); d += bytes(tetes[dn][2] - len(d))
        if len(d) > 0x40000 or tetes[c][4] > 0x40000: raise Faute('fragment trop grand pour la simulation')
        L = pef[tetes[ch][5]:]
        main_o = struct.unpack('>iI', L[:8])[1]
        nlibs, nsyms, _, reloff, so = struct.unpack('>5I', L[24:44])
        base = 56 + 24 * nlibs
        v = [s.vecteur(L[so + (struct.unpack('>I', L[base + 4 * k:base + 4 * k + 4])[0] & 0xFFFFFF):].split(b'\0')[0].decode()) for k in range(nsyms)]
        _, _, nb, prem = struct.unpack('>HHII', L[base + 4 * nsyms:base + 4 * nsyms + 12])
        ins = struct.unpack('>%dH' % nb, L[reloff + prem:reloff + prem + 2 * nb]); pos = k = 0
        def ajoute(x): struct.pack_into('>I', d, pos, (struct.unpack_from('>I', d, pos)[0] + x) & 0xFFFFFFFF)
        while k < nb:
            w = ins[k]
            if w >> 10 == 0x28: pos = (w & 0x3FF) << 16 | ins[k + 1]; k += 2
            elif w >> 10 == 0x29: ajoute(v[(w & 0x3FF) << 16 | ins[k + 1]]); pos += 4; k += 2
            else:
                for _ in range((w & 0x1FF) + 1): ajoute(code if w >> 9 == 0x20 else donnees); pos += 4
                k += 1
        s.uc.mem_write(donnees, bytes(d))
        return donnees + main_o

    # --- appeler l'INIT ; chaque import est servi par une méthode i_Nom
    def appel(s, vecteur, *args, pile=None):
        uc = s.uc
        garde = uc.context_save() if s.profondeur else None
        s.profondeur += 1
        ad, toc = s.lit(vecteur, '>II')
        sp = pile or uc.reg_read(P.UC_PPC_REG_1) - 0x400
        bas = sp - 0x100; s.ecrit(bas, '>I', 0)
        uc.reg_write(P.UC_PPC_REG_1, bas); uc.reg_write(P.UC_PPC_REG_2, toc); uc.reg_write(P.UC_PPC_REG_LR, RETOUR)
        for i, a in enumerate(args): uc.reg_write(P.UC_PPC_REG_3 + i, a & 0xFFFFFFFF)
        pc = ad
        for tours in range(400000):
            try: uc.emu_start(pc, RETOUR)
            except UcError as e:
                raise Faute('%s à 0x%X (LR 0x%X)' % (e, uc.reg_read(P.UC_PPC_REG_PC), uc.reg_read(P.UC_PPC_REG_LR)))
            pc = uc.reg_read(P.UC_PPC_REG_PC)
            if pc == RETOUR: break
            if not IMPORTS <= pc < IMPORTS + 0x8000: raise Faute('arrêt inattendu à 0x%X' % pc)
            nom = s.noms[(pc - IMPORTS) // 4]
            s.appels[nom] = s.appels.get(nom, 0) + 1
            if s.interruption and nom not in ('TickCount', 'WakeUpProcess'): raise Faute('%s appelé sous interruption' % nom)
            r = [uc.reg_read(P.UC_PPC_REG_3 + i) for i in range(8)]
            lr = uc.reg_read(P.UC_PPC_REG_LR)
            f = getattr(s, 'i_' + nom, None)
            if f is None: raise Faute('import non simulé : ' + nom)
            v = f(*r[:f.__code__.co_argcount - 1])
            uc.reg_write(P.UC_PPC_REG_3, (v or 0) & 0xFFFFFFFF)
            pc = lr
        else: raise Faute('ne rend jamais la main')
        if uc.reg_read(P.UC_PPC_REG_1) != bas: raise Faute('pile non rendue')
        v = uc.reg_read(P.UC_PPC_REG_3)
        s.profondeur -= 1
        if garde: uc.context_restore(garde)
        return v

    # --- le temps
    def souris_basse(s):
        s.ecrit(0x0830, '>2h', s.souris[1], s.souris[0]); s.ecrit(0x0172, '>B', 0 if s.bouton else 0x80)
    def avancer(s):
        s.ticks += 1; s.fraction = 0
        while s.scenario and s.scenario[0][0] <= s.ticks: s.scenario.pop(0)[1]()
        s.souris_basse()
        if s.gele and s.ticks - s.dernier_appel_hote > 120: s.gele = None; s.incidents.append('chien de garde')
        if s.fin_a is not None and s.ticks >= s.fin_a: s.gele = s.fin_a = None
        if s.vbl and not s.interruption:
            c = s.lit(s.vbl + 10, '>h')[0] - 1; s.ecrit(s.vbl + 10, '>h', c)
            if c <= 0:
                s.interruption = True
                s.appel(s.lit(s.lit(s.vbl + 6, '>I')[0], '>I')[0], s.vbl, pile=PILES + 0x1F000)
                s.interruption = False
                if s.lit(s.vbl + 10, '>h')[0] <= 0: raise Faute('tâche VBL non relancée')
    def dans(s, ticks, f): s.scenario.append((s.ticks + ticks, f)); s.scenario.sort(key=lambda x: x[0])

    # --- l'écran : couches, régions visibles, dessin
    def pile(s):                                     # du dessus au dessous ; les fenêtres flottantes d'abord
        r = [f for p in [q for q in s.tous if q.faceless and q.vivant] + [q for q in s.couches if not q.cache] for f in p.fens if f.visible]
        return sorted(r, key=lambda f: f.genre == 'bureau')          # le bureau, sous toutes les couches (vu dans le vrai 9.0.4)
    def calculer(s):
        libre = rect_bandes(MENUS, 0, HAUTEUR, LARGEUR)
        for p in s.tous:
            if p.cache or not p.vivant or p not in s.couches and not p.faceless:
                for f in p.fens: s.region(f.rgn['vis'], [])
            # d15 : un programme masqué (menu Application). Ses fenêtres restent « visibles », mais Mac OS vide leur cadre
            # et leur contenu (lu dans le vrai 9.0.4, au labo) ; remontré, il les retrouve
            for f in p.fens:
                if f.genre != 'bureau' or not p.cache:
                    s.region(f.rgn['struc'], [] if p.cache else f.struc()); s.region(f.rgn['cont'], [] if p.cache else f.cont())
        for f in s.pile():
            h, v = f.origine(); vue = inter(libre, f.cont())
            s.region(f.rgn['vis'], decaler(vue, -h, -v))
            ici = lambda b: decaler(b, h, v)          # ce qui se voit, compté dans la fenêtre
            f.maj = inter(decaler(union(f.maj, moins(decaler(vue, -h, -v), f.vue)), 0, 0), decaler(vue, -h, -v)); f.vue = decaler(vue, -h, -v)
            s.region(f.rgn['maj'], ici(f.maj))
            libre = moins(libre, f.struc())
        for p in s.tous: s.chainer(p)
    def chainer(s, p):
        for f, g in zip(p.fens, p.fens[1:] + [None]): s.ecrit(f.adr + 144, '>I', g.adr if g else 0)
        if p is s.courant: s.ecrit(0x09D6, '>I', p.fens[0].adr if p.fens else 0)
    def ecran(s):
        e = np.empty((HAUTEUR, LARGEUR, 3), np.uint8); e[:] = (110, 130, 170); e[:MENUS] = 235
        for f in reversed(s.pile()):
            poser(e, f.image(), f.r, f.emprise())
            for y0, y1, xs in decaler(f.maj, *f.origine()):          # blanc tant que son programme n'a pas dessiné
                for x0, x1 in zip(xs[::2], xs[1::2]): e[max(0, y0):max(0, y1), max(0, x0):max(0, x1)] = 255
        e[:MENUS] = 235
        return e

    # --- programmes
    def entrer(s, p):
        s.courant = p; s.port = 0; s.chainer(p); s.ecrit(0x0904, '>I', p.pile)
        s.uc.reg_write(P.UC_PPC_REG_1, p.pile)
    def filtre(s, p, what, message=0, where=None, modifiers=0):
        """Rend l'événement à p, en passant par le filtre ; rend ce que p en voit."""
        s.entrer(p)
        x, y = s.souris if where is None or isinstance(where, bytes) else where
        w = where if isinstance(where, bytes) else struct.pack('>2h', y, x)
        e = s.allouer(16); s.uc.mem_write(e, struct.pack('>HII', what, message, s.ticks) + w + struct.pack('>H', modifiers))
        avant = (len(s.regions), s.curseur, len(s.descs), len(s.gworlds))
        s.uc.mem_write(REGS68K, MOTIF)                # les registres du programme 68k qui attend (Mixed Mode)
        s.appel(s.lit(s.gne, '>I')[0], e, pile=p.pile)
        if bytes(s.uc.mem_read(REGS68K, len(MOTIF))) != MOTIF: raise Faute('registres du programme 68k perdus (d11 : plantage du Process Manager)')
        if (len(s.regions), s.curseur, len(s.descs), len(s.gworlds)) != avant:
            raise Faute('régions, curseur, descripteurs ou GWorlds non rendus : %s -> %s' % (avant, (len(s.regions), s.curseur, len(s.descs), len(s.gworlds))))
        if s.port: raise Faute('port non rendu')
        w2, m2 = struct.unpack('>HI', bytes(s.uc.mem_read(e, 6)))
        s.activer_dus(p)
        if w2: p.vus.append((w2, m2))
        return w2
    def activer_dus(s, p):                           # CurDeactive, CurActivate -> événements
        d, a = s.lit(0x0A68, '>I')[0], s.lit(0x0A64, '>I')[0]
        s.ecrit(0x0A64, '>2I', 0, 0)
        for w, m in ((d, 0), (a, 1)):
            if w: p.evts.append((activateEvt, w, None, m))
    def devant(s): return s.couches[0]
    def basculer(s):                                 # SetFrontProcess prend effet
        p, s.bascule = s.bascule, None
        a = s.devant()
        if p is a or not p.vivant: return
        t = a.premiere() or next((f for f in a.fens if f.visible), None)
        if t and t.genre == 'dialogue': return       # un dialogue modal garde la main
        if s.partout: s.filtre(a, osEvt, 0x01000000)
        for f in a.fens:
            if f.genre != 'palette' and f.active: f.active = False; f.ecrire()
        p.cache = False
        s.couches.remove(p); s.couches.insert(0, p); s.calculer()
        if s.partout: s.filtre(p, osEvt, 0x01000001)
        t = p.premiere()
        if t and not t.active: t.active = True; t.ecrire()
    def tour(s):
        """Un tick : chaque programme éveillé rappelle WaitNextEvent une fois."""
        s.avancer()
        if s.bascule: s.basculer()
        a = s.devant()
        for p in [a] + [q for q in s.tous if q is not a and q in s.couches or q.faceless]:
            if p.bloque or not p.vivant or s.bascule and p is a: continue
            evt = None
            if p is a and not p.evts and s.file: evt = s.file.pop(0)
            elif p.evts: evt = p.evts.pop(0)
            elif s.a_dessiner(p): evt = (updateEvt, s.a_dessiner(p).adr, None, 0)
            elif (p is a or p.fond) and s.ticks >= p.dort: evt = (nullEvent, 0, None, 0)
            if evt is None: continue
            p.dort = s.ticks + (12 if p is a else 60)
            if evt[0] == mouseDown and p is a and s.clic_ailleurs(evt): continue
            if p is a or s.partout: w = s.filtre(p, evt[0], evt[1], evt[2], evt[3])
            else: w = evt[0]                         # derrière : Mac OS n'appelle pas le filtre
            if w: s.reagir(p, evt)
            elif evt[0]: p.vus.append(('avalé', evt[0]))
    def a_dessiner(s, p): return next((f for f in p.fens if f.maj and f.visible and not p.cache), None)
    def clic_ailleurs(s, evt):                       # clic dans la fenêtre d'un autre programme : il passe devant
        f = s.sous(evt[2])
        if f and f.prog is not s.devant() and not f.prog.faceless and evt[2][1] >= MENUS: s.bascule = f.prog; return True
        return False
    def sous(s, pt):
        for f in s.pile():
            if any(y0 <= pt[1] < y1 and dans(xs, pt[0]) for y0, y1, xs in f.emprise()): return f
    def reagir(s, p, evt):                           # ce que fait un programme ordinaire
        if evt[0] == updateEvt:
            f = s.fenetres[evt[1]]; f.maj = []; s.region(f.rgn['maj'], []); return
        if evt[0] in p.sur and p.sur[evt[0]](evt): return
        if evt[0] == hautNiveau and (evt[1], evt[2]) in p.poignees:      # AEProcessAppleEvent : la routine inscrite
            v, ref = p.poignees[evt[1], evt[2]]; s.entrer(p); s.uc.mem_write(REGS68K, MOTIF)
            avant = (len(s.regions), s.curseur, len(s.descs), len(s.gworlds)); s.appel(v, 0, 0, ref, pile=p.pile)
            if (len(s.regions), s.curseur, len(s.descs), len(s.gworlds)) != avant or s.port or bytes(s.uc.mem_read(REGS68K, len(MOTIF))) != MOTIF:
                raise Faute('Apple event : quelque chose n\'est pas rendu')
            return
        if evt[0] == mouseDown and evt[2][1] >= MENUS:
            f = s.sous(evt[2])
            if f and f.prog is p and f.genre == 'bureau':
                for g in p.fens:
                    if g.active: g.active = False; g.ecrire()
            elif f and f.prog is p and f.genre == 'doc' and not f.active: s.entrer(p); s.i_SelectWindow(f.adr); s.activer_dus(p)
        elif evt[0] == hautNiveau and evt[1] == 0x636F7265 and p.typ == 'FNDR':
            if s.ae_perdus: return
            nom, oui = evt[4]
            q = next((q for q in s.tous if q.nom == nom and q.vivant), None)
            if q is None: s.incidents.append('Apple event pour un inconnu'); return
            if not oui and q is s.devant(): s.incidents.append('masquer le programme de devant'); return
            q.cache = not oui; s.calculer()
    def tourner(s, n):
        for _ in range(n): s.tour()
    def lancer(s, *a, **k):                          # un programme de plus, devant
        p = Programme(s, *a, **k)
        if not p.faceless:
            if s.couches:
                if s.partout: s.filtre(s.devant(), osEvt, 0x01000000)
                for f in s.devant().fens:
                    if f.genre != 'palette' and f.active: f.active = False; f.ecrire()
            s.couches.insert(0, p)
        s.calculer()
        return p
    def quitter(s, p):
        p.vivant = False
        if p in s.couches: s.couches.remove(p)
        p.fens = []; s.calculer()

    # --- utilisateur
    def aller(s, x, y): s.souris = [x, y]; s.souris_basse()
    def appuyer(s): s.bouton = True; s.souris_basse(); s.file.append((mouseDown, 0, tuple(s.souris), 0x80))
    def relacher(s): s.bouton = False; s.souris_basse(); s.file.append((mouseUp, 0, tuple(s.souris), 0x80))
    def clic(s, x, y): s.aller(x, y); s.appuyer(); s.dans(4, s.relacher)
    def touche(s, car, code=0, mod=0):
        s.touches.add(code); s.dans(3, lambda: s.touches.discard(code)); s.file.append((keyDown, code << 8 | car, None, mod))


def poser(e, img, r, bandes=None):                   # img au cadre r, découpée par des bandes, sur e
    t, l, b, d = r
    for y0, y1, xs in (bandes if bandes is not None else rect_bandes(*r)):
        y0, y1 = max(y0, 0), min(y1, e.shape[0])
        for x0, x1 in zip(xs[::2], xs[1::2]):
            x0, x1 = max(x0, 0), min(x1, e.shape[1])
            if y1 > y0 and x1 > x0: e[y0:y1, x0:x1] = img[y0 - t:y1 - t, x0 - l:x1 - l]


# --- InterfaceLib : ce que l'INIT appelle ----------------------------------------
class Imports:
    # Démarrage
    def i_Gestalt(s, sel, a):
        k = struct.pack('>I', sel).decode('mac_roman'); v = s.gestalt.get(k)
        if k == 'SSSw' and s.version: v = s.vecteur_hote
        if k == 'UXfx' and getattr(s, 'fiche', 0): v = s.fiche
        if v is None: return -5551
        s.ecrit(a, '>I', v); return 0
    def i_NewGestaltValue(s, sel, v): s.fiche = v; return 0
    def i_Get1Resource(s, t, i): h = s.allouer(4); s.ecrit(h, '>I', s.allouer(16)); return h
    def i_SystemZone(s): s.ecrit(0x1000, '>I', 0x7FFFFFFF); return 0x1000
    def i_GetZone(s): return 0x1000
    def i_SetZone(s, z): pass
    def i_HLock(s, h): pass
    def i_DetachResource(s, h): pass
    def i_BlockMove(s, a, b, n): s.uc.mem_write(b, bytes(s.uc.mem_read(a, n)))
    def i_NewPtrSys(s, n): return s.allouer(n)
    notes = None                                     # d17 : ce que le Notification Manager montrera
    def i_NewPtrSysClear(s, n): p = s.allouer(n); s.uc.mem_write(p, bytes(n)); return p
    def i_NMInstall(s, p):                           # NMRec : qType 4, nmStr 24, nmResp 28
        if s.lit(p + 4, '>H')[0] != 8 or s.lit(p + 28, '>I')[0] != 0xFFFFFFFF: raise Faute('NMRec mal remplie')
        s.notes = (s.notes or []) + [s.pstr(s.lit(p + 24, '>I')[0])]; return 0
    def i_NewRoutineDescriptor(s, f, info, isa): d = s.allouer(32); s.ecrit(d, '>2I', f, info); s.uppinfo = getattr(s, 'uppinfo', {}); s.uppinfo[info] = d; return d
    def i_GetToolTrapAddress(s, t): return s.traps[t & 0xFFFF] if (t & 0xFFFF) != 0xA88F or s.pm else s.traps[0xA89F]
    def i_SetToolTrapAddress(s, a, t): s.traps[t & 0xFFFF] = a
    def i_VInstall(s, t):
        if s.lit(t + 4, '>H')[0] != 1 or s.uppinfo.get(0x9802) != s.lit(t + 6, '>I')[0]: raise Faute('VBLTask mal remplie')
        s.vbl = t; return 0
    dossiers = {}                                    # d13 : 'ctrl', 'extn' -> [(nom, créateur)] ; absent : dossier introuvable
    def i_FindFolder(s, vol, quoi, creer, v, d):
        q = struct.pack('>I', quoi).decode()
        if q not in s.dossiers: return -43
        s.ecrit(v, '>h', -1); s.ecrit(d, '>I', 1 + list(s.dossiers).index(q)); return 0
    def i_PBGetCatInfoSync(s, p):
        nom, = s.lit(p + 18, '>I'); i, = s.lit(p + 28, '>h'); d, = s.lit(p + 48, '>I'); l = list(s.dossiers.values())[d - 1]
        if not 0 < i <= len(l): return -43
        s.ecrit_pstr(nom, l[i - 1][0]); s.ecrit(p + 30, '>B', 0x10 if l[i - 1][1] is None else 0); s.ecrit(p + 32, '>4s4s', b'cdev', (l[i - 1][1] or '    ').encode()); return 0
    def i_FSMakeFSSpec(s, *a): return -43
    def i_FSpOpenDF(s, *a): return -43
    def i_FSRead(s, *a): return -39
    def i_FSClose(s, *a): return 0
    titres = {}
    textes_str = {}                                  # STR# du tableau de bord (faire_tdb.py)
    def i_GetIndString(s, a, i, k):                  # d13 : deux listes, une par langue
        l = s.textes_str.get(signe(i), []) if s.textes_str else []; s.ecrit_pstr(a, l[k - 1] if 0 < k <= len(l) else '')
    pays = 1                                         # smRegionCode : la France
    def i_GetScriptManagerVariable(s, v): return s.pays if v == 40 else 0
    def i_SetControlTitle(s, c, a): s.titres[c - 0x9000] = s.pstr(a)
    def i_GetControlValue(s, c): return s.dialogue.get(c - 0x9000, 0)
    def demarrer(s):
        s.appel(s.entree, pile=PILES + 0x1F000)
        if s.fiche < 256: raise Faute('INIT non installé : %d' % s.fiche)
        relais = s.lit(0x29A, '>I')[0]               # le relais 68k posé dans jGNEFilter (essai_filtre.py)
        s.gne = s.lit(relais + 28, '>I')[0]          # et ce qu'il appelle : notre filtre
    # Temps, souris, clavier
    def i_TickCount(s):
        if not s.interruption:
            s.fraction += 1
            if s.fraction >= 400: s.avancer()        # une boucle qui attend : le temps passe
        return s.ticks
    def i_StackSpace(s): return 40000
    def i_Button(s): return int(s.bouton)
    def i_GetOSEvent(s, masque, a):                  # d14 : les touches en attente, pendant Exposé
        for i, e in enumerate(s.file):
            if masque >> e[0] & 1:
                s.file.pop(i); s.uc.mem_write(a, struct.pack('>HII', e[0], e[1], s.ticks) + bytes(6)); return 1
        s.ecrit(a, '>H', 0); return 0
    def i_StillDown(s): return int(s.bouton)
    def i_GetKeys(s, a):
        b = bytearray(16)
        for c in s.touches: b[c >> 3] |= 1 << (c & 7)
        s.uc.mem_write(a, bytes(b))
    def i_GetMouse(s, a):
        if s.port != 0x2000: raise Faute('GetMouse hors du port du Window Manager')
        s.ecrit(a, '>2h', s.souris[1], s.souris[0])
    def i_FlushEvents(s, m, stop):
        if m != 0x3E or stop: raise Faute('FlushEvents(0x%X, 0x%X)' % (m, stop))
        s.file = [e for e in s.file if not (m >> e[0]) & 1]
    def i_InitCursor(s): s.curseur = 0
    def i_HideCursor(s): s.curseur -= 1
    def i_ShowCursor(s): s.curseur += 1
    def i_ShieldCursor(s, r, p): s.curseur -= 1
    def i_WaitNextEvent(s, *a): return 0
    # Programmes
    def psn(s, a): return s.lit(a, '>2I')
    def par_psn(s, k): return next((p for p in s.tous if p.psn == k and p.vivant), None)
    def i_GetCurrentProcess(s, a): s.ecrit(a, '>2I', *s.courant.psn); return 0
    def i_GetFrontProcess(s, a): s.ecrit(a, '>2I', *s.devant().psn); return 0
    def i_GetNextProcess(s, a):
        v = [p for p in s.tous if p.vivant]; k = s.psn(a)
        i = 0 if k == (0, 0) else next((i + 1 for i, p in enumerate(v) if p.psn == k), None)
        if i is None: return -600
        if i >= len(v): s.ecrit(a, '>2I', 0, 0); return -600
        s.ecrit(a, '>2I', *v[i].psn); return 0
    def i_GetProcessInformation(s, a, info):
        p = s.par_psn(s.psn(a))
        if s.lit(info, '>I')[0] != 60: raise Faute('processInfoLength')
        if not p: return -600
        nom = s.lit(info + 4, '>I')[0]
        if nom: s.ecrit_pstr(nom, p.nom[:31])
        s.ecrit(info + 16, '>4s4sI', p.typ.encode(), p.sig.encode(), 0x400 if p.faceless else 0x40 | (0x1000 if p.fond else 0)); return 0
    def i_SetFrontProcess(s, a):
        p = s.par_psn(s.psn(a))
        if not p: return -600
        if p.faceless: return -606
        s.bascule = p; return 0
    def i_WakeUpProcess(s, a):
        p = s.par_psn(s.psn(a))
        if not p: return -600
        p.dort = s.ticks; return 0
    def i_CallUniversalProc(s, *a): raise Faute('contour gris d\'origine')
    def i_ValidRgn(s, r): pass
    # QuickDraw : ports et régions
    def i_GetPort(s, a): s.ecrit(a, '>I', s.port)
    def i_SetPort(s, p): s.port = p
    def i_GetWMgrPort(s, a): s.ecrit(a, '>I', 0x2000)
    def i_GetGWorld(s, a, b): s.ecrit(a, '>I', s.port); s.ecrit(b, '>I', s.gdevice)
    def i_SetGWorld(s, p, d): s.port = p
    def i_GetGDevice(s): return s.gdevice
    def i_GetMainDevice(s): return s.gdevice
    def i_LocalToGlobal(s, a):
        f = s.fenetres[s.port]; h, v = f.origine(); y, x = s.lit(a, '>2h'); s.ecrit(a, '>2h', y + v, x + h)
    def i_GlobalToLocal(s, a):
        f = s.fenetres[s.port]; h, v = f.origine(); y, x = s.lit(a, '>2h'); s.ecrit(a, '>2h', y - v, x - h)
    def i_NewRgn(s): return s.nouvelle_region()
    def i_SetEmptyRgn(s, a): s.region(a, [])
    def i_DisposeRgn(s, h):
        if h not in s.regions: raise Faute('région rendue deux fois ou étrangère')
        s.regions.discard(h)
    def i_GetGrayRgn(s): return s.ecran_rgn
    def i_CopyRgn(s, a, b): s.region(b, s.bandes(a))
    def i_SectRgn(s, a, b, c): s.region(c, inter(s.bandes(a), s.bandes(b)))
    def i_UnionRgn(s, a, b, c): s.region(c, union(s.bandes(a), s.bandes(b)))
    def i_DiffRgn(s, a, b, c): s.region(c, moins(s.bandes(a), s.bandes(b)))
    def i_OffsetRgn(s, a, h, v): s.region(a, decaler(s.bandes(a), signe(h), signe(v)))
    def i_RectRgn(s, a, r): s.region(a, rect_bandes(*s.lit(r, '>4h')))
    def i_InsetRect(s, r, h, v): t, l, b, d = s.lit(r, '>4h'); s.ecrit(r, '>4h', t + signe(v), l + signe(h), b - signe(v), d - signe(h))
    def i_PtInRect(s, pt, r): t, l, b, d = s.lit(r, '>4h'); return int(t <= signe(pt >> 16) < b and l <= signe(pt) < d)
    def i_SectRect(s, a, b, c):
        t, l, u, d = s.lit(a, '>4h'); v, m, w, e = s.lit(b, '>4h'); r = max(t, v), max(l, m), min(u, w), min(d, e); ok = r[0] < r[2] and r[1] < r[3]
        s.ecrit(c, '>4h', *(r if ok else (0, 0, 0, 0))); return int(ok)
    def i_EqualRect(s, a, b): return int(s.lit(a, '>4h') == s.lit(b, '>4h'))
    def i_EmptyRgn(s, a): return int(not s.bandes(a))
    def i_EqualRgn(s, a, b): return int(s.bandes(a) == s.bandes(b))
    # Fenêtres
    def i_FrontWindow(s): f = next((f for f in s.courant.fens if f.visible), None); return f.adr if f else 0
    def i_GetWTitle(s, w, a): s.ecrit_pstr(a, s.fenetre_a_lui(w).titre)
    def fenetre_a_lui(s, w):
        f = s.fenetres.get(w)
        if not f or f not in s.courant.fens: raise Faute('fenêtre d\'un autre programme, ou fermée')
        return f
    def i_FindWindow(s, pt, a):
        v, h = signe(pt >> 16), signe(pt)
        if v < MENUS: s.ecrit(a, '>I', 0); return 1
        f = s.sous((h, v))
        if not f or f.prog is not s.courant: s.ecrit(a, '>I', 0); return 0
        s.ecrit(a, '>I', f.adr); return 4 if v < f.r[0] + f.haut else 3
    def i_MoveWindow(s, w, h, v, devant):
        f = s.fenetre_a_lui(w); x, y = f.origine(); dh, dv = signe(h) - x, signe(v) - y
        f.r = [f.r[0] + dv, f.r[1] + dh, f.r[2] + dv, f.r[3] + dh]; f.ecrire(); s.calculer()
    def i_HiliteWindow(s, w, on):
        f = s.fenetre_a_lui(w); f.active = bool(on & 0xFF); f.ecrire()
    def i_SelectWindow(s, w):
        f = s.fenetre_a_lui(w); p = s.courant; a = next((g for g in p.fens if g.visible), None)
        if a is f: return
        if a: a.active = False; a.ecrire()
        p.fens.remove(f); p.fens.insert(0, f); f.active = True; f.ecrire(); s.calculer()
        s.ecrit(0x0A64, '>2I', f.adr, a.adr if a and a.genre != 'bureau' else 0)
    def i_SendBehind(s, w, b):
        f, g = s.fenetre_a_lui(w), s.fenetre_a_lui(b); p = s.courant
        p.fens.remove(f); p.fens.insert(p.fens.index(g) + 1, f); s.calculer(); s.peindre = [w]
    def i_PaintOne(s, w, r):
        if s.peindre != [w]: raise Faute('PaintOne hors SendBehind')
    def i_CalcVis(s, w): s.peindre = None
    # Texte et images hors écran
    def i_NewGWorld(s, a, prof, r, ct, gd, dr):
        t, l, b, d = s.lit(r, '>4h'); rb = (d - l) * 4 + 16
        g = s.allouer(108); hpm = s.allouer(4); pm = s.allouer(50); px = s.allouer(rb * (b - t)); s.ecrit(hpm, '>I', pm)
        s.ecrit(pm, '>IH4h', px, rb | 0x8000, t, l, b, d); s.gworlds[g] = (hpm, px); s.ecrit(a, '>I', g); return 0
    def i_DisposeGWorld(s, g): del s.gworlds[g]
    def i_GetGWorldPixMap(s, g): return s.gworlds[g][0]
    def i_LockPixels(s, h): return 1
    def i_UnlockPixels(s, h): pass
    def i_GetPixBaseAddr(s, h): return s.lit(s.lit(h, '>I')[0], '>I')[0]
    def i_StringWidth(s, a): return 7 * len(s.pstr(a))
    def i_DrawString(s, a): s.dernier_texte = s.pstr(a)
    i_TextFont = i_TextSize = i_TextFace = i_TextMode = i_RGBForeColor = i_RGBBackColor = i_EraseRect = lambda s, a: None
    def i_MoveTo(s, h, v): pass
    # Tableau de bord
    def i_GetDialogItem(s, d, n, t, h, r): s.ecrit(t, '>h', 0); s.ecrit(h, '>I', 0x9000 + signe(n)); s.ecrit(r, '>4h', 0, 0, 0, 0)
    def i_SetDialogItemText(s, h, a): s.dialogue[h - 0x9000] = s.pstr(a)
    def i_GetDialogItemText(s, h, a): s.ecrit_pstr(a, s.dialogue.get(h - 0x9000, ''))
    def i_SetControlValue(s, c, v): s.dialogue[c - 0x9000] = signe(v)
    def i_HiliteControl(s, c, p): s.gris[c - 0x9000] = signe(p) == 255
    def i_NumToString(s, v, a): s.ecrit_pstr(a, str(v - (1 << 32) if v >> 31 else v))
    # Apple events
    def i_AEInstallEventHandler(s, c, i, upp, ref, systeme):
        if systeme & 0xFF: raise Faute('table du système')
        if s.lit(upp + 4, '>I')[0] != 0x0FE0: raise Faute('procInfo d\'une routine d\'Apple event')
        s.courant.poignees[c, struct.pack('>I', i)] = (s.lit(upp, '>I')[0], ref); return 0
    def i_AECreateDesc(s, t, d, n, a): return s.desc(a, t, bytes(s.uc.mem_read(d, n)) if n else b'')
    def desc(s, a, t, v): h = s.allouer(4); s.descs[h] = v; s.ecrit(a, '>2I', t, h); return 0
    def valeur(s, a): t, h = s.lit(a, '>2I'); return struct.pack('>I', t).decode('mac_roman'), (s.descs[h] if h else None)
    def i_AEDisposeDesc(s, a):
        t, h = s.lit(a, '>2I')
        if h: del s.descs[h]
        s.ecrit(a, '>2I', 0x6E756C6C, 0); return 0
    def i_AECreateList(s, p, n, rec, a): return s.desc(a, 0x7265636F, {})
    def i_AEPutParamPtr(s, a, k, t, d, n):
        s.valeur(a)[1][struct.pack('>I', k).decode()] = (struct.pack('>I', t).decode(), bytes(s.uc.mem_read(d, n))); return 0
    def i_AEPutParamDesc(s, a, k, d):
        t, v = s.valeur(d); s.valeur(a)[1][struct.pack('>I', k).decode()] = (t, dict(v) if isinstance(v, dict) else v); return 0
    def i_AECoerceDesc(s, a, t, b):
        if not getattr(s, 'coercion', True): return -1700
        return s.desc(b, t, dict(s.valeur(a)[1]))
    def i_AECreateAppleEvent(s, c, i, cible, rid, tid, a):
        t, v = s.valeur(cible)
        if t != 'psn ' or signe(rid) != -1 or tid: raise Faute('cible ou numéros d\'Apple event')
        return s.desc(a, 0x61657674, {'classe': c, 'id': i, 'cible': struct.unpack('>2I', v)})
    def i_AESend(s, a, rep, mode, prio, delai, f, g):
        ev = s.valeur(a)[1]
        if s.ae_refuse: return s.ae_refuse
        if mode != 0x1011: raise Faute('AESend mode 0x%X' % mode)
        q = s.par_psn(ev['cible'])
        if not s.courant.ae: return -903             # noPortErr : programme d'avant le Système 7
        if q is None: return -600
        if ev['classe'] == 0x55586678:               # 'UXfx' : notre repère (au Finder), ou l'appel général (d14 : à chacun)
            if not q.ae: return -903                 # celui-là n'entend pas
            if q.typ != 'FNDR' and ev['id'] != 0x72656365: raise Faute('Apple event : ce repère-là est pour le Finder')
            q.evts.append((hautNiveau, ev['classe'], struct.pack('>I', ev['id']), 0)); return 0
        if q.typ != 'FNDR': raise Faute('Apple event : pas au Finder')
        if q is not s.courant: raise Faute('Apple event : pas du Finder à lui-même')
        t, o = ev['----']; assert t == 'obj ' and o['want'] == ('type', b'prop') and o['form'] == ('enum', b'prop') and o['seld'] == ('type', b'pvis'), o
        t, c = o['from']; assert t == 'obj ' and c['want'] == ('type', b'prcs') and c['form'] == ('enum', b'name') and c['seld'][0] == 'TEXT' and c['from'] == ('null', None), c
        assert ev['data'][0] == 'bool' and len(ev['data'][1]) == 1
        evt = (hautNiveau, ev['classe'], struct.pack('>I', ev['id']), 0, (c['seld'][1].decode('mac_roman'), ev['data'][1] != b'\0'))
        if getattr(s, 'ae_direct', False): s.reagir(q, evt)        # si le Finder le traitait aussitôt
        else: q.evts.append(evt)
        return 0

    # L'hôte : ShapeShiftShaver, interface 'SSSw' (docs/manual.txt pour la version 1 ;
    # « choix techniques », section 9e, pour la version 2)
    def i_SSSw(s, op, a, b, c, d):
        s.dernier_appel_hote = s.ticks
        s.journal.append(op)
        rects = lambda n, ad: [s.lit(ad + 8 * i, '>4h') for i in range(n)]
        if op == 0: return s.version
        if op == 1:
            if not s.millions: return -2
            for r in rects(a, b):
                if r[0] < 0 or r[1] < 0 or r[2] > HAUTEUR or r[3] > LARGEUR or r[2] <= r[0] or r[3] <= r[1]: return -3
            s.uc.mem_write(REGS68K, bytes(len(MOTIF)))      # r76 à r79 : DEBUT et COPIE font passer Mac OS
            s.gele, s.fin_a = 'photo', None; return 0
        if op == 3: s.uc.mem_write(REGS68K, bytes(len(MOTIF)))
        if op in (2, 3): return 0 if s.gele else -1
        if op == 4:
            if a == 0: s.gele = s.fin_a = None
            elif s.gele: s.fin_a = s.ticks + min(a, 60)
            return 0
        if op == 5: s.avancer(); return 0
        if s.version < 2: return -1
        if not s.millions: return -2
        if op == 6:                                  # PHOTO : seuls ces rectangles sont lus
            t, l, bs, r = cadre_ = s.lit(b, '>4h'); h, w = bs - t, r - l
            v = s.photos.get(a)
            if v is None or v[0].shape[:2] != (h, w): v = s.photos[a] = (np.full((h, w, 3), 0x99, np.uint8), np.zeros((h, w), bool))
            e = s.ecran()
            if not 0 <= signe(c) <= 32: raise Faute('PHOTO : %d rectangles' % signe(c))
            for (y0, x0, y1, x1) in (rects(c, d) if c else [cadre_]):
                if y0 < t or x0 < l or y1 > bs or x1 > r: raise Faute('PHOTO : rectangle hors du cadre')
                y0, x0, y1, x1 = max(y0, 0), max(x0, 0), min(y1, HAUTEUR), min(x1, LARGEUR)
                if y1 > y0 and x1 > x0: v[0][y0 - t:y1 - t, x0 - l:x1 - l] = e[y0:y1, x0:x1]; v[1][y0 - t:y1 - t, x0 - l:x1 - l] = True
            s.photos[a] = v; s.dates = getattr(s, 'dates', {}); s.dates[a] = s.ticks; return 0
        if op == 7:
            if a: s.photos.pop(a, None)
            else: s.photos.clear()
            return 0
        if op == 8:                                  # MONTRE
            if not 1 <= a <= 64 or not 0 <= c <= 100 or d > a: raise Faute('MONTRE(%d, noir %d, sous %d)' % (a, c, d))
            s.fiches = [s.lit(b + 12 * i, '>I4h') for i in range(a)]; s.noir, s.nfond = c, d
            s.gele, s.fin_a = 'montre', None; s.montres += 1; return 0
        if op == 9:                                  # IMAGE : pixels du Mac, 32 bits
            t, l, bs, r = s.lit(d, '>4h')
            for y in (0, bs - t - 1): s.uc.mem_read(b + c * y, 4 * (r - l))
            im = np.zeros((bs - t, r - l, 3), np.uint8); im[:] = (74, 144, 226) if (bs - t) == 1 else 34
            s.photos[a] = (im, np.ones(im.shape[:2], bool)); s.textes = getattr(s, 'textes', {}); s.textes[a] = getattr(s, 'dernier_texte', ''); return 0
        return -1
    def vue(s):                                      # ce que l'utilisateur voit : écran, ou ce que montre l'hôte
        from PIL import Image, ImageDraw
        e = s.ecran()
        if s.gele != 'montre': return Image.fromarray(e)
        im = Image.fromarray(e)
        for i, (n, t, l, b, r) in enumerate(s.fiches):
            if i == s.nfond: im = Image.eval(im, lambda v: v * (100 - s.noir) // 100)
            v = s.photos.get(n)
            q = Image.fromarray(v[0]).resize((r - l, b - t), Image.BOX if r - l < v[0].shape[1] else Image.NEAREST) if v and r > l and b > t else Image.new('RGB', (max(1, r - l), max(1, b - t)), (150, 150, 150))
            im.paste(q, (l, t))
            if n in getattr(s, 'textes', {}): ImageDraw.Draw(im).text((l + 8, t + 5), s.textes[n], fill=(255, 255, 255))
        return im


def signe(v): v &= 0xFFFF; return v - 0x10000 if v & 0x8000 else v

for _n, _f in list(vars(Imports).items()):
    if not _n.startswith('__'): setattr(Mac, _n, _f)
