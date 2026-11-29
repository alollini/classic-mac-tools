# Kit d'essais des icônes personnalisées (Iconizer) : fabrique des JPEG de
# 320 x 200 munis d'icônes 32 x 32 de toutes les sortes à comparer, et les
# range dans des archives StuffIt (« SIT! ») qui gardent fourches de
# ressources, types, créateurs et drapeaux Finder (dont « icône perso »).
#
#   python3 -I outils/kit_icones.py <dossier de sortie>
#
# Formats (Inside Macintosh, Icon Services, spécification icns) :
#   ICN#  32x32 1 bit : 128 octets d'image + 128 de masque (1 = noir / dedans)
#   ics#  16x16 1 bit : 32 + 32
#   icl8  32x32 8 bits, palette système (clut 8)   ics8  16x16 8 bits
#   icns  'icns' + longueur, puis des éléments (type, longueur, données) :
#         il32 / is32 : R, G, B en trois plans compressés chacun (RLE icns)
#         l8mk / s8mk : masque 8 bits (1024 / 256 octets, non compressé)
#   Icône perso : ressources d'ID -16455 + drapeau Finder « custom icon » (0x0400).
import os, struct, sys, io, random, time
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paquet_sit as sit

ID_PERSO = -16455
CUSTOM_ICON, INVISIBLE = 0x0400, 0x4000
PURGEABLE = 0x20

# ---------------------------------------------------------------- palette
def palette_systeme():
    """Palette 8 bits du Mac (clut 8) : cube 6x6x6 de blanc à presque noir,
    puis rampes de rouge, vert, bleu et gris (10 niveaux), puis noir."""
    p = []
    niv = [255, 204, 153, 102, 51, 0]
    for r in niv:
        for g in niv:
            for b in niv:
                p.append((r, g, b))
    p = p[:215]                                  # sans le noir du cube
    rampe = [238, 221, 187, 170, 136, 119, 85, 68, 34, 17]
    p += [(v, 0, 0) for v in rampe] + [(0, v, 0) for v in rampe] + [(0, 0, v) for v in rampe]
    p += [(v, v, v) for v in rampe] + [(0, 0, 0)]
    assert len(p) == 256
    return p

PAL = palette_systeme()

def vers_8bits(im, tramage):
    pal = Image.new("P", (1, 1))
    plat = [c for rgb in PAL for c in rgb]
    pal.putpalette(plat)
    q = im.convert("RGB").quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG if tramage else Image.Dither.NONE)
    return bytes(q.tobytes())

# ---------------------------------------------------------------- icônes
def rle_icns(plan):
    """Compression des plans il32/is32 : octet n < 0x80 -> n+1 octets tels
    quels ; n >= 0x80 -> l'octet suivant répété n-125 fois (3 à 130)."""
    out, i, n = bytearray(), 0, len(plan)
    while i < n:
        j = i
        while j < n and j - i < 130 and plan[j] == plan[i]:
            j += 1
        if j - i >= 3:
            out += bytes([0x80 + (j - i) - 3, plan[i]]); i = j; continue
        k = i                                     # littéraux jusqu'à une suite de 3
        while k < n and k - i < 128:
            if k + 2 < n and plan[k] == plan[k + 1] == plan[k + 2]:
                break
            k += 1
        out += bytes([k - i - 1]) + bytes(plan[i:k]); i = k
    return bytes(out)

def derle_icns(data, taille):
    out, i = bytearray(), 0
    while len(out) < taille:
        c = data[i]; i += 1
        if c < 0x80:
            out += data[i:i + c + 1]; i += c + 1
        else:
            out += bytes([data[i]]) * (c - 125); i += 1
    return bytes(out[:taille]), i

def il32(im):
    rgb = im.convert("RGB").tobytes()
    plans = [bytes(rgb[c::3]) for c in range(3)]
    data = b"".join(rle_icns(p) for p in plans)
    # contrôle : la décompression rend l'image exacte
    pos, n = 0, im.width * im.height
    for p in plans:
        dec, lu = derle_icns(data[pos:], n)
        assert dec == p
        pos += lu
    return data

