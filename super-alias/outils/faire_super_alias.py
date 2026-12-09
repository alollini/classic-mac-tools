#!/usr/bin/env python3
# faire_super_alias.py - assemble l'application « Super alias » (APPL, créateur
# 'UXsa') : code PowerPC de Retro68 dans la fourche de données, ressources
# faites ici ; puis l'archive StuffIt avec son Lisez-moi.
#   python3 -I super-alias/outils/faire_super_alias.py <superalias.pef> <sortie.sit> [--fourche f] [--apercus d]
#   python3 -I super-alias/outils/faire_super_alias.py --icones   (redessine res/icones.txt)
# Python plutôt que Rez, comme pour UX fixer : mêmes octets quelles que soient
# les interfaces, et l'essai relit exactement ce qui est livré. Les icônes sont
# dessinées une fois et gardées dans res/icones.txt : Pillow ne lisse pas tout
# à fait pareil d'une version à l'autre (10.2 sur GitHub).
import os, struct, sys

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.join(ICI, '..', '..')
sys.path.insert(0, os.path.join(RACINE, 'outils'))

VERSION = 'd4'
NOM = 'Super alias'
CREATEUR = b'UXsa'

def mr(t):
    return t.encode('mac_roman')

def pstr(t):
    b = mr(t) if isinstance(t, str) else t
    assert len(b) <= 255, t
    return bytes([len(b)]) + b

# --- textes (STR# 128 ; ordre = enum S_* de super_alias.c) ----------------------
TEXTES = [
    'Super alias clé',
    ' alias',
    'Volume « * » connecté. Créer pose son icône sur le bureau.',
    '« * » est sur le bureau. Pour l’essayer : éjectez le volume, puis double-cliquez '
    'cette icône. Rangez-la où vous voulez.',
    'Tapez l’adresse IP du serveur, par exemple 192.168.1.20 (ou 192.168.1.20:548).',
    'Tapez le nom du volume, ou cliquez Choisir… pour le prendre dans la liste du serveur.',
    'Impossible d’écrire la clé de ce Mac dans le dossier Préférences (disque verrouillé ou plein ?).',
    'Impossible de poser l’icône sur le bureau (erreur *).',
    'Sous Classic, connectez-vous depuis Mac OS X (menu Aller, Se connecter au serveur) : '
    'le volume apparaît aussi dans Classic.',
    'La clé de ce Mac est introuvable (dossier Préférences, « Super alias clé ») : recréez ce '
    'super alias avec l’application Super alias.',
    'Ce super alias a été fait sur un autre Mac, ou avec une autre clé : recréez-le avec '
    'l’application Super alias.',
    'Ce super alias est abîmé : recréez-le avec l’application Super alias.',
    'Le serveur refuse ce nom ou ce mot de passe (s’il a changé, recréez le super alias).',
    'Aucun serveur AppleShare ne répond à l’adresse *. Est-il allumé, son partage de fichiers '
    'est-il activé, et le réseau marche-t-il ?',
    'Ce serveur n’accepte que les mots de passe envoyés en clair : Super alias refuse de '
    'l’envoyer ainsi.',
    'Connexion impossible (erreur *).',
    ' (erreur *)',
    'Le serveur * répond, mais AppleShare le croit absent : avant de se connecter, il vérifie '
    'l’adresse par un ping, que ce réseau ne laisse sans doute pas passer (émulateur). Remède '
    'dans le Lisez-moi, à « Ping ».',
]

def str_liste(textes):
    return struct.pack('>H', len(textes)) + b''.join(pstr(t) for t in textes)

# --- dialogues ------------------------------------------------------------------
BOUTON, STATIQUE, SAISIE = 4, 8, 16

def ditl(elements):
    # texte (sans son octet de longueur) complété à une longueur paire, comme le
    # lit le Dialog Manager et comme l'écrit Rez
    d = struct.pack('>h', len(elements) - 1)
    for (h, g, b, dr), genre, actif, texte in elements:
        t = mr(texte)
        d += struct.pack('>I4hBB', 0, h, g, b, dr, genre | (0 if actif else 0x80), len(t)) + t + bytes(len(t) & 1)
    return d

