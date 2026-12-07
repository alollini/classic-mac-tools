#!/usr/bin/env python3
# faire_alex_grey.py - fabrique « Alex grey v2 », deux thèmes Kaleidoscope 2
# (avec et sans la flèche verte) et leur archive StuffIt prête à publier.
#
# Tout est dessiné ici, aucune icône n'est copiée de Kaleidoscope :
#   - curseurs d'ascenseur unis, sans poignée (normal, enfoncé, fantôme ;
#     vertical et horizontal) ;
#   - barres de titre unies, sans rayures : documents, dialogues, alertes,
#     palettes flottantes ;
#   - tables de couleurs Platinum dans le thème lui-même : sans elles,
#     Kaleidoscope dessine au démarrage des fonds blancs et des onglets plats
#     jusqu'à ce qu'on resélectionne le thème (cas d'« a greyscale kaleidoscope ») ;
#   - « Alex grey v2 » seulement : la flèche verte (crsr 0), fleche-verte.crsr.
#
# Python standard seulement. Usage, depuis la racine du dépôt :
#   python3 -I alex-grey/faire_alex_grey.py "downloads/Alex grey v2.sit"
#   python3 -I alex-grey/faire_alex_grey.py --fourches <dossier>   (fourches seules, pour les essais)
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
    """Encode un 'cicn' 4 bits, opaque. lignes : liste de lignes de couleurs hexa."""
    h, w = len(lignes), len(lignes[0])
    palette = []
    for l in lignes:
        for c in l:
            if c not in palette:
                palette.append(c)
    rb = ((w * 4 + 15) // 16) * 2                    # octets par ligne, nombre pair
    mrb = ((w + 15) // 16) * 2
    bornes = struct.pack('>4h', 0, 0, h, w)
    pixmap = struct.pack('>IH', 0, 0x8000 | rb) + bornes + struct.pack(
        '>hhIIIhhhhIII', 0, 0, 0, 0x480000, 0x480000, 0, 4, 1, 4, 0, 0, 0)
    masque = bytearray(mrb * h); nb = bytearray(mrb * h); pix = bytearray(rb * h)
    for y, l in enumerate(lignes):
        for x, c in enumerate(l):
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

NORMAL = ('000000', 'eeeeee', 'ccccff', '9999ff', '6666cc')
ENFONCE = ('000000', 'ccccff', '9999ff', '6666cc', '333399')
FANTOME = ('000000', 'eeeeee', 'dddddd', 'bbbbbb', '888888')

def ressources(nom, description, fleche):
    """Liste (type, id, nom, données) d'un thème."""
    r = []
    for i, (w, h), pal, n in ((-10208, (16, 17), NORMAL, 'Scroll thumb V'),
                              (-10207, (16, 17), ENFONCE, 'Scroll thumb V pressed'),
                              (-10206, (17, 16), NORMAL, 'Scroll thumb H'),
                              (-10205, (17, 16), ENFONCE, 'Scroll thumb H pressed'),
                              (-8272, (16, 17), FANTOME, 'Ghost thumb V'),
                              (-8271, (17, 16), FANTOME, 'Ghost thumb H')):
        r.append((b'cicn', i, n, cicn(bloc(w, h, *pal))))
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
    r.append((b'Colr', 129, None, bytes([1, 1, 0x20, 0, 0]) + bytes(11)))   # K2, sans accents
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

def les_deux():
    fleche = open(os.path.join(ICI, 'fleche-verte.crsr'), 'rb').read()
    return [
        ('Alex grey v2', fourche(ressources(
            'Alex grey v2', 'Quiet greyscale Platinum: no stripes, plain scroll thumbs, '
            'clean from startup, green arrow. By Alexandre Lollini, 2026.', fleche))),
        ('Alex grey v2 no cursor', fourche(ressources(
            'Alex grey v2 no cursor', 'Quiet greyscale Platinum: no stripes, plain scroll '
            'thumbs, clean from startup. By Alexandre Lollini, 2026.', None))),
    ]

if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--fourches':
        for nom, rf in les_deux():
            open(os.path.join(sys.argv[2], nom + '.rsrc'), 'wb').write(rf)
        sys.exit(0)
    import paquet_sit as p
    sortie = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ICI, '..', 'downloads', 'Alex grey v2.sit')
    elements = [(b'TEXT', b'ttxt', 0, 'Read Me', b'', p.texte_mac(os.path.join(ICI, 'Read Me.txt')))]
    elements += [(b'Colr', b'Acid', 0, nom, rf, b'') for nom, rf in les_deux()]
    print(p.archive(sortie, 'Alex grey v2', elements), 'octets :', sortie)