def bits(im1):
    """Image '1' de PIL (0 = noir) -> octets Mac (1 = noir), 32 ou 16 de large."""
    w, h = im1.size
    px = im1.load()
    out = bytearray()
    for y in range(h):
        for x0 in range(0, w, 8):
            b = 0
            for x in range(8):
                b = (b << 1) | (1 if px[x0 + x, y] == 0 else 0)
            out.append(b)
    return bytes(out)

def masque_bits(alpha):
    """alpha (image 'L') -> bits : 1 si alpha > 0 (le clic y est pris)."""
    return bits(alpha.point(lambda a: 0 if a > 0 else 255).convert("1", dither=Image.Dither.NONE))

def icns(elements):
    corps = b"".join(t + struct.pack(">I", 8 + len(d)) + d for t, d in elements)
    return b"icns" + struct.pack(">I", 8 + len(corps)) + corps

# ---------------------------------------------------------------- ressources
def fourche(ressources):
    """ressources : liste de (type, id, données). Fourche de ressources Mac :
    en-tête 16 octets + 240 réservés, données, carte (types, références)."""
    if not ressources:
        return b""
    data = bytearray()
    refs = {}
    for t, i, d in ressources:
        refs.setdefault(t, []).append((i, len(data)))
        data += struct.pack(">I", len(d)) + d
    types = list(refs)
    liste_types = bytearray(struct.pack(">H", len(types) - 1))
    liste_refs = bytearray()
    off_refs = 2 + 8 * len(types)
    for t in types:
        liste_types += t + struct.pack(">HH", len(refs[t]) - 1, off_refs + len(liste_refs))
        for i, o in refs[t]:
            liste_refs += struct.pack(">hhI", i, -1, (PURGEABLE << 24) | o) + b"\0\0\0\0"
    carte = bytearray(28) + liste_types + liste_refs
    off_data, off_carte = 256, 256 + len(data)
    struct.pack_into(">HH", carte, 24, 28, len(carte))         # types, noms (aucun nom)
    tete = struct.pack(">IIII", off_data, off_carte, len(data), len(carte))
    carte[0:16] = tete
    return tete + bytes(240) + bytes(data) + bytes(carte)

def relire_fourche(f):
    """Contrôle indépendant : relit la carte et rend {(type, id): données}."""
    od, oc, ld, lc = struct.unpack(">IIII", f[:16])
    carte = f[oc:oc + lc]
    otl = struct.unpack(">H", carte[24:26])[0]
    nt = struct.unpack(">H", carte[otl:otl + 2])[0] + 1
    res = {}
    for k in range(nt):
        t = carte[otl + 2 + 8 * k: otl + 6 + 8 * k]
        n, orl = struct.unpack(">HH", carte[otl + 6 + 8 * k: otl + 10 + 8 * k])
        for j in range(n + 1):
            e = carte[otl + orl + 12 * j: otl + orl + 12 * j + 12]
            i, _, ao = struct.unpack(">hhI", e[:8])
            o = ao & 0xFFFFFF
            lg = struct.unpack(">I", f[od + o: od + o + 4])[0]
            res[(t, i)] = f[od + o + 4: od + o + 4 + lg]
    return res

