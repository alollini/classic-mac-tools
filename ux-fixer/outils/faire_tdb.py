#!/usr/bin/env python3
# faire_tdb.py - assemble le tableau de bord « UX fixer » (type 'cdev', créateur
# 'UXfx') à partir des deux fragments PowerPC compilés par Retro68, puis
# l'archive StuffIt avec son Lisez-moi.
#   python3 -I ux-fixer/outils/faire_tdb.py <init.pef> <panneau.pef> <sortie.sit> [--fourche f] [--apercus d]
# Pourquoi Python plutôt que Rez : mêmes octets avec les Universal Interfaces
# ou les Multiversal (Rez dépend des modèles de l'une ou l'autre), attributs
# des ressources choisis ici, et l'essai relit exactement ce qui est livré.
import os, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.join(ICI, '..', '..')
sys.path.insert(0, os.path.join(RACINE, 'outils'))

VERSION = 'd12'
NOM = 'UX fixer'
ID, ID_INIT = -4064, -4048
SYS_HEAP, LOCKED = 0x40, 0x10
INFO_INIT = 0x00000000      # pascal void (void)
INFO_CDEV = 0x000FEAB0      # pascal long cdev(short x4, EventRecord *, long, DialogPtr)

def mr(t):
    return t.encode('mac_roman')

def pstr(t):
    b = mr(t) if isinstance(t, str) else t
    assert len(b) <= 255, t
    return bytes([len(b)]) + b

# --- code accéléré : en-tête Mixed Mode (RoutineDescriptor) + fragment PEF ---
def pef_en_place(pef):
    """d3 : dans une ressource accélérée, CFM installe les données sur place,
    dans le bloc même de la ressource (Apple, Mac OS Runtime Architectures,
    chap. 7). MakePEF ne range pas les zéros des variables (.bss) : ils
    débordaient sur la section qui suit, celle du chargeur, et d2 s'arrêtait
    au démarrage sur « Code Fragment could not be prepared », erreur 1010
    (dsBadLibrary). On range donc ces zéros, et chaque section à un multiple
    de 16 octets, comme le conseille Apple. Refaire sur le résultat ne change
    rien (l'essai s'en sert)."""
    n = struct.unpack('>H', pef[32:34])[0]
    tetes = [list(struct.unpack('>iIIIIIBBBB', pef[40 + 28 * i:68 + 28 * i])) for i in range(n)]
    assert all(h[0] == -1 for h in tetes), 'table des noms de sections non prévue'
    pos, corps = 40 + 28 * n, b''
    for h in sorted(tetes, key=lambda h: h[5]):          # dans l'ordre du conteneur
        brut = pef[h[5]:h[5] + h[4]]
        if h[6] == 1:                                    # données non compressées : zéros rangés
            brut += bytes(h[2] - h[3])
            h[2] = h[3] = h[4] = len(brut)
        h[5] = (pos + len(corps) + 15) & ~15
        corps += bytes(h[5] - pos - len(corps)) + brut
    return pef[:40] + b''.join(struct.pack('>iIIIIIBBBB', *h) for h in tetes) + corps

def rdes(info, pef):
    assert pef[:12] == b'Joy!peffpwpc', 'pas un fragment PEF PowerPC'
    pef = pef_en_place(pef)
    # goMixedModeTrap, version 7, drapeaux 0, réservés, routineCount 0 (une routine)
    tete = struct.pack('>HBBIBBH', 0xAAFE, 7, 0, 0, 0, 0, 0)
    # procInfo, réservé, ISA PowerPC, drapeaux 7 = adresse relative + fragment à
    # préparer + ISA native, adresse = 32 (le PEF suit), réservé, sélecteur
    routine = struct.pack('>IBBHIII', info, 0, 1, 7, 32, 0, 0)
    return tete + routine + pef

