# Icônes de Plume : une plume d'oie sur une bulle de dialogue (application) et
# une page cornée avec la plume (conversation). Dessin vectoriel suréchantillonné,
# puis :
#   ICN#/ics#   noir et blanc + masque
#   icl4/ics4   16 couleurs (palette système Mac)
#   icl8/ics8   256 couleurs (palette système Mac)
#   icns        32 bits + couche alpha 8 bits (Mac OS 8.5 et plus, Tiger) :
#               is32/s8mk 16, il32/l8mk 32, ih32/h8mk 48, it32/t8mk 128
#   python3 -I tools/gen_icones.py res/icone.r apercus/
import math, os, struct, sys
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

SS = 8  # suréchantillonnage

# --- palettes système Mac -------------------------------------------------
def palette8():
    p = []
    for i in range(215):
        r, g, b = 5 - i // 36, 5 - (i // 6) % 6, 5 - i % 6
        p.append((r * 0x33, g * 0x33, b * 0x33))
    for v in (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11):
        p.append((v, 0, 0))
    for v in (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11):
        p.append((0, v, 0))
    for v in (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11):
        p.append((0, 0, v))
    for v in (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11):
        p.append((v, v, v))
    p.append((0, 0, 0))
    assert len(p) == 256
    return np.array(p, dtype=float)

PAL4 = np.array([(0xFF, 0xFF, 0xFF), (0xFC, 0xF3, 0x05), (0xFF, 0x64, 0x02), (0xDD, 0x08, 0x06),
                 (0xF2, 0x08, 0x84), (0x46, 0x00, 0xA5), (0x00, 0x00, 0xD4), (0x02, 0xAB, 0xEA),
                 (0x1F, 0xB7, 0x14), (0x00, 0x64, 0x11), (0x56, 0x2C, 0x05), (0x90, 0x71, 0x3A),
                 (0xC0, 0xC0, 0xC0), (0x80, 0x80, 0x80), (0x40, 0x40, 0x40), (0x00, 0x00, 0x00)], dtype=float)
PAL8 = palette8()

def plus_proche(rgb, pal):
    # distance « redmean » : plus fidèle à l'oeil que l'euclidienne
    r = (rgb[..., None, 0] + pal[None, None, :, 0]) / 2
    d = rgb[..., None, :] - pal[None, None, :, :]
    dist = (2 + r / 256) * d[..., 0] ** 2 + 4 * d[..., 1] ** 2 + (2 + (255 - r) / 256) * d[..., 2] ** 2
    return np.argmin(dist, axis=-1)

# --- dessin ---------------------------------------------------------------
class Toile:
    """Calques composés en RGBA flottant, prémultiplié, à haute résolution."""
    def __init__(self, taille, unites):
        self.T = taille
        self.N = taille * SS
        self.u = self.N / unites            # pixels (haute résolution) par unité de dessin
        self.c = np.zeros((self.N, self.N, 4))

    def pt(self, x, y):
        return (x * self.u, y * self.u)

    def masque(self, dessin):
        m = Image.new("L", (self.N, self.N), 0)
        dessin(ImageDraw.Draw(m), self)
        return m

    def contour(self, m, largeur_px):
        r = int(round(largeur_px * SS))
        if r <= 0: return m
        grand = Image.new("L", (self.N + 2 * r, self.N + 2 * r), 0)    # bord vide : le contour
        grand.paste(m, (r, r))                                           # existe aussi au bord
        ero = grand.filter(ImageFilter.MinFilter(2 * r + 1)).crop((r, r, r + self.N, r + self.N))
        a = np.asarray(m, dtype=float) - np.asarray(ero, dtype=float)
        return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

    def peindre(self, m, couleur):
        a = np.asarray(m, dtype=float)[..., None] / 255.0
        if callable(couleur):
            col = couleur(self)
        else:
            col = np.broadcast_to(np.array(couleur, dtype=float) / 255.0, (self.N, self.N, 3))
        src = np.concatenate([col * a, a], axis=-1)
        self.c = src + self.c * (1 - a)

    def reduire(self):
        h = self.c.reshape(self.T, SS, self.T, SS, 4).mean(axis=(1, 3))
        alpha = h[..., 3]
        rgb = np.where(alpha[..., None] > 0, h[..., :3] / np.maximum(alpha[..., None], 1e-6), 0)
        return np.clip(rgb * 255, 0, 255), np.clip(alpha * 255, 0, 255)