# ---------------------------------------------------------------- images d'essai
def timbre(w, h, graine):
    rnd = random.Random(graine)
    im = Image.new("RGB", (w, h), (250, 248, 240))
    d = ImageDraw.Draw(im)
    for x in range(0, w, 8):                           # dentelure
        d.ellipse((x - 3, -3, x + 3, 3), fill=(255, 255, 255)); d.ellipse((x - 3, h - 4, x + 3, h + 2), fill=(255, 255, 255))
    for y in range(0, h, 8):
        d.ellipse((-3, y - 3, 3, y + 3), fill=(255, 255, 255)); d.ellipse((w - 4, y - 3, w + 2, y + 3), fill=(255, 255, 255))
    m = 14
    h1, h2 = rnd.randint(150, 230), rnd.randint(20, 90)
    for y in range(m, h - m):                         # ciel dégradé
        t = (y - m) / (h - 2 * m)
        d.line((m, y, w - m, y), fill=(int(20 + 40 * t), int(30 + h2 * t), int(h1 - 60 * t)))
    for _ in range(40):                               # étoiles
        x, y = rnd.randint(m, w - m), rnd.randint(m, h // 2)
        d.point((x, y), fill=(255, 255, 220))
    cx = rnd.randint(w // 3, 2 * w // 3)
    d.ellipse((w - m - 70, m + 10, w - m - 20, m + 60), fill=(230, 230, 210))   # lune
    d.polygon([(cx, m + 20), (cx - 10, h - m - 50), (cx + 10, h - m - 50)], fill=(235, 235, 240))  # fusée
    d.polygon([(cx - 10, h - m - 50), (cx - 22, h - m - 30), (cx - 10, h - m - 38)], fill=(200, 40, 40))
    d.polygon([(cx + 10, h - m - 50), (cx + 22, h - m - 30), (cx + 10, h - m - 38)], fill=(200, 40, 40))
    d.polygon([(cx - 7, h - m - 50), (cx + 7, h - m - 50), (cx, h - m - 20)], fill=(255, 170, 30))
    d.rectangle((m, h - m - 18, w - m, h - m), fill=(40, 60, 40))               # sol
    d.text((m + 6, m + 4), "RF  2,50", fill=(255, 255, 255))
    d.text((m + 6, h - m - 14), "ESPACE %d" % (1960 + graine % 60), fill=(255, 230, 120))
    return im

def pli(w, h, graine):
    rnd = random.Random(graine)
    im = Image.new("RGB", (w, h), (236, 228, 205))
    d = ImageDraw.Draw(im)
    t = timbre(70, 84, graine).resize((70, 84))
    im.paste(t, (w - 86, 12))
    for r in (26, 30):                                  # cachet rond
        d.ellipse((w - 150 - r, 40 - r, w - 150 + r, 40 + r), outline=(60, 60, 120))
    d.text((w - 172, 36), "KOUROU", fill=(60, 60, 120))
    for k in range(5):                                  # flamme ondulée
        d.line((w - 120, 30 + 6 * k, w - 20, 34 + 6 * k), fill=(60, 60, 120))
    for k in range(4):                                  # adresse
        d.line((60, 120 + 14 * k, 60 + rnd.randint(110, 190), 120 + 14 * k), fill=(30, 30, 30), width=2)
    d.text((14, 14), "Premier vol", fill=(120, 20, 20))
    return im

def photo(w, h, graine):
    rnd = random.Random(graine)
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    a, b = [rnd.randint(0, 255) for _ in range(3)], [rnd.randint(0, 255) for _ in range(3)]
    for y in range(h):
        t = y / h
        d.line((0, y, w, y), fill=tuple(int(a[c] * (1 - t) + b[c] * t) for c in range(3)))
    for _ in range(25):
        x, y, r = rnd.randint(0, w), rnd.randint(0, h), rnd.randint(5, 50)
        d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(rnd.randint(0, 255) for _ in range(3)))
    return im.filter(ImageFilter.GaussianBlur(1.2))

def jpeg(im, q=88):
    b = io.BytesIO()
    im.save(b, "JPEG", quality=q)
    return b.getvalue()

# ---------------------------------------------------------------- réduction
def reduire(im, cote, filtre="lanczos", nettete=None, marge=(255, 255, 255)):
    """Image entière dans un carré de cote x cote (pas de recadrage).
    Renvoie (image RGB du carré, masque 'L' : 255 sur l'image, 0 en marge)."""
    w, h = im.size
    s = min(cote / w, cote / h)
    tw, th = max(1, round(w * s)), max(1, round(h * s))
    f = {"lanczos": Image.Resampling.LANCZOS, "boite": Image.Resampling.BOX}[filtre]
    r = im.convert("RGB").resize((tw, th), f)
    if nettete:
        r = r.filter(ImageFilter.UnsharpMask(radius=nettete[0], percent=nettete[1], threshold=0))
    carre = Image.new("RGB", (cote, cote), marge)
    masque = Image.new("L", (cote, cote), 0)
    x, y = (cote - tw) // 2, (cote - th) // 2
    carre.paste(r, (x, y))
    masque.paste(255, (x, y, x + tw, y + th))
    return carre, masque

def marquer_8(im):
    """Petit « 8 » jaune sur fond noir, coin haut gauche : dit à l'oeil que
    le Finder affiche la version 8 bits (icl8 / ics8) et non la 32 bits."""
    im = im.copy()
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 4, 6), fill=(0, 0, 0))
    for x, y in [(1, 1), (2, 1), (3, 1), (1, 2), (3, 2), (1, 3), (2, 3), (3, 3), (1, 4), (3, 4), (1, 5), (2, 5), (3, 5)]:
        d.point((x, y), fill=(255, 255, 0))
    return im

