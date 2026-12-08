#!/usr/bin/env python3
# faire_alex_grey.py - fabrique « Alex grey » (version finale), thème Kaleidoscope 2, et son
# archive StuffIt prête à publier.
#
# Tout est dessiné ici, aucune icône n'est copiée de Kaleidoscope :
#   - couleurs d'accent (menu Accent Color du tableau de bord) : pour chacune
#     des 18 couleurs, surlignage des menus, curseurs d'ascenseur et barre de
#     progression ; Lavender = le surlignage d'origine de Kaleidoscope,
#     Sapphire = celui d'« Alex grey 2 » ; curseurs d'ascenseur de Lavender
#     pour Sapphire, de French Blue pour Silver (ASCENSEURS_DE) ;
#   - fond de menu gris Platinum et texte noir (cicn -12272) ;
#   - curseurs d'ascenseur unis, sans poignée (normal, enfoncé ; vertical et
#     horizontal ; fantôme gris) ;
#   - barres de titre unies, sans rayures : documents, dialogues, alertes,
#     palettes flottantes ;
#   - tables de couleurs Platinum dans le thème lui-même : sans elles,
#     Kaleidoscope dessine au démarrage des fonds blancs et des onglets plats
#     jusqu'à ce qu'on resélectionne le thème (cas d'« a greyscale kaleidoscope ») ;
#   - la flèche verte (crsr 0), fleche-verte.crsr : la case « Arrow Cursor »
#     du tableau de bord Kaleidoscope permet de garder la flèche habituelle.
#
# Python standard seulement. Usage, depuis la racine du dépôt :
#   python3 -I alex-grey/faire_alex_grey.py "downloads/Alex grey.sit"
#   python3 -I alex-grey/faire_alex_grey.py --fourches <dossier>   (fourche seule, pour les essais)
import os, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, '..', 'outils'))

ATTR = 0x60                    # resSysHeap | resPurgeable : exigé par Kaleidoscope

# ---------- couleurs et icônes ----------

def rgb16(h):
    """'dddddd' (8 bits par composante) ou 'dddedddeddde' (16 bits)."""
    if len(h) == 6:
        return tuple(int(h[k:k + 2], 16) * 257 for k in (0, 2, 4))
    return tuple(int(h[k:k + 4], 16) for k in (0, 4, 8))

def table(couleurs):
    """ColorTable Apple : seed 0, flags 0, entrées (valeur, R, V, B)."""
    out = struct.pack('>IHH', 0, 0, len(couleurs) - 1)
    for v, h in enumerate(couleurs):
        out += struct.pack('>4H', v, *rgb16(h))
    return out