# --- textes (MacRoman ; ordre = enum S_* de ux_fixer.h) -----------------------
TEXTES = [
    'UX fixer Préférences',
    '',                                   # d7 : plus d'application exclue par défaut
    'Chargé. Déplacements pleins : ',
    ', contours : ',
    '.',
    ' Classic (Mac OS X).',
    'Pas chargé : redémarrez sans tenir Majuscule ni Contrôle, et vérifiez '
    'qu’il est coché dans le Gestionnaire d’extensions.',
    'Pas chargé : touche Contrôle tenue au démarrage.',
    'Pas chargé : mémoire inattendue au démarrage (à signaler).',
    'Une autre version est chargée : redémarrez.',
    ' (dont Finder ^0, DragGrayRgn ^1)',
    ' (fond ^0, Commande ^1, exclue ^2, cachée ^3, action ^4, axe ^5, forme ^6 ; '
    'dernier : « ^7 »)',
    ' DragGrayRgn : ^0 appels, ^1 sans fenêtre.',
    ' Dernier geste : ^0 images en ^1 ticks, ^2 pauses.',
    ' Photo : ^0 pas.',
    'ShapeShiftShaver détecté (interface ^0). Gestes menés par lui : ^1 ; laissés à Mac OS : ^2 (dernière raison : ^3).',
    'ShapeShiftShaver non détecté, ou trop ancien : Mac OS déplace les fenêtres.',
    # d11 : deux lignes de 55 caractères environ sous chaque case
    '^0 fois. La dernière : ^1 programmes masqués, ^2 fenêtres du Finder écartées. ',
    'Dans Classic, les coins de l’écran sont ceux de Mac OS X.',
    '^0 fois. La dernière : ^1 fenêtres, dont ^2 vues entières. ',
    'En préparation : il demandera l’interface 2 (ici : ^0).',
    ' (erreur ^0)',
    'Arrêt : ',
    'un dialogue attend une réponse',
    'rien à déplacer',
    'programme exclu devant',
    'pas de Finder',
    'pas de réponse à temps',
    'Apple event refusé',
    'ShapeShiftShaver refuse (millions de couleurs ?)',
    'Couper', 'Copier', 'Coller',         # d12 : Contrôle-clic dans la liste des programmes exclus
]

def str_liste(textes):
    return struct.pack('>H', len(textes)) + b''.join(pstr(t) for t in textes)

# --- dialogue (DITL) : coordonnées des tableaux de bord, contenu à partir de x = 87
def ditl(elements):
    # d2 : le texte (sans son octet de longueur) est complété à une longueur
    # paire, comme le lit le Dialog Manager (Inside Macintosh) et comme l'écrit
    # Rez ; d1 complétait l'inverse, et tout se décalait dès le 2e élément.
    d = struct.pack('>h', len(elements) - 1)
    for (h, g, b, dr), genre, actif, texte in elements:
        t = mr(texte)
        donnees = bytes([len(t)]) + t + (b'\0' if len(t) % 2 else b'')
        d += struct.pack('>I4hB', 0, h, g, b, dr, genre | (0 if actif else 0x80)) + donnees
    return d

CASE, STATIQUE, SAISIE = 5, 8, 16
GAUCHE, DROITE = 97, 520
ELEMENTS = [  # même ordre que iPlein... dans panneau.c
    ((8, GAUCHE, 26, DROITE), CASE, True, 'Déplacement plein des fenêtres'),
    ((28, GAUCHE, 46, DROITE), CASE, True, 'Redessiner les fenêtres découvertes pendant le déplacement'),
    ((48, GAUCHE, 66, DROITE), CASE, True, 'Laisser ShapeShiftShaver déplacer la fenêtre'),
    ((68, GAUCHE + 18, 100, DROITE), STATIQUE, False, ''),      # d9 : détection, compteurs de l'hôte
    ((106, GAUCHE, 124, DROITE), CASE, True, 'Voir le bureau : coin bas-droit (retour : même coin)'),
    ((126, GAUCHE + 18, 158, DROITE), STATIQUE, False, ''),     # d11 : la dernière fois
    ((164, GAUCHE, 182, DROITE), CASE, True, 'Exposé, toutes les fenêtres : coin haut-droit'),
    ((184, GAUCHE, 202, DROITE), CASE, True, 'Animation d’Exposé'),
    ((204, GAUCHE + 18, 236, DROITE), STATIQUE, False, ''),     # d11 : la dernière fois, ou pourquoi grisé
    ((242, GAUCHE, 258, DROITE), STATIQUE, False, 'Programmes exclus (noms séparés par des virgules) :'),
    ((262, GAUCHE + 3, 278, DROITE - 3), SAISIE, True, ''),
    ((286, GAUCHE, 366, DROITE), STATIQUE, False, ''),          # d5 : 5 lignes (raisons, appels)
    ((370, GAUCHE, 402, DROITE), STATIQUE, False,
     'Commande enfoncée : le contour habituel. Contrôle tenu au démarrage : '
     'UX fixer ne se charge pas.'),
    ((406, GAUCHE, 422, DROITE), STATIQUE, False, 'UX fixer %s' % VERSION),
]
NRCT = struct.pack('>H4h', 1, -1, 87, 430, DROITE + 8)
MACH = bytes.fromhex('FFFF0000')            # tous les Mac

