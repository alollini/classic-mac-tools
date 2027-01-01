#!/usr/bin/env python3
# icones_plateforme.py : dire d'un coup d'oeil pour quel Mac est faite une chose (Alex, 29 déc. 2026).
#   - les dossiers du .sit : M68K (bleu), PPC (rouge), UNIX (vert), ou neutre ; outils/faire_installeur.py les pose ;
#   - les deux GaiaBench : un losange d'application, avec M68K ou PPC ; gaiabench/construire.sh les pose.
# Dessins et lettres à nous, point par point : les logos de Motorola et de PowerPC sont des marques, ils ne sont pas ici.
# Famille classique (ICN#, icl4, icl8, ics#, ics4, ics8), numéro -16455, celui des icônes personnalisées : lue de Mac OS 7 à
# 9.2.2 et par Tiger. Pourquoi une icône personnalisée et pas un BNDL pour GaiaBench : les deux ont le même créateur, 'GVsn', et
# le Finder n'en montrerait qu'une pour les deux ; celle-ci suit le fichier, sans refaire le bureau.
#   python3 -I outils/icones_plateforme.py --apercus <image.png>
#   python3 -I outils/icones_plateforme.py --app M68K|PPC <entrée.bin> <sortie.bin>          (MacBinary)
#   python3 -I outils/icones_plateforme.py --dossier M68K|PPC|UNIX|neutre <icone.rsrc> <icone.png>   (pour un dossier, hors du Mac) :
#     la fourche de ressources du fichier « Icon » + retour (type icon, créateur MACS, invisible 0x4000), à poser dans le dossier, qui
#     prend le drapeau 0x0400 ; et la même en image, 32 points, fond transparent. (Fusion-2005, 30 déc. : « Applications Linux ».)
#   python3 -I outils/icones_plateforme.py --partage "Applications Unix" UNIX <sortie.tar.gz> : pour un dossier partagé (ShapeShiftShaver, Basilisk II,
#     Ptolemy-Ports), tout fait : « tar -xzf sortie.tar.gz -C DOSSIER_PARTAGÉ » crée le dossier, ou pose l'icône sur celui qui y est.
import os, struct, sys
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici)
import numpy as np
import icones_base as ib
PERSO, INVISIBLE, NUMERO = 0x0400, 0x4000, -16455        # drapeaux du Finder ; le numéro de l'icône personnalisée

GRANDES = {                                              # 9 points de haut, traits de 2
 'M': '##...## ###.### ####### ####### ##.#.## ##...## ##...## ##...## ##...##', '6': '.####. ##..## ##.... ##.... #####. ##..## ##..## ##..## .####.',
 '8': '.####. ##..## ##..## ##..## .####. ##..## ##..## ##..## .####.', 'K': '##..## ##..## ##.##. ####.. ###... ####.. ##.##. ##..## ##..##',
 'P': '#####. ##..## ##..## ##..## #####. ##.... ##.... ##.... ##....', 'C': '.####. ##..## ##.... ##.... ##.... ##.... ##.... ##..## .####.',
 'U': '##..## ##..## ##..## ##..## ##..## ##..## ##..## ##..## .####.', 'N': '##...## ###..## ####.## ####### ##.#### ##..### ##...## ##...## ##...##',
 'I': '## ## ## ## ## ## ## ## ##', 'X': '##..## ##..## ##..## .####. ..##.. .####. ##..## ##..## ##..##'}
MOYENNES = {l: ' '.join(g.split()[i] for i in ((0, 1, 2, 3, 4, 7, 8) if l == 'C' else (0, 1, 2, 4, 5, 6, 8))) for l, g in GRANDES.items()}      # 7 points
PETITES = {'6': '### #.. ### #.# ###', '8': '### #.# ### #.# ###', 'K': '#.# #.# ##. #.# #.#', 'P': '### #.# ### #.. #..', 'C': '### #.. #.. #.. ###',
           'U': '#.# #.# #.# #.# ###', 'N': '#..# ##.# #.## #..# #..#', 'I': '# # # # #', 'X': '#.# #.# .#. #.# #.#'}
FOND = {'M68K': (0x00, 0x33, 0x99), 'PPC': (0xCC, 0x00, 0x00), 'UNIX': (0x00, 0x66, 0x33)}
NOIR, BLANC, CLAIR, GRIS, OMBRE = (0x22,) * 3, (0xFF,) * 3, (0xEE,) * 3, (0xDD,) * 3, (0xAA,) * 3