DIALOGUE = [  # même ordre que iCreer... dans super_alias.c
    ((192, 332, 212, 404), BOUTON, True, 'Créer'),
    ((192, 244, 212, 316), BOUTON, True, 'Annuler'),
    ((16, 16, 32, 120), STATIQUE, False, 'Adresse IP :'),
    ((16, 128, 32, 308), SAISIE, True, ''),
    ((46, 16, 62, 120), STATIQUE, False, 'Nom :'),
    ((46, 128, 62, 308), SAISIE, True, ''),
    ((76, 16, 92, 120), STATIQUE, False, 'Mot de passe :'),
    ((76, 128, 92, 308), SAISIE, True, ''),
    ((106, 16, 122, 120), STATIQUE, False, 'Volume :'),
    ((106, 128, 122, 308), SAISIE, True, ''),
    ((104, 324, 124, 404), BOUTON, True, 'Choisir…'),
    ((138, 16, 184, 404), STATIQUE, False,
     'Tapez l’adresse du serveur, votre nom et votre mot de passe, puis Choisir… : le serveur '
     'montre ses volumes. Créer pose l’icône sur le bureau.'),
]
ALERTE = [((132, 296, 152, 368), BOUTON, True, 'OK'),       # d4 : 6 lignes de texte
          ((12, 68, 122, 368), STATIQUE, False, '^0')]
MOBILE, CENTRE = 5, 0x300A                  # movableDBoxProc, alertPositionMainScreen

def dlog(rect, titre, ditl_id):
    d = struct.pack('>4hhBBBBIh', *rect, MOBILE, 1, 0, 0, 0, 0, ditl_id) + pstr(titre)
    if len(d) % 2: d += b'\0'
    return d + struct.pack('>H', CENTRE)

def alrt(rect, ditl_id):
    return struct.pack('>4hhHH', *rect, ditl_id, 0x4444, CENTRE)   # 4 étapes : OK, visible, silence

# --- application ------------------------------------------------------------------
def cfrg(nom):
    """Un fragment PowerPC, application, toute la fourche de données (CodeFragments.h)."""
    m = b'pwpc' + struct.pack('>IIIIHBBIIII', 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0)
    corps = pstr(nom)
    taille = (len(m) + 2 + len(corps) + 3) // 4 * 4
    m += struct.pack('>H', taille) + corps
    return struct.pack('>8I', 0, 0, 1, 0, 0, 0, 0, 1) + m + bytes(taille - len(m))

SIZE = struct.pack('>HII', 0x5880, 384 * 1024, 256 * 1024)
# 0x5880 : suspend/resume, arrière-plan, activation, 32 bits ; pas d'événements Apple

def vers(court, long_):
    return struct.pack('>BBBBh', 1, 0, 0x20, int(VERSION[1:]), 1) + pstr(court) + pstr(long_)