def vers(court, long_):
    return struct.pack('>BBBBh', 1, 0, 0x20, int(VERSION[1:]), 1) + pstr(court) + pstr(long_)

# --- icône : une fenêtre pleine qui glisse, l'ancienne place en pointillé ------
def icones():
    import numpy as np
    from PIL import ImageDraw
    import icones_base as ib

    def dessin(taille):
        t = ib.Toile(taille, 32)
        def fen(x0, y0, x1, y1):
            def f(d, t):
                d.rectangle([*t.pt(x0, y0), *t.pt(x1, y1)], fill=255)
            return f
        def titre(x0, y0, x1, y1):
            def f(d, t):
                d.rectangle([*t.pt(x0, y0), *t.pt(x1, y0 + 6)], fill=255)
            return f
        # ancienne place : contour gris pointillé (le déplacement d'avant)
        m = t.masque(fen(2, 11, 20, 29))
        cont = t.contour(m, 1.0)
        a = np.asarray(cont, dtype=float)
        pas = max(1, int(round(2 * t.u)))
        y, x = np.mgrid[0:t.N, 0:t.N]
        a = np.where(((x // pas) + (y // pas)) % 2 == 0, a, 0)
        from PIL import Image
        t.peindre(Image.fromarray(a.astype(np.uint8)), (120, 120, 120))
        # traits de mouvement
        def traits(d, t):
            for yy, x0 in ((14, 4), (18, 2), (22, 4)):
                d.rectangle([*t.pt(x0, yy), *t.pt(x0 + 6, yy + 1.4)], fill=255)
        t.peindre(t.masque(traits), (40, 90, 200))
        # fenêtre pleine : cadre noir, barre de titre grise, contenu blanc
        x0, y0, x1, y1 = 11, 3, 30, 23
        t.peindre(t.masque(fen(x0, y0, x1, y1)), (255, 255, 255))
        t.peindre(t.masque(titre(x0, y0, x1, y1)), (204, 204, 204))
        def lignes(d, t):
            for yy in (12, 15, 18):
                d.rectangle([*t.pt(x0 + 3, yy), *t.pt(x1 - 4, yy + 1)], fill=255)
        if taille >= 32: t.peindre(t.masque(lignes), (150, 150, 170))
        def case_(d, t):
            d.rectangle([*t.pt(x0 + 2, y0 + 1.6), *t.pt(x0 + 5, y0 + 4.6)], fill=255)
        if taille >= 32: t.peindre(t.contour(t.masque(case_), 0.8), (0, 0, 0))
        t.peindre(t.contour(t.masque(fen(x0, y0, x1, y1)), 1.0), (0, 0, 0))
        def sep(d, t):
            d.rectangle([*t.pt(x0, y0 + 6), *t.pt(x1, y0 + 6 + 32 / taille)], fill=255)
        t.peindre(t.masque(sep), (0, 0, 0))
        return t.reduire()

    res = []
    for taille, mono, q4, q8 in ((32, 'ICN#', 'icl4', 'icl8'), (16, 'ics#', 'ics4', 'ics8')):
        rgb, a = dessin(taille)
        m = ib.masque_de(a)
        res.append((mono, ib.bits(ib.noir_blanc(rgb, m)) + ib.bits(m)))
        res.append((q4, ib.nibbles(ib.indexe(rgb, m, ib.PAL4))))
        res.append((q8, bytes(ib.indexe(rgb, m, ib.PAL8).astype(np.uint8).flatten())))
    return res, dessin

# --- fourche de ressources -----------------------------------------------------
def fourche(res):
    """res : (type, id, nom ou None, attributs, données)"""
    donnees = bytearray(); noms = bytearray(); types = []
    for r in res:
        if r[0] not in types: types.append(r[0])
    refs = {t: [] for t in types}
    for t, i, n, a, d in res:
        off = 0xFFFF
        if n:
            off = len(noms); noms += pstr(n)
        refs[t].append(struct.pack('>hHI', i, off, (a << 24) | len(donnees)) + bytes(4))
        donnees += struct.pack('>I', len(d)) + d
    lt = struct.pack('>H', len(types) - 1); off_ref = 2 + 8 * len(types); listes = b''
    for t in types:
        lt += t + struct.pack('>HH', len(refs[t]) - 1, off_ref + len(listes))
        listes += b''.join(refs[t])
    corps = struct.pack('>IHHHH', 0, 0, 0, 28, 28 + len(lt) + len(listes)) + lt + listes + bytes(noms)
    tete = struct.pack('>IIII', 256, 256 + len(donnees), len(donnees), 16 + len(corps))
    return tete + bytes(240) + bytes(donnees) + tete + corps

def ressources(init_pef, panneau_pef):
    ic, _ = icones()
    res = [(b'INIT', ID_INIT, None, SYS_HEAP | LOCKED, rdes(INFO_INIT, init_pef)),
           (b'cdev', ID, None, LOCKED, rdes(INFO_CDEV, panneau_pef)),
           (b'DITL', ID, None, 0, ditl(ELEMENTS)),
           (b'nrct', ID, None, 0, NRCT),
           (b'mach', ID, None, 0, MACH),
           (b'STR#', ID, None, 0, str_liste(TEXTES)),
           (b'BNDL', ID, None, 0, b'UXfx' + struct.pack('>hh', 0, 1)
                + b'ICN#' + struct.pack('>hhh', 0, 0, ID) + b'FREF' + struct.pack('>hhh', 0, 0, ID)),
           (b'FREF', ID, None, 0, b'cdev' + struct.pack('>h', 0) + pstr('')),
           (b'UXfx', 0, 'Owner resource', 0, pstr('UX fixer %s' % VERSION)),
           (b'vers', 1, None, 0, vers('1.0' + VERSION, '1.0%s, © 2026 Alexandre Lollini' % VERSION)),
           (b'vers', 2, None, 0, vers(VERSION, 'UX fixer %s' % VERSION))]
    res += [(t.encode(), ID, None, 0, d) for t, d in ic]
    return res

if __name__ == '__main__':
    args = sys.argv[1:]
    fourche_sortie = apercus = None
    if '--fourche' in args:
        k = args.index('--fourche'); fourche_sortie = args[k + 1]; del args[k:k + 2]
    if '--apercus' in args:
        k = args.index('--apercus'); apercus = args[k + 1]; del args[k:k + 2]
    init_pef, panneau_pef, sortie = args
    rf = fourche(ressources(open(init_pef, 'rb').read(), open(panneau_pef, 'rb').read()))
    if fourche_sortie:
        open(fourche_sortie, 'wb').write(rf)
    if apercus:
        import numpy as np
        from PIL import Image
        os.makedirs(apercus, exist_ok=True)
        _, dessin = icones()
        for taille in (32, 16):
            rgb, a = dessin(taille)
            img = Image.fromarray(np.dstack([rgb, a]).round().astype(np.uint8), 'RGBA')
            fond = Image.new('RGBA', img.size, (190, 190, 205, 255)); fond.alpha_composite(img)
            fond.resize((taille * 8,) * 2, Image.NEAREST).save(os.path.join(apercus, 'icone_%d.png' % taille))
    import paquet_sit as p
    dossier = '%s %s' % (NOM, VERSION)
    lisez = os.path.join(RACINE, 'ux-fixer', 'doc', '%s - Lisez-moi.txt' % dossier)
    elements = [(b'cdev', b'UXfx', p.HAS_BUNDLE, NOM, rf, b''),
                (b'TEXT', b'ttxt', 0, '%s - Lisez-moi.txt' % dossier, b'', p.texte_mac(lisez))]
    print('%s : %d octets' % (sortie, p.archive(sortie, dossier, elements)))
