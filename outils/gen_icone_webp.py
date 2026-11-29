# Icône de « Convertir WebP » : un timbre dentelé (une planète à anneau dans
# l'espace) et une flèche de conversion. Même moteur de dessin que Plume
# (icones_base.py) : dessin vectoriel suréchantillonné, puis
#   ICN#/ics# noir et blanc + masque, icl8/ics8 256 couleurs (palette système).
#   python3 -I tools/gen_icone_webp.py mac9/icone.r apercus/
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icones_base as g

def timbre(t, x0, y0, x1, y1, pas, r, ep, cadre):
    def dessin(d, t):
        d.rectangle([t.pt(x0, y0), t.pt(x1, y1)], fill=255)
        # dentelure : demi-cercles mordus le long des bords
        n = int(round((x1 - x0) / pas)); px = (x1 - x0) / n
        for k in range(n + 1):
            for y in (y0, y1):
                cx, cy = x0 + k * px, y
                d.ellipse([t.pt(cx - r, cy - r), t.pt(cx + r, cy + r)], fill=0)
        n = int(round((y1 - y0) / pas)); py = (y1 - y0) / n
        for k in range(n + 1):
            for x in (x0, x1):
                cx, cy = x, y0 + k * py
                d.ellipse([t.pt(cx - r, cy - r), t.pt(cx + r, cy + r)], fill=0)
    m = t.masque(dessin)
    t.peindre(m, g.degrade_vertical((0xFF, 0xFF, 0xFF), (0xEE, 0xEE, 0xDD), y0, y1))
    t.peindre(t.contour(m, ep), (0x55, 0x55, 0x55))
    # image : l'espace, une planète à anneau, quelques étoiles
    ix0, iy0, ix1, iy1 = cadre
    mi = t.masque(lambda d, t: d.rectangle([t.pt(ix0, iy0), t.pt(ix1, iy1)], fill=255))
    t.peindre(mi, g.degrade_vertical((0x00, 0x00, 0x33), (0x00, 0x33, 0x99), iy0, iy1))
    w, h = ix1 - ix0, iy1 - iy0
    cx, cy, rp = ix0 + w * 0.46, iy0 + h * 0.52, min(w, h) * 0.26
    for (sx, sy, sr) in ((0.15, 0.18, 0.06), (0.8, 0.12, 0.05), (0.88, 0.7, 0.05), (0.2, 0.82, 0.045), (0.62, 0.25, 0.035)):
        ms = t.masque(lambda d, t, a=(sx, sy, sr): d.ellipse(
            [t.pt(ix0 + a[0] * w - a[2] * w, iy0 + a[1] * h - a[2] * w),
             t.pt(ix0 + a[0] * w + a[2] * w, iy0 + a[1] * h + a[2] * w)], fill=255))
        t.peindre(ms, (0xFF, 0xFF, 0xCC))
    def anneau(d, t, epais):
        d.ellipse([t.pt(cx - rp * 2.0, cy - rp * 0.55), t.pt(cx + rp * 2.0, cy + rp * 0.55)],
                  outline=255, width=max(1, int(t.u * epais)))
    ar = t.masque(lambda d, t: anneau(d, t, 0.9 if w > 12 else 0.7))
    # anneau arrière, planète, puis moitié avant de l'anneau
    t.peindre(ar, (0xCC, 0x99, 0x66))
    mp = t.masque(lambda d, t: d.ellipse([t.pt(cx - rp, cy - rp), t.pt(cx + rp, cy + rp)], fill=255))
    def planete(t):
        X = (np.arange(t.N) / t.u)[None, :]; Y = (np.arange(t.N) / t.u)[:, None]
        k = np.clip(((X - (cx - rp * 0.5)) ** 2 + (Y - (cy - rp * 0.5)) ** 2) ** 0.5 / (rp * 1.6), 0, 1)[..., None]
        clair, fonce = np.array((0xFF, 0xCC, 0x66)), np.array((0xCC, 0x66, 0x00))
        return (clair * (1 - k) + fonce * k) / 255.0
    t.peindre(mp, planete)
    avant = np.asarray(ar, dtype=float)
    yy = (np.arange(t.N) / t.u)[:, None]
    avant = np.where(yy > cy, avant, 0).astype(np.uint8)
    t.peindre(Image.fromarray(avant), (0xFF, 0xCC, 0x99))
    t.peindre(t.contour(mi, ep), (0, 0, 0))