# --- icônes : un disque réseau (copies) ; avec une clé (l'application) -------------
def icones():
    import numpy as np
    from PIL import Image, ImageFilter
    import icones_base as ib

    def dessin(taille, cle):
        t = ib.Toile(taille, 32)            # dessiné en 32 unités, quelle que soit la taille
        px = 32 / taille                    # une unité = px pixels de l'icône finale
        P = t.pt
        def forme(f):
            return t.masque(lambda d, t: f(d))
        # ombre douce sous le disque : c'est elle qui profite du masque 8 bits
        if taille >= 32:
            m = forme(lambda d: d.ellipse([*P(4, 18.5), *P(28, 24.5)], fill=255))
            m = m.filter(ImageFilter.GaussianBlur(1.3 * t.u))
            t.peindre(m.point(lambda v: v * 0.38), (0, 0, 0))
        # le réseau : une ligne bleue et le câble qui y descend
        bus = forme(lambda d: d.rounded_rectangle([*P(2.5, 24.6), *P(29.5, 28.4)], radius=1.9 * t.u, fill=255))
        t.peindre(bus, ib.degrade_vertical((0x6C, 0xA8, 0xF5), (0x1C, 0x50, 0xB4), 24.6, 28.4))
        t.peindre(t.contour(bus, max(1.0, px * 0.9)), (0x10, 0x2A, 0x66))
        cab = forme(lambda d: d.rectangle([*P(14.6, 19), *P(17.4, 25.2)], fill=255))
        t.peindre(cab, ib.degrade_vertical((0x50, 0x58, 0x66), (0x22, 0x28, 0x34), 19, 25.2))
        if taille >= 32:
            prise = forme(lambda d: d.rounded_rectangle([*P(12.6, 23.4), *P(19.4, 26.2)], radius=0.8 * t.u, fill=255))
            t.peindre(prise, (0x2C, 0x33, 0x40))
            for x in (5.2, 24.4):            # deux prises claires sur la ligne : un réseau
                n = forme(lambda d, x=x: d.rounded_rectangle([*P(x, 25.6), *P(x + 2.4, 27.4)], radius=0.5 * t.u, fill=255))
                t.peindre(n, (0xD8, 0xEA, 0xFF))
        # le disque : dessus clair en perspective, face avant platine
        dessus = [(6.5, 5.5), (25.5, 5.5), (29, 10), (3, 10)]
        face = (3, 10, 29, 20.5)
        md = forme(lambda d: d.polygon([P(*p) for p in dessus], fill=255))
        mf = forme(lambda d: d.rectangle([*P(face[0], face[1]), *P(face[2], face[3])], fill=255))
        t.peindre(md, ib.degrade_vertical((0xFF, 0xFF, 0xFF), (0xE6, 0xE6, 0xEC), 5.5, 10))
        t.peindre(mf, ib.degrade_vertical((0xE2, 0xE2, 0xE8), (0xAE, 0xAE, 0xBA), 10, 20.5))
        arete = forme(lambda d: d.rectangle([*P(3, 10), *P(29, 10 + 0.9 * px)], fill=255))
        t.peindre(arete, (0x8C, 0x8C, 0x99))
        tout = Image.fromarray(np.maximum(np.asarray(md), np.asarray(mf)))
        t.peindre(t.contour(tout, max(1.0, px * 0.9)), (0x44, 0x44, 0x52))
        if taille >= 32:                    # fente et voyant : seulement en 32
            fente = forme(lambda d: d.rounded_rectangle([*P(6, 14.6), *P(17, 16.4)], radius=0.6 * t.u, fill=255))
            t.peindre(fente, (0x5E, 0x5E, 0x6C))
        r = 1.7 if taille >= 32 else 2.1
        led = forme(lambda d: d.ellipse([*P(25 - r, 15.5 - r), *P(25 + r, 15.5 + r)], fill=255))
        t.peindre(led, ib.degrade_vertical((0xB4, 0xFF, 0xA8), (0x1E, 0xC8, 0x3C), 15.5 - r, 15.5 + r))
        t.peindre(t.contour(led, 0.6), (0x16, 0x78, 0x2A))
        if cle:                             # l'application : une clé dorée en bas à droite
            anneau = forme(lambda d: d.ellipse([*P(21.3, 16.8), *P(30.7, 26.2)], fill=255))
            trou = forme(lambda d: d.ellipse([*P(24.6, 20.1), *P(27.4, 22.9)], fill=255))
            tige = forme(lambda d: d.polygon([P(22.2, 23.6), P(24.4, 25.8), P(17.2, 31.6), P(15.0, 29.4)], fill=255))
            dents = forme(lambda d: d.polygon([P(17.6, 27.6), P(19.6, 29.6), P(17.6, 31.0), P(16.4, 29.8)], fill=255))
            a, tr = np.asarray(anneau, dtype=float), np.asarray(trou, dtype=float)
            m = np.clip(np.maximum(np.maximum(a, np.asarray(tige, dtype=float)), np.asarray(dents, dtype=float)) - tr, 0, 255)
            m = Image.fromarray(m.astype(np.uint8))
            t.peindre(m, ib.degrade_vertical((0xFF, 0xDE, 0x5A), (0xC2, 0x82, 0x0E), 16.8, 31.6))
            t.peindre(t.contour(m, max(1.0, px * 0.9)), (0x6A, 0x42, 0x00))
        return t.reduire()

    def famille(cle):
        """classiques (ICN#, icl4, icl8, ics#, ics4, ics8) et icns 32 bits (ICN# dedans :
        Mac OS 9.0.4 l'exige, essais d'Iconizer du 28 nov. 2026)"""
        clas, el = [], b''
        for taille, mono, q4, q8, t32, tm in ((32, 'ICN#', 'icl4', 'icl8', b'il32', b'l8mk'),
                                              (16, 'ics#', 'ics4', 'ics8', b'is32', b's8mk')):
            rgb, a = dessin(taille, cle)
            m = ib.masque_de(a)
            nb = ib.bits(ib.noir_blanc(rgb, m)) + ib.bits(m)
            clas += [(mono, nb), (q4, ib.nibbles(ib.indexe(rgb, m, ib.PAL4))),
                     (q8, bytes(ib.indexe(rgb, m, ib.PAL8).astype(np.uint8).flatten()))]
            el += (ib.element(mono.encode('mac_roman'), nb) + ib.element(t32, ib.argb32(rgb, a))
                   + ib.element(tm, bytes(a.round().astype(np.uint8).flatten())))
        return clas, b'icns' + struct.pack('>I', len(el) + 8) + el

    return famille(True), famille(False), dessin