def degrade_vertical(haut, bas, y0, y1):
    def f(t):
        y = (np.arange(t.N) / t.u)[:, None, None]
        k = np.clip((y - y0) / (y1 - y0), 0, 1)
        col = np.array(haut) * (1 - k) + np.array(bas) * k
        return np.broadcast_to(col / 255.0, (t.N, t.N, 3))
    return f

# Plume d'oie entre A (pointe des barbes, en haut) et B (bec)
def plume(t, A, B, larg, ep, details=True, barbes=False, teintes=((0x77, 0xAA, 0xFF), (0x22, 0x44, 0xAA), (0xAA, 0xCC, 0xFF)),
          bout=(0x33, 0x33, 0x33), tuyau_l=None):
    ax, ay = A; bx, by = B
    L = math.hypot(bx - ax, by - ay)
    dx, dy = (bx - ax) / L, (by - ay) / L
    nx, ny = dy, -dx                       # normale : côté haut-gauche quand A est en haut à droite
    if nx + ny > 0: nx, ny = -nx, -ny
    P = lambda s, o: (ax + dx * s * L + nx * o, ay + dy * s * L + ny * o)
    tv, tb = 0.68, 0.86                    # fin des barbes, début du bec
    gauche, droite = [], []
    for i in range(41):
        s = i / 40
        prof = math.sin(math.pi * min(1, s ** 0.75)) ** 0.7
        wl, wr = larg * 1.0 * prof, larg * 0.62 * prof
        if details and abs(s - 0.70) < 0.035: wl *= 0.55          # entailles
        if details and abs(s - 0.52) < 0.03: wr *= 0.45
        gauche.append(P(s * tv, wl)); droite.append(P(s * tv, -wr))
    poly = gauche + droite[::-1]

    def pts(liste): return [t.pt(x, y) for x, y in liste]
    m = t.masque(lambda d, t: d.polygon(pts(poly), fill=255))
    def degrade(t):                        # clair en haut à gauche, foncé en bas à droite
        X = (np.arange(t.N) / t.u)[None, :]
        Y = (np.arange(t.N) / t.u)[:, None]
        o = (X - ax) * nx + (Y - ay) * ny
        k = np.clip(0.5 + o / (2 * larg), 0, 1)[..., None]
        clair, fonce = np.array(teintes[0]), np.array(teintes[1])
        return (fonce * (1 - k) + clair * k) / 255.0
    t.peindre(m, degrade)
    if barbes:                             # quelques barbes plus claires (grandes tailles)
        for s in (0.18, 0.32, 0.46):
            l = t.masque(lambda d, t, s=s: d.line(pts([P(s * tv, 0.2), P((s - 0.09) * tv, larg * 0.85)]),
                                                  fill=255, width=max(1, int(t.u * 0.45))))
            t.peindre(ImageChops.multiply(l, m), teintes[2])      # jamais hors de la plume
    t.peindre(t.contour(m, ep), (0, 0, 0))
    # tuyau : clair dans les barbes, ivoire et cerné au-delà
    r = t.masque(lambda d, t: d.line(pts([P(0.04, 0), P(tv, 0)]), fill=255, width=max(1, int(t.u * 0.55))))
    t.peindre(r, (0xFF, 0xFF, 0xEE))
    w = tuyau_l or (0.85 if details else 0.9)      # bout : couleur du bec, claire sur un fond noir
    tuyau = [P(tv - 0.02, w), P(tb, w * 0.9), P(tb, -w * 0.9), P(tv - 0.02, -w)]
    mt = t.masque(lambda d, t: d.polygon(pts(tuyau), fill=255))
    t.peindre(mt, (0xFF, 0xEE, 0xBB))
    t.peindre(t.contour(mt, ep), (0, 0, 0))
    bec = [P(tb, w * 0.9), P(1.0, 0), P(tb, -w * 0.9)]
    mb = t.masque(lambda d, t: d.polygon(pts(bec), fill=255))
    t.peindre(mb, bout)
    t.peindre(t.contour(mb, ep), (0, 0, 0))

def bulle(t, x0, y0, x1, y1, rayon, queue, ep, lignes):
    def dessin(d, t):
        d.rounded_rectangle([t.pt(x0, y0), t.pt(x1, y1)], radius=rayon * t.u, fill=255)
        d.polygon([t.pt(*p) for p in queue], fill=255)
    m = t.masque(dessin)
    t.peindre(m, degrade_vertical((0xFF, 0xFF, 0xFF), (0xDD, 0xDD, 0xEE), y0, y1))
    t.peindre(t.contour(m, ep), (0, 0, 0))
    for (lx0, ly, lx1, h) in lignes:
        ml = t.masque(lambda d, t, a=(lx0, ly, lx1, h): d.rectangle([t.pt(a[0], a[1]), t.pt(a[2], a[1] + a[3])], fill=255))
        t.peindre(ml, (0x66, 0x66, 0x99))