# ---------------------------------------------------------------- familles d'icônes
def famille(src, sortes, masque="plein", filtre="lanczos", nettete=(0.6, 60), tramage=True):
    """Construit les ressources d'une icône perso.
    sortes : ensemble parmi
      icns_il32   (il32 + l8mk dans icns)       icns_ICN   (ICN# dans icns)
      icns_petit  (is32 + s8mk dans icns)       icns_8     (icl8 [+ ics8] dans icns)
      ICN#, icl8, ics#, ics8                    (ressources séparées)
    masque : plein | detoure | transparent20 | marges_invisibles"""
    grand, m32 = reduire(src, 32, filtre, nettete)
    petit, m16 = reduire(src, 16, filtre, None)
    def masque8(m):
        if masque == "plein": return Image.new("L", m.size, 255)
        if masque == "detoure": return m
        if masque == "transparent20": return Image.new("L", m.size, 51)
        if masque == "marges_invisibles": return m.point(lambda a: 255 if a else 2)
    def masque1(m):
        if masque == "detoure": return masque_bits(m)
        return masque_bits(Image.new("L", m.size, 255))          # clic partout
    n_b = lambda im: bits(im.convert("L").convert("1"))           # 1 bit tramé
    l8, s8 = masque8(m32), masque8(m16)
    icn = n_b(grand) + masque1(m32)
    ics = n_b(petit) + masque1(m16)
    g8, p8 = vers_8bits(marquer_8(grand), tramage), vers_8bits(petit, tramage)
    elems, res = [], []
    if "icns_ICN" in sortes: elems.append((b"ICN#", icn))
    if "icns_8" in sortes: elems.append((b"icl8", g8))
    if "icns_il32" in sortes: elems += [(b"il32", il32(grand)), (b"l8mk", l8.tobytes())]
    if "icns_petit" in sortes:
        elems += [(b"ics#", ics), (b"is32", il32(petit)), (b"s8mk", s8.tobytes())]
        if "icns_8" in sortes: elems.append((b"ics8", p8))
    if elems: res.append((b"icns", ID_PERSO, icns(elems)))
    if "ICN#" in sortes: res.append((b"ICN#", ID_PERSO, icn))
    if "icl8" in sortes: res.append((b"icl8", ID_PERSO, g8))
    if "ics#" in sortes: res.append((b"ics#", ID_PERSO, ics))
    if "ics8" in sortes: res.append((b"ics8", ID_PERSO, p8))
    return res, grand, l8