def fleche(t, x0, y0, x1, y1, ep, tige_f=0.22):
    """Flèche épaisse vers la droite dans le rectangle donné."""
    ym = (y0 + y1) / 2; tige = (y1 - y0) * tige_f; tete = x1 - (y1 - y0) * 0.55
    forme = [(x0, ym - tige), (tete, ym - tige), (tete, y0), (x1, ym), (tete, y1), (tete, ym + tige), (x0, ym + tige)]
    m = t.masque(lambda d, t: d.polygon([t.pt(*p) for p in forme], fill=255))
    t.peindre(m, g.degrade_vertical((0x66, 0xFF, 0x33), (0x00, 0x99, 0x00), y0, y1))
    t.peindre(t.contour(m, ep), (0, 0, 0))

def dessiner(taille):
    petit = taille <= 16
    U = 16 if petit else 32
    t = g.Toile(taille, U)
    ep = 1.0
    if petit:
        timbre(t, 0, 0, 13, 13, 2.17, 0.5, ep, (2, 2, 11, 11))
        fleche(t, 6, 8.5, 15.6, 15.6, ep, tige_f=0.3)
    else:
        timbre(t, 2, 2, 26, 27, 2.65, 0.75, ep, (5, 5, 23, 24))
        fleche(t, 14, 19, 31.5, 30, ep)
    return t.reduire()

def famille(ident, apercus):
    out = ""
    rgb32, a32 = dessiner(32); rgb16, a16 = dessiner(16)
    m32, m16 = g.masque_de(a32), g.masque_de(a16)
    out += g.rez("ICN#", ident, g.bits(g.noir_blanc(rgb32, m32)) + g.bits(m32))
    i8 = g.indexe(rgb32, m32, g.PAL8)
    out += g.rez("icl8", ident, bytes(i8.astype(np.uint8).flatten()))
    out += g.rez("ics#", ident, g.bits(g.noir_blanc(rgb16, m16)) + g.bits(m16))
    s8 = g.indexe(rgb16, m16, g.PAL8)
    out += g.rez("ics8", ident, bytes(s8.astype(np.uint8).flatten()))
    if apercus:
        fond = (221, 221, 221)
        c = Image.new('RGB', (420, 140), fond)
        for k, (idx, m, tl, x) in enumerate(((i8, m32, 32, 10), (s8, m16, 16, 290))):
            img = g.PAL8[idx].astype(np.uint8); al = np.where(m, 255, 0).astype(np.uint8)
            im = Image.fromarray(np.dstack([img, al]), 'RGBA').resize((tl * (8 if tl == 16 else 4),) * 2, Image.NEAREST)
            c.paste(im, (x, 6), im)
        im = Image.fromarray(np.dstack([g.PAL8[i8].astype(np.uint8), np.where(m32, 255, 0).astype(np.uint8)]), 'RGBA')
        c.paste(im, (150, 50), im)
        s16 = Image.fromarray(np.dstack([g.PAL8[s8].astype(np.uint8), np.where(m16, 255, 0).astype(np.uint8)]), 'RGBA')
        c.paste(s16, (200, 58), s16)
        nb = np.where(g.noir_blanc(rgb32, m32), 0, 255).astype(np.uint8); nb[~m32] = 221
        c.paste(Image.fromarray(nb).resize((64, 64), Image.NEAREST), (220, 70))
        c.save(os.path.join(apercus, "icone_convertir_webp.png"))
    return out

if __name__ == "__main__":
    sortie = sys.argv[1]
    apercus = sys.argv[2] if len(sys.argv) > 2 else None
    if apercus: os.makedirs(apercus, exist_ok=True)
    open(sortie, "w").write("/* Genere par tools/gen_icone_webp.py - ne pas editer a la main. */\n" + famille(128, apercus))