def page(t, x0, y0, x1, y1, coin, ep, lignes):
    forme = [(x0, y0), (x1 - coin, y0), (x1, y0 + coin), (x1, y1), (x0, y1)]
    m = t.masque(lambda d, t: d.polygon([t.pt(*p) for p in forme], fill=255))
    t.peindre(m, degrade_vertical((0xFF, 0xFF, 0xFF), (0xEE, 0xEE, 0xEE), y0, y1))
    t.peindre(t.contour(m, ep), (0, 0, 0))
    pli = [(x1 - coin, y0), (x1 - coin, y0 + coin), (x1, y0 + coin)]
    mp = t.masque(lambda d, t: d.polygon([t.pt(*p) for p in pli], fill=255))
    t.peindre(mp, (0xDD, 0xDD, 0xDD))
    t.peindre(t.contour(mp, ep), (0, 0, 0))
    for (lx0, ly, lx1, h, c) in lignes:
        ml = t.masque(lambda d, t, a=(lx0, ly, lx1, h): d.rectangle([t.pt(a[0], a[1]), t.pt(a[2], a[1] + a[3])], fill=255))
        t.peindre(ml, c)

def dessiner(genre, taille):
    """Dessin dans un repère de 32 unités (16 pour les petites icônes)."""
    petit = taille <= 16
    U = 16 if petit else 32
    t = Toile(taille, U)
    ep = 1.0 if taille <= 48 else 1.5 * taille / 128 * 1.4   # contour en pixels de l'icône finale
    ep_u = ep / (taille / U)                                   # épaisseur en unités de dessin
    if genre == "appli":
        if petit:
            bulle(t, 0, 3, 13, 13, 3, [(2, 12), (6, 12), (0.6, 16)], ep, [])
            plume(t, (15.2, 0.9), (5.5, 10.5), 3.8, ep, details=False)
        else:
            bulle(t, 1, 6, 25, 24, 5, [(5, 23), (11, 23), (2, 31)], ep,
                  [(5, 10, 17, 2), (5, 14, 15, 2), (5, 18, 10, 2)])
            plume(t, (31.2, 0.8), (11.0, 20.0), 6.2, ep, barbes=taille > 32)
    else:
        if petit:
            page(t, 1, 0, 13, 16, 4, ep, [(3, 4, 7, 1, (0x33, 0x33, 0x66)), (3, 7, 10, 1, (0x66, 0x66, 0x99)),
                                         (3, 10, 8, 1, (0x66, 0x66, 0x99))])
            plume(t, (15.6, 5.0), (8.5, 13.0), 2.8, ep, details=False)
        else:
            page(t, 4, 1, 28, 31, 7, ep,
                 [(8, 7, 16, 2, (0x33, 0x33, 0x66)), (8, 11, 22, 1, (0x66, 0x66, 0x99)),
                  (8, 14, 19, 1, (0x66, 0x66, 0x99)), (8, 17, 21, 1, (0x66, 0x66, 0x99)),
                  (8, 20, 14, 1, (0x66, 0x66, 0x99))])
            plume(t, (31.4, 9.0), (14.5, 26.5), 5.0, ep, barbes=taille > 32)
    return t.reduire()