# Aperçu : ce que le Finder devrait montrer (décodé depuis les ressources)
def apercu(res):
    r = {t: d for t, i, d in res}
    if b"icns" in r:
        d, pos, el = r[b"icns"], 8, {}
        while pos < len(d):
            t, lg = d[pos:pos + 4], struct.unpack(">I", d[pos + 4:pos + 8])[0]
            el[t] = d[pos + 8:pos + lg]; pos += lg
        if b"il32" in el:
            data, planes, p = el[b"il32"], [], 0
            for _ in range(3):
                dec, lu = derle_icns(data[p:], 1024); planes.append(dec); p += lu
            im = Image.merge("RGB", [Image.frombytes("L", (32, 32), pl) for pl in planes])
            a = Image.frombytes("L", (32, 32), el[b"l8mk"])
            fond = Image.new("RGB", (32, 32), (204, 204, 204))
            return Image.composite(im, fond, a), "32 bits"
        if b"icl8" in el: r[b"icl8"] = el[b"icl8"]
    if b"icl8" in r:
        im = Image.new("RGB", (32, 32))
        im.putdata([PAL[i] for i in r[b"icl8"]])
        return im, "8 bits"
    return Image.new("RGB", (32, 32), (204, 204, 204)), "aucune"

# ---------------------------------------------------------------- fichiers du kit
def fichier(nom, data, res, drapeaux=0):
    return ("f", nom, b"JPEG", b"8BIM", (CUSTOM_ICON if res else 0) | drapeaux, fourche(res), data)

def ecrire_sit(sortie, racine):
    """racine = ("d", nom, [éléments]) ; éléments : ("f", ...) ou ("d", ...)"""
    date = int(time.time()) + 2082844800
    def bloc(e):
        if e[0] == "d":
            return sit.dossier(e[1], b"".join(bloc(x) for x in e[2]), date)
        _, nom, typ, cre, drap, rsrc, data = e
        return sit.entete(nom, 0, 0, typ, cre, drap, rsrc, data, date) + rsrc + data
    corps = bloc(racine)
    tout = b"SIT!" + struct.pack(">HI", 1, 22 + len(corps)) + b"rLau" + bytes([1]) + bytes(7) + corps
    sit.verifier_sauts(tout)
    open(sortie, "wb").write(tout)
    return len(tout)

def texte(nom, chemin_utf8):
    return ("f", nom, b"TEXT", b"ttxt", 0, b"", sit.texte_mac(chemin_utf8))