class Dessin:
    def __init__(s, t): s.t, s.rgb, s.plein = t, np.zeros((t, t, 3)), np.zeros((t, t), bool)
    def rect(s, x0, y0, x1, y1, c): s.rgb[y0:y1 + 1, x0:x1 + 1] = c; s.plein[y0:y1 + 1, x0:x1 + 1] = True
    def cadre(s, x0, y0, x1, y1, bord, fond): s.rect(x0, y0, x1, y1, bord); s.rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, fond)
    def vider(s, x, y): s.plein[y, x] = False; s.rgb[y, x] = 0
    def mot(s, mot, y, lettres, ecart, c):
        g = [lettres[l].split() for l in mot]; x = (s.t - sum(len(l[0]) for l in g) - ecart * (len(g) - 1) + 1) // 2
        for l in g:
            for j, ligne in enumerate(l):
                for i, p in enumerate(ligne):
                    if p == '#': s.rect(x + i, y + j, x + i, y + j, c)
            x += len(l[0]) + ecart
    def plaque(s, nom, y, h):                            # le mot, en blanc sur sa couleur : deux signes plutôt qu'un
        if not nom: return
        s.cadre(0, y, s.t - 1, y + h - 1, NOIR, FOND[nom])
        if s.t == 32: s.mot(nom, y + (h - (9 if h > 12 else 7)) // 2, GRANDES if h > 12 else MOYENNES, 1 if nom == 'M68K' else 2, BLANC)
        else: s.mot(nom.replace('M', ''), y + (h - 5) // 2, PETITES, 1, BLANC)

def dossier(t, nom):
    d = Dessin(t)
    if t == 32:
        d.cadre(2, 4, 13, 9, NOIR, CLAIR); d.vider(2, 4); d.vider(13, 4)                    # l'onglet
        d.cadre(1, 7, 30, 29, NOIR, GRIS); d.vider(30, 7); d.rect(3, 7, 12, 7, CLAIR)       # le devant ; l'onglet s'y fond
        d.rect(2, 8, 29, 8, BLANC); d.rect(2, 8, 2, 28, BLANC); d.rect(3, 28, 29, 28, OMBRE); d.rect(29, 9, 29, 28, OMBRE)
    else:
        d.cadre(1, 1, 7, 5, NOIR, CLAIR); d.vider(1, 1); d.vider(7, 1)
        d.cadre(0, 3, 15, 14, NOIR, GRIS); d.vider(15, 3); d.rect(2, 3, 6, 3, CLAIR); d.rect(1, 4, 14, 4, BLANC); d.rect(1, 13, 14, 13, OMBRE)
    d.plaque(nom, *((13, 15) if t == 32 else (6, 9))); return d

def application(t, nom):                                 # un losange, comme toutes les applications du Mac ; rien dedans que notre mot
    d = Dessin(t); m = t // 2 - 1
    for y in range(t - 1):
        k = m - abs(y - m); d.rect(m - k, y, m + k, y, BLANC if y < m else CLAIR)
        for x in {m - k, m + k}: d.rect(x, y, x, y, NOIR)
        if k > 1: d.rect(m + k - 1, y, m + k - 1, y, OMBRE)
    d.plaque(nom, *((17, 10) if t == 32 else (8, 7))); return d      # un bandeau : le losange garde ses quatre pointes

def famille(forme, nom):
    r = []
    for t, mono, q4, q8 in ((32, b'ICN#', b'icl4', b'icl8'), (16, b'ics#', b'ics4', b'ics8')):
        d = forme(t, nom); noir = d.plein & (d.rgb.mean(axis=2) < 0x90)                     # en noir et blanc : traits et plaque noirs, mot blanc
        rgb = np.where(d.plein[..., None], d.rgb, 255.0)
        r += [(mono, np.packbits(noir).tobytes() + np.packbits(d.plein).tobytes())]
        i4 = np.where(d.plein, ib.plus_proche(rgb, ib.PAL4), 0).astype(np.uint8); r += [(q4, (i4[:, ::2] << 4 | i4[:, 1::2]).tobytes())]
        r += [(q8, np.where(d.plein, ib.plus_proche(rgb, ib.PAL8), 0).astype(np.uint8).tobytes())]
    return [(t, NUMERO, None, 0, x) for t, x in r]

def fichier_icone(nom, date):
    """Le fichier invisible « Icon » + retour qui porte l'icône d'un dossier ; le dossier, lui, a le drapeau PERSO"""
    import porte68k
    return (b'icon', b'MACS', INVISIBLE, 'Icon\r', porte68k.ecrire(famille(dossier, nom)), b'', date, date)

def icns(forme, nom):
    """la même famille en un seul 'icns', avec 16 millions de couleurs et sa transparence : ce que Mac OS X lit d'abord"""
    r = [(t, x) for t, _, _, _, x in famille(forme, nom)]
    for t, c, m in ((32, b'il32', b'l8mk'), (16, b'is32', b's8mk')):
        d = forme(t, nom); o = b''
        for k in range(3):                               # chaque couleur à part, par suites d'octets quelconques (128 au plus)
            v = d.rgb[:, :, k].astype(np.uint8).tobytes(); o += b''.join(bytes([len(v[i:i + 128]) - 1]) + v[i:i + 128] for i in range(0, len(v), 128))
        r += [(c, o), (m, (d.plein * 255).astype(np.uint8).tobytes())]
    b = b''.join(t + struct.pack('>I', len(x) + 8) + x for t, x in r); return b'icns' + struct.pack('>I', len(b) + 8) + b

def appledouble(tc, drapeaux, fourche):
    fi = tc.ljust(8, b'\0') + struct.pack('>H', drapeaux) + bytes(22)
    return struct.pack('>II16xH', 0x51607, 0x20000, 2) + struct.pack('>6I', 9, 50, 32, 2, 82, len(fourche)) + fi + fourche

def partage(dossier_, plaque, sortie):
    """les compagnons « ._ » que lisent les trois émulateurs ; « Icon » + retour s'écrit chez l'hôte « Icon » + U+F00D (extfs_ad_core.h de SSS)"""
    import gzip, io, porte68k, tarfile
    fourche = porte68k.ecrire(famille(dossier, plaque) + [(b'icns', NUMERO, None, 0, icns(dossier, plaque))]); t = io.BytesIO(); ic = 'Icon\uf00d'
    with tarfile.open(fileobj=t, mode='w', format=tarfile.PAX_FORMAT) as a:
        for nom, d, mode in (('._' + dossier_, appledouble(b'', PERSO, b''), 0o644), (dossier_, None, 0o755), (dossier_ + '/' + ic, b'', 0o644), (dossier_ + '/._' + ic, appledouble(b'iconMACS', INVISIBLE, fourche), 0o644)):
            i = tarfile.TarInfo(nom); i.mode, i.mtime, i.size, i.type = mode, 1798800000, len(d or b''), tarfile.REGTYPE if d is not None else tarfile.DIRTYPE; a.addfile(i, io.BytesIO(d or b''))
    open(sortie, 'wb').write(gzip.compress(t.getvalue(), 9, mtime=0))

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[0] == '--app':
        import paquet_sit as sit, porte68k
        res = [r for r in porte68k.lire(sit.lire_macbinary(a[2])[1]) if r[1] != NUMERO]
        open(a[3], 'wb').write(porte68k.macbinary(a[2], porte68k.ecrire(res + famille(application, a[1])))); sys.exit()
    if a[0] == '--partage': partage(a[1], a[2], a[3]); sys.exit()
    from PIL import Image
    if a[0] == '--dossier':
        nom = None if a[1] == 'neutre' else a[1]; d = dossier(32, nom); open(a[2], 'wb').write(fichier_icone(nom, 0)[4])
        Image.fromarray(np.dstack([d.rgb, d.plein * 255.0]).astype(np.uint8), 'RGBA').save(a[3]); sys.exit()
    im = Image.new('RGB', (6 * 280, 3 * 280), (0x99, 0x99, 0xCC))
    for c, (f, n) in enumerate(((dossier, 'M68K'), (dossier, 'PPC'), (dossier, 'UNIX'), (dossier, None), (application, 'M68K'), (application, 'PPC'))):
        r = {t: x for t, _, _, _, x in famille(f, n)}
        for l, (t, k) in enumerate(((b'icl8', 32), (b'icl4', 32), (b'ICN#', 32))):
            for t2, k2, x0, z in ((t, 32, 4, 6), (t.replace(b'icl', b'ics').replace(b'ICN', b'ics'), 16, 200, 4)):
                x = r[t2]; m = np.unpackbits(np.frombuffer(r[b'ICN#' if k2 == 32 else b'ics#'][k2 * k2 // 8:], np.uint8)).reshape(k2, k2)
                if t2[3:] == b'8': v = ib.PAL8[np.frombuffer(x, np.uint8).reshape(k2, k2)]
                elif t2[3:] == b'4': q = np.frombuffer(x, np.uint8).reshape(k2, k2 // 2); v = ib.PAL4[np.stack([q >> 4, q & 15], 2).reshape(k2, k2)]
                else: v = (1 - np.unpackbits(np.frombuffer(x[:k2 * k2 // 8], np.uint8)).reshape(k2, k2)[..., None].repeat(3, 2)) * 255.0
                i = Image.fromarray(np.dstack([v, m * 255.0]).astype(np.uint8), 'RGBA').resize((k2 * z, k2 * z), Image.NEAREST); im.paste(i, (c * 280 + x0, l * 280 + 30), i)
    im.save(a[1])