def cicn(lignes):
    """Encode un 'cicn' 4 bits. lignes : liste de lignes de couleurs hexa ('' = transparent)."""
    h, w = len(lignes), len(lignes[0])
    palette = []
    for l in lignes:
        for c in l:
            if c and c not in palette:
                palette.append(c)
    rb = ((w * 4 + 15) // 16) * 2                    # octets par ligne, nombre pair
    mrb = ((w + 15) // 16) * 2
    bornes = struct.pack('>4h', 0, 0, h, w)
    pixmap = struct.pack('>IH', 0, 0x8000 | rb) + bornes + struct.pack(
        '>hhIIIhhhhIII', 0, 0, 0, 0x480000, 0x480000, 0, 4, 1, 4, 0, 0, 0)
    masque = bytearray(mrb * h); nb = bytearray(mrb * h); pix = bytearray(rb * h)
    for y, l in enumerate(lignes):
        for x, c in enumerate(l):
            if c == '':
                continue                                   # transparent
            masque[y * mrb + x // 8] |= 0x80 >> (x % 8)
            r, g, b = (int(c[k:k + 2], 16) for k in (0, 2, 4))
            if r * 30 + g * 59 + b * 11 < 50 * 255:        # foncé : noir sur écran 1 bit
                nb[y * mrb + x // 8] |= 0x80 >> (x % 8)
            pix[y * rb + x // 2] |= palette.index(c) << (4 if x % 2 == 0 else 0)
    bitmap = struct.pack('>IH', 0, mrb) + bornes
    return (pixmap + bitmap + bitmap + struct.pack('>I', 0) + bytes(masque) + bytes(nb)
            + table(palette) + bytes(pix))

def bloc(w, h, cadre, coin, clair, fond, sombre):
    """Curseur d'ascenseur en relief, sans poignée : cadre noir, reflet clair
    en haut et à gauche (coin plus clair), ombre en bas et à droite."""
    lignes = []
    for y in range(h):
        l = []
        for x in range(w):
            if x in (0, w - 1) or y in (0, h - 1):
                l.append(cadre); continue
            haut, gauche, bas, droite = y == 1, x == 1, y == h - 2, x == w - 2
            if haut and gauche: l.append(coin)
            elif (haut and droite) or (bas and gauche): l.append(fond)
            elif haut or gauche: l.append(clair)
            elif bas or droite: l.append(sombre)
            else: l.append(fond)
        lignes.append(l)
    return lignes

FANTOME = ('000000', 'eeeeee', 'dddddd', 'bbbbbb', '888888')

# Rampes des couleurs d'accent de Mac OS 8 (valeurs des clut 300 à 318 de
# Kaleidoscope), du plus clair (0) au plus foncé (7). Les 8 premières ont leurs
# ressources aux numéros d'origine, les 10 suivantes (Kaleidoscope 1.7.3) à
# partir de -12256 (menus) et -9472 (curseurs d'ascenseur).
ACCENTS = [
    ('Lavender', ['eeeeee', 'ccccff', '9999ff', '6666cc', '333399', '000088', '000055', '000000']),
    ('Gold', ['ffff99', 'ffff00', 'cccc00', '999900', '666600', '333300', '111111', '000000']),
    ('Emerald', ['ccffcc', '66ff99', '33cc66', '339966', '006633', '004400', '002200', '000000']),
    ('Turquoise', ['ccffff', '66ffff', '00ccff', '0099cc', '006699', '003366', '000022', '000000']),
    ('Crimson', ['ffcccc', 'ff9999', 'ff6666', 'cc3333', '990000', '770000', '440000', '000000']),
    ('Magenta', ['ffccff', 'ff99ff', 'cc66cc', '993399', '660066', '330033', '220000', '000000']),
    ('Sapphire', ['eeeeee', '99ccff', '6699ff', '3366ff', '0033cc', '000099', '000055', '000000']),
    ('Silver', ['eeeeee', 'cccccc', 'aaaaaa', '777777', '555555', '333333', '222222', '000000']),
    ('Aquamarine', ['ccffff', '66ffcc', '00cc99', '009999', '006666', '003333', '002200', '000000']),
    ('Copper', ['ffffcc', 'ffcc99', 'ff9966', 'cc6633', '993300', '660000', '220000', '000000']),
    ('French Blue', ['eeeeee', 'ccccff', '9999cc', '666699', '333366', '000022', '000011', '000000']),
    ('Ivy', ['ccffcc', '99cc99', '669966', '336633', '003300', '002200', '001100', '000000']),
    ('Lime', ['ffffcc', 'ccff66', '99cc66', '669900', '336600', '004400', '003300', '000000']),
    ('Nutmeg', ['ffffcc', 'ffcc99', 'cc9966', '996633', '663300', '220000', '110000', '000000']),
    ('Olive', ['ffffcc', 'cccc99', '999966', '666633', '333300', '002200', '001100', '000000']),
    ('Plum', ['ffccff', 'cc99cc', '996699', '663366', '330033', '220000', '110000', '000000']),
    ('Rose', ['eeeeee', 'ffcccc', 'cc9999', '996666', '663333', '440000', '220000', '000000']),
    ('Teal', ['eeeeee', '99cccc', '669999', '336666', '003333', '002200', '001100', '000000']),
]

# Curseurs d'ascenseur empruntés à une autre couleur (choix d'Alex) : le menu
# garde sa propre couleur, seuls les curseurs changent.
ASCENSEURS_DE = {'Sapphire': 'Lavender', 'Silver': 'French Blue'}

def surlignage(gauche, anneau, droite, texte):
    """Élément de menu au format K1 (8 x 4) : colonnes gauche et droite =
    liserés du menu, anneau = fond, trait central épais = texte."""
    bord = [gauche] + [anneau] * 6 + [droite]
    milieu = [gauche, anneau] + [texte] * 4 + [anneau, droite]
    return [bord, milieu, milieu[:], bord[:]]

def progression(r):
    """Barre de progression K1 (12 x 14) : ombre grise en haut à gauche, cadre
    noir, reflet blanc en bas à droite ; intérieur en cylindre, clair en haut."""
    T = ''
    l = [[T] * 12 for _ in range(14)]
    for x in range(11): l[0][x] = 'aaaaaa'
    for y in range(1, 13): l[y][0] = 'aaaaaa'
    for x in range(1, 11): l[1][x] = l[12][x] = '000000'
    for y in range(1, 13): l[y][1] = l[y][10] = '000000'
    for y in range(1, 13): l[y][11] = 'ffffff'
    for x in range(1, 12): l[13][x] = 'ffffff'
    for y, k in zip(range(2, 12), (3, 2, 1, 0, 0, 1, 2, 3, 4, 5)):
        for x in range(2, 10): l[y][x] = r[k]
    return l

def ressources(nom, description, fleche):
    """Liste (type, id, nom, données) du thème."""
    r = []
    for k, (accent, R) in enumerate(ACCENTS):
        # numéros : 8 couleurs d'origine, puis 10 couleurs ajoutées en 1.7.3
        menu = -12287 + k if k < 8 else -12256 + (k - 8)
        ascenseur = -10208 + 4 * k if k < 8 else -9472 + 4 * (k - 8)
        Ra = dict(ACCENTS)[ASCENSEURS_DE.get(accent, accent)]
        normal, enfonce = ('000000',) + tuple(Ra[0:4]), ('000000',) + tuple(Ra[1:5])
        r.append((b'cicn', menu, 'Menu Highlight: ' + accent,
                  cicn(surlignage(R[3], R[4], R[5], 'ffffff'))))
        for i, (w, h), pal, n in ((ascenseur, (16, 17), normal, 'Scroll thumb V'),
                                  (ascenseur + 1, (16, 17), enfonce, 'Scroll thumb V pressed'),
                                  (ascenseur + 2, (17, 16), normal, 'Scroll thumb H'),
                                  (ascenseur + 3, (17, 16), enfonce, 'Scroll thumb H pressed')):
            r.append((b'cicn', i, '%s: %s' % (n, accent), cicn(bloc(w, h, *pal))))
        if k < 8:                       # barres de progression K1 : 8 couleurs d'origine
            r.append((b'cicn', -10223 + k, 'Progress Bar: ' + accent, cicn(progression(R))))
    r.append((b'cicn', -12272, 'Menu', cicn(surlignage('dddddd', 'dddddd', 'dddddd', '000000'))))
    for i, (w, h), n in ((-8272, (16, 17), 'Ghost thumb V'), (-8271, (17, 16), 'Ghost thumb H')):
        r.append((b'cicn', i, n, cicn(bloc(w, h, *FANTOME))))
    for i, (w, h), c, n in ((-14331, (16, 13), 'cccccc', 'Document title bar'),
                            (-14325, (16, 13), 'cccccc', 'Dialog title bar'),
                            (-14321, (16, 13), 'ffcccc', 'Alert title bar'),
                            (-14314, (9, 9), 'cccccc', 'Palette title bar')):
        r.append((b'cicn', i, n, cicn([[c] * w for _ in range(h)])))
    # Couleurs Platinum (codes de partie du guide K1 : 0 cadre, 1 fond, 2 texte,
    # 3 reflet clair, 4 reflet sombre, 5 biseau clair, 6 biseau sombre)
    r.append((b'clut', -14336, 'Active Header', table(
        ['000000', 'dddddd', '000000', 'ffffff', 'aaaaaa', 'ffffff', 'aaaaaa'])))
    r.append((b'clut', -14335, 'Inactive Header', table(
        ['555555', 'dddddd', '555555', 'dddddd', 'dddddd', 'dddddd', '777777'])))
    # Dialogues et alertes : partie 0 = fond, 2 = texte ; le fond des alertes
    # diffère de 1 (c'est ainsi que Kaleidoscope distingue les alertes)
    r.append((b'dctb', -14336, None, table(['dddddd', '000000', '000000', '000000', 'ffffff'])))
    r.append((b'actb', -14336, None, table(['dddedddeddde', '000000', '000000', '000000', 'ffffff'])))
    if fleche is not None:
        r.append((b'crsr', 0, 'Green arrow', fleche))
    r.append((b'Colr', 129, None, bytes([1, 1, 0x20, 1, 0]) + bytes(11)))   # K2, avec accents
    chaines = struct.pack('>H', 2)
    for t in (nom, description):
        e = t.encode('mac_roman'); chaines += bytes([len(e)]) + e
    r.append((b'STR#', -14320, None, chaines))
    return r

# ---------- fourche de ressources ----------

def fourche(res):
    """Écrit une fourche de ressources Mac (format du Resource Manager)."""
    donnees = bytearray(); noms = bytearray(); types = []
    for t, i, n, d in res:
        if t not in types:
            types.append(t)
    refs = {t: [] for t in types}
    for t, i, n, d in res:
        off_nom = 0xFFFF
        if n:
            off_nom = len(noms); e = n.encode('mac_roman'); noms += bytes([len(e)]) + e
        refs[t].append(struct.pack('>hHI', i, off_nom, (ATTR << 24) | len(donnees)) + bytes(4))
        donnees += struct.pack('>I', len(d)) + d
    liste_types = struct.pack('>H', len(types) - 1)
    off_ref = 2 + 8 * len(types); listes = b''
    for t in types:
        liste_types += t + struct.pack('>HH', len(refs[t]) - 1, off_ref + len(listes))
        listes += b''.join(refs[t])
    off_noms = 28 + len(liste_types) + len(listes)
    carte_corps = struct.pack('>IHHHH', 0, 0, 0, 28, off_noms) + liste_types + listes + bytes(noms)
    off_donnees, off_carte = 256, 256 + len(donnees)
    entete = struct.pack('>IIII', off_donnees, off_carte, len(donnees), 16 + len(carte_corps))
    return entete + bytes(240) + bytes(donnees) + entete + carte_corps

NOM = 'Alex grey'

def theme():
    fleche = open(os.path.join(ICI, 'fleche-verte.crsr'), 'rb').read()
    return fourche(ressources(NOM, 'Quiet greyscale Platinum: no stripes, plain scroll thumbs, '
                              'clean from startup, all accent colours, green arrow. '
                              'By Alexandre Lollini, 2026.', fleche))

if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--fourches':
        open(os.path.join(sys.argv[2], NOM + '.rsrc'), 'wb').write(theme())
        sys.exit(0)
    import paquet_sit as p
    sortie = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ICI, '..', 'downloads', NOM + '.sit')
    elements = [(b'TEXT', b'ttxt', 0, 'Read Me', b'', p.texte_mac(os.path.join(ICI, 'Read Me.txt')))]
    elements += [(b'Colr', b'Acid', 0, NOM, theme(), b'')]
    print(p.archive(sortie, NOM, elements), 'octets :', sortie)