def principal(sortie, lisez_moi=None):
    os.makedirs(sortie, exist_ok=True)
    t1, t2, ph, tv = timbre(320, 200, 7), pli(320, 200, 11), photo(320, 200, 3), timbre(200, 320, 21)
    tailles, planche = [], []

    def ajoute(liste, nom, src, sortes, **k):
        res, _, _ = famille(src, sortes, **k)
        f = fourche(res)
        assert relire_fourche(f) == {(t, i): d for t, i, d in res}
        liste.append(fichier(nom, jpeg(src), res))
        tailles.append((nom, len(f), {t.decode(): len(d) for t, i, d in res}))
        planche.append((nom, apercu(res)))

    A = []
    A.append(fichier("A0 sans icone.jpg", jpeg(t1), []))
    ajoute(A, "A1 icns seule.jpg", t1, {"icns_il32"})
    ajoute(A, "A2 icns complete.jpg", t1, {"icns_ICN", "icns_il32"})
    ajoute(A, "A3 icns + ICN# a part.jpg", t1, {"icns_il32", "ICN#"})
    ajoute(A, "A4 icl8 + ICN# seuls.jpg", t1, {"icl8", "ICN#"})
    ajoute(A, "A5 jeu complet.jpg", t1, {"icns_ICN", "icns_8", "icns_il32", "icns_petit", "ICN#", "icl8", "ics#", "ics8"})
    ajoute(A, "A6 icns + petites.jpg", t1, {"icns_ICN", "icns_il32", "icns_petit"})
    B = []
    for nom, m in [("B1 masque plein.jpg", "plein"), ("B2 masque détouré.jpg", "detoure"),
                   ("B3 masque à 20 %.jpg", "transparent20"), ("B4 marges invisibles.jpg", "marges_invisibles")]:
        ajoute(B, nom, t2, {"icns_ICN", "icns_il32", "icns_petit"}, masque=m)
    ajoute(B, "B5 vertical, plein.jpg", tv, {"icns_ICN", "icns_il32", "icns_petit"}, masque="plein")
    ajoute(B, "B6 vertical, invisibles.jpg", tv, {"icns_ICN", "icns_il32", "icns_petit"}, masque="marges_invisibles")
    C = []
    for src, s in [(t1, "timbre"), (ph, "photo")]:
        ajoute(C, "C1 %s boîte 32b.jpg" % s, src, {"icns_ICN", "icns_il32"}, filtre="boite", nettete=None)
        ajoute(C, "C2 %s lanczos 32b.jpg" % s, src, {"icns_ICN", "icns_il32"}, nettete=None)
        ajoute(C, "C3 %s léger 32b.jpg" % s, src, {"icns_ICN", "icns_il32"}, nettete=(0.6, 60))
        ajoute(C, "C4 %s fort 32b.jpg" % s, src, {"icns_ICN", "icns_il32"}, nettete=(0.8, 120))
        ajoute(C, "C5 %s léger 8b tramé.jpg" % s, src, {"icl8", "ICN#"}, nettete=(0.6, 60), tramage=True)
        ajoute(C, "C6 %s léger 8b net.jpg" % s, src, {"icl8", "ICN#"}, nettete=(0.6, 60), tramage=False)
    E = []
    for k, nom in enumerate(["E1 à copier.jpg", "E2 à renommer.jpg", "E3 à archiver.jpg",
                             "E4 vers SheepShaver.jpg", "E5 aller-retour.jpg"]):
        ajoute(E, nom, pli(320, 200, 40 + k), {"icns_ICN", "icns_il32", "icns_petit"})
    for x in A + B + C + E: assert len(x[1].encode("mac_roman")) <= 31, x[1]
    kit = ("d", "Iconizer kit d'essais", [("d", "A contenu minimal", A), ("d", "B masque et clic", B),
                                          ("d", "C nettete 32 et 8 bits", C), ("d", "E robustesse", E)]
           + ([texte("Lisez-moi du kit.txt", lisez_moi)] if lisez_moi else []))
    n1 = ecrire_sit(os.path.join(sortie, "Iconizer kit d'essais.sit"), kit)

    # D : vitesse sous Tiger, 200 JPEG de 640 x 400 sans icône, les mêmes avec
    sans, avec = [], []
    for k in range(200):
        src = [timbre, pli, photo][k % 3](640, 400, 1000 + k)
        data = jpeg(src, 85)
        nom = "%s %03d.jpg" % (["timbre", "pli", "photo"][k % 3], k + 1)
        sans.append(fichier(nom, data, []))
        res, _, _ = famille(src, {"icns_ICN", "icns_il32", "icns_petit"})
        avec.append(fichier(nom, data, res))
    vit = ("d", "Iconizer kit vitesse", [("d", "D1 sans icones", sans), ("d", "D2 avec icones", avec)])
    n2 = ecrire_sit(os.path.join(sortie, "Iconizer kit vitesse.sit"), vit)

    # planche d'aperçus (x4) et tailles
    larg = 4
    lignes = (len(planche) + larg - 1) // larg
    pl = Image.new("RGB", (larg * 300, lignes * 160 + 10), (238, 238, 238))
    d = ImageDraw.Draw(pl)
    for k, (nom, (im, genre)) in enumerate(planche):
        x, y = (k % larg) * 300 + 10, (k // larg) * 160 + 10
        pl.paste(im.resize((128, 128), Image.Resampling.NEAREST), (x, y))
        import unicodedata
        lisible = unicodedata.normalize("NFKD", nom.replace(".jpg", "")).encode("ascii", "ignore").decode()
        d.text((x + 136, y + 4), lisible, fill=(0, 0, 0))
        d.text((x + 136, y + 20), genre, fill=(90, 90, 90))
    pl.save(os.path.join(sortie, "apercu-icones-du-kit.png"))
    with open(os.path.join(sortie, "tailles-fourches.txt"), "w", encoding="utf-8") as f:
        for nom, n, det in tailles:
            f.write("%-32s %5d octets  %s\n" % (nom, n, " ".join("%s=%d" % kv for kv in det.items())))
    return n1, n2

if __name__ == "__main__":
    print(principal(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None))