# --- fourche de ressources (même format que ux-fixer/outils/faire_tdb.py) ------------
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

ICONES = os.path.join(ICI, '..', 'res', 'icones.txt')

def ecrire_icones():
    (appli, icns_appli), (_, icns_copie), _ = icones()
    lignes = ['# Super alias : icônes faites par outils/faire_super_alias.py --icones (ne pas éditer).',
              '# type, numéro, données ; famille 128 : l\'application, icns 129 : chaque icône créée.']
    lignes += ['%s 128 %s' % (t, d.hex()) for t, d in appli]
    lignes += ['icns 128 %s' % icns_appli.hex(), 'icns 129 %s' % icns_copie.hex()]
    open(ICONES, 'w', encoding='utf-8').write('\n'.join(lignes) + '\n')

def icones_gardees():
    res = []
    for ligne in open(ICONES, encoding='utf-8'):
        if ligne.startswith('# ') or not ligne.strip(): continue
        t, i, h = ligne.split()
        res.append((t.encode('mac_roman'), int(i), None, 0, bytes.fromhex(h)))
    return res

def ressources():
    res = [(b'cfrg', 0, None, 0, cfrg(NOM)),
           (b'SIZE', -1, None, 0, SIZE),
           (b'DLOG', 128, None, 0, dlog((0, 0, 228, 420), NOM, 128)),
           (b'DITL', 128, None, 0, ditl(DIALOGUE)),
           (b'ALRT', 129, None, 0, alrt((0, 0, 164, 380), 129)),
           (b'DITL', 129, None, 0, ditl(ALERTE)),
           (b'STR#', 128, None, 0, str_liste(TEXTES)),
           (b'BNDL', 128, None, 0, CREATEUR + struct.pack('>hh', 0, 1)
                + b'ICN#' + struct.pack('>hhh', 0, 0, 128) + b'FREF' + struct.pack('>hhh', 0, 0, 128)),
           (b'FREF', 128, None, 0, b'APPL' + struct.pack('>h', 0) + pstr('')),
           (CREATEUR, 0, 'Owner resource', 0, pstr('%s %s' % (NOM, VERSION))),
           (b'vers', 1, None, 0, vers('1.0' + VERSION, '1.0%s, © 2026 Alexandre Lollini' % VERSION)),
           (b'vers', 2, None, 0, vers(VERSION, '%s %s' % (NOM, VERSION)))]
    return res + icones_gardees()    # famille 128 et icns 128 : l'application ; icns 129 : chaque icône créée

if __name__ == '__main__':
    args = sys.argv[1:]
    if args == ['--icones']:
        ecrire_icones(); print(ICONES); sys.exit(0)
    fourche_sortie = apercus = None
    if '--fourche' in args:
        k = args.index('--fourche'); fourche_sortie = args[k + 1]; del args[k:k + 2]
    if '--apercus' in args:
        k = args.index('--apercus'); apercus = args[k + 1]; del args[k:k + 2]
    pef, sortie = args
    code = open(pef, 'rb').read()
    assert code[:12] == b'Joy!peffpwpc', 'pas un fragment PEF PowerPC'
    rf = fourche(ressources())
    if fourche_sortie:
        open(fourche_sortie, 'wb').write(rf)
    if apercus:
        import numpy as np
        from PIL import Image
        os.makedirs(apercus, exist_ok=True)
        _, _, dessin = icones()
        for cle, nom in ((False, 'icone'), (True, 'application')):
            for taille in (32, 16):
                rgb, a = dessin(taille, cle)
                img = Image.fromarray(np.dstack([rgb, a]).round().astype(np.uint8), 'RGBA')
                for fond_nom, couleur in (('bleu', (0x42, 0x5D, 0x8A, 255)), ('gris', (0xCC, 0xCC, 0xCC, 255))):
                    fond = Image.new('RGBA', img.size, couleur); fond.alpha_composite(img)
                    fond.resize((taille * 8,) * 2, Image.NEAREST).save(
                        os.path.join(apercus, '%s_%d_%s.png' % (nom, taille, fond_nom)))
    import paquet_sit as p
    dossier = '%s %s' % (NOM, VERSION)
    lisez = os.path.join(RACINE, 'super-alias', 'doc', '%s - Lisez-moi.txt' % dossier)
    elements = [(b'APPL', CREATEUR, p.HAS_BUNDLE, NOM, rf, code),
                (b'TEXT', b'ttxt', 0, '%s - Lisez-moi.txt' % dossier, b'', p.texte_mac(lisez))]
    print('%s : %d octets' % (sortie, p.archive(sortie, dossier, elements)))