# --- encodages ----------------------------------------------------------------
def bits(rangs):
    out = bytearray()
    for r in rangs:
        v = 0
        for b in r: v = (v << 1) | int(b)
        out += v.to_bytes(len(r) // 8, "big")
    return bytes(out)

def masque_de(alpha):
    return alpha >= 128

def noir_blanc(rgb, m):
    lum = (0.30 * rgb[..., 0] + 0.59 * rgb[..., 1] + 0.11 * rgb[..., 2])
    return (lum < 150) & m

def indexe(rgb, m, pal):
    idx = plus_proche(rgb, pal)
    idx[~m] = 0
    return idx

def nibbles(idx):
    out = bytearray()
    for r in idx:
        for k in range(0, len(r), 2): out.append((int(r[k]) << 4) | int(r[k + 1]))
    return bytes(out)

def rle_canal(c):
    """Compression des icônes 32 bits (canal par canal) : 0-127 = n+1 octets
    recopiés, 128-255 = octet suivant répété n-125 fois (3 à 130)."""
    out = bytearray(); i = 0; n = len(c)
    while i < n:
        j = i
        while j < n and j - i < 130 and c[j] == c[i]: j += 1
        if j - i >= 3:
            out += bytes((0x80 + (j - i) - 3, c[i])); i = j; continue
        k = i
        while k < n and k - i < 128:
            if k + 2 < n and c[k] == c[k + 1] == c[k + 2]: break
            k += 1
        out.append(k - i - 1); out += bytes(c[i:k]); i = k
    return bytes(out)

def argb32(rgb, alpha):
    data = b""
    for ch in range(3):
        data += rle_canal(rgb[..., ch].round().astype(np.uint8).flatten().tolist())
    return data

def element(typ, data):
    return typ + struct.pack(">I", len(data) + 8) + data

def rez(typ, ident, data, nom=""):
    h = data.hex().upper()
    lignes = ["\t$\"%s\"" % h[i:i + 64] for i in range(0, len(h), 64)]
    return "data '%s' (%d%s) {\n%s\n};\n" % (typ, ident, (', "%s"' % nom) if nom else "", "\n".join(lignes))

def famille(genre, ident, apercus, os9=False):
    out = ""
    elems = b""
    rgb32, a32 = dessiner(genre, 32)
    rgb16, a16 = dessiner(genre, 16)
    m32, m16 = masque_de(a32), masque_de(a16)
    out += rez("ICN#", ident, bits(noir_blanc(rgb32, m32)) + bits(m32))
    if not os9: out += rez("icl4", ident, nibbles(indexe(rgb32, m32, PAL4)))
    i8 = indexe(rgb32, m32, PAL8)
    out += rez("icl8", ident, bytes(i8.astype(np.uint8).flatten()))
    out += rez("ics#", ident, bits(noir_blanc(rgb16, m16)) + bits(m16))
    if not os9: out += rez("ics4", ident, nibbles(indexe(rgb16, m16, PAL4)))
    s8 = indexe(rgb16, m16, PAL8)
    out += rez("ics8", ident, bytes(s8.astype(np.uint8).flatten()))
    for (taille, t32, tm) in (() if os9 else ((16, b"is32", b"s8mk"), (32, b"il32", b"l8mk"),
                              (48, b"ih32", b"h8mk"), (128, b"it32", b"t8mk"))):
        rgb, a = (rgb16, a16) if taille == 16 else (rgb32, a32) if taille == 32 else dessiner(genre, taille)
        data = argb32(rgb, a)
        if t32 == b"it32": data = b"\0\0\0\0" + data
        elems += element(t32, data) + element(tm, bytes(a.round().astype(np.uint8).flatten()))
        if apercus:
            img = Image.fromarray(np.dstack([rgb, a]).round().astype(np.uint8), "RGBA")
            fond = Image.new("RGBA", img.size, (190, 190, 205, 255)); fond.alpha_composite(img)
            fond.resize((taille * (8 if taille <= 32 else 4 if taille == 48 else 2),) * 2, Image.NEAREST).save(
                os.path.join(apercus, "%s_%d_32bits.png" % (genre, taille)))
    if not os9: out += rez("icns", ident, b"icns" + struct.pack(">I", len(elems) + 8) + elems)
    if apercus:
        for nom, idx, pal, m, tl in (("8bits_32", i8, PAL8, m32, 32), ("8bits_16", s8, PAL8, m16, 16),
                                     ("4bits_32", indexe(rgb32, m32, PAL4), PAL4, m32, 32)):
            img = pal[idx].astype(np.uint8)
            img[~m] = (190, 190, 205)
            Image.fromarray(img, "RGB").resize((tl * 8, tl * 8), Image.NEAREST).save(
                os.path.join(apercus, "%s_%s.png" % (genre, nom)))
        nb = np.where(noir_blanc(rgb32, m32), 0, 255).astype(np.uint8)
        nb[~m32] = 190
        Image.fromarray(nb).resize((256, 256), Image.NEAREST).save(os.path.join(apercus, "%s_1bit.png" % genre))
    return out

if __name__ == "__main__":
    # --os9 : 256 couleurs et noir et blanc seulement (version Mac OS 9) ;
    # sans option : jeu complet, 32 bits jusqu'à 128 x 128 (futures versions Tiger et macOS)
    os9 = "--os9" in sys.argv
    args = [a for a in sys.argv[1:] if a != "--os9"]
    sortie = args[0]
    apercus = args[1] if len(args) > 1 else None
    if apercus: os.makedirs(apercus, exist_ok=True)
    texte = "/* Genere par tools/gen_icones.py - ne pas editer a la main. */\n"
    texte += famille("appli", 128, apercus, os9)
    texte += famille("document", 129, apercus, os9)
    open(sortie, "w").write(texte)
