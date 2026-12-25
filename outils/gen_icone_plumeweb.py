# Icônes de PlumeWeb : la Terre vue de l'espace, des étoiles, fond noir, et la plume
# de Plume devant, teintée de vert (application) ; une page d'onglet avec la même
# Terre (onglet) ; les trois dessins de la barre (retour, maison, loupe), 16 x 16.
#   python3 -I outils/gen_icone_plumeweb.py plumeweb/res/icones.r apercus/ [terre.png]
# terre.png : image carrée, le disque de la Terre touche les quatre bords. Sans elle,
# terre_nasa.jpg : cartes « Blue Marble » et nuages de la NASA (R. Stockli, Goddard
# Space Flight Center ; domaine public), projetées sur une sphère.
import os, sys
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, ICI)
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import icones_base as b

# teintes (clair, foncé, barbes) : le dessin est celui de Plume, dont la plume bleue se
# perdrait sur cette Terre ; un vert léger s'en détache
VERTE = ((0xCC, 0xFF, 0xCC), (0x33, 0xAA, 0x77), (0xEE, 0xFF, 0xEE))
BLEUE = ((0xCC, 0xEE, 0xFF), (0x33, 0x88, 0xDD), (0xEE, 0xFF, 0xFF))
TEINTE = BLEUE if os.environ.get("PLUME_BLEUE") else VERTE
IVOIRE = (0xEE, 0xDD, 0xAA)
TERRE = Image.open(sys.argv[3] if len(sys.argv) > 3 else os.path.join(ICI, "terre_nasa.jpg")).convert("RGB")
# x, y (sur 32), éclat
ETOILES = ((3.2, 3.4, 1), (9.1, 1.9, .55), (16.4, 3.1, .75), (1.7, 9.6, .5), (28.9, 14.2, .9), (30.3, 21.7, .5), (26.6, 29.2, 1),
           (20.1, 30.6, .5), (2.6, 29.3, .8), (9.6, 30.4, .45), (29.8, 26.1, .4), (5.8, 6.3, .35), (22.4, 1.6, .35), (1.4, 20.8, .35))

def terre(t, cx, cy, r, halo):
    d = int(round(2 * r * t.u)); x, y = int(round((cx - r) * t.u)), int(round((cy - r) * t.u))
    im = Image.new("RGB", (t.N, t.N)); im.paste(TERRE.resize((d, d), Image.LANCZOS), (x, y))
    m = Image.new("L", (t.N, t.N)); ImageDraw.Draw(m).ellipse([x, y, x + d - 1, y + d - 1], fill=255)
    if halo: t.peindre(m.filter(ImageFilter.GaussianBlur(.55 * t.u)).point(lambda v: int(v * .45)), (0x55, 0x99, 0xFF))
    pl = np.asarray(im) / 255.0
    t.peindre(m, lambda t: pl)

def dessiner(genre, taille):
    petit = taille <= 16
    t = b.Toile(taille, 16 if petit else 32)
    ep = 1.0 if taille <= 48 else 1.5 * taille / 128 * 1.4
    if genre == "navigateur":
        t.peindre(t.masque(lambda d, t: d.rounded_rectangle([0, 0, t.N - 1, t.N - 1], radius=(1.2 if petit else 2.4) * t.u, fill=255)), (0, 0, 0))
        for x, y, k in ETOILES:
            if petit: x, y = x / 2, y / 2
            if taille <= 32: x, y = int(x) + .5, int(y) + .5          # un point entier
            if petit and k < .8: continue
            e = .5 if taille <= 32 else .36 * (.6 + .5 * k)
            t.peindre(t.masque(lambda d, t: d.ellipse([t.pt(x - e, y - e), t.pt(x + e, y + e)], fill=int(255 * k))), (0xFF, 0xFF, 0xFF))
        if petit:
            terre(t, 6.7, 8.8, 6.0, False)
            b.plume(t, (15.6, 0.4), (6.6, 15.4), 3.1, ep, details=False, teintes=TEINTE, bout=IVOIRE, tuyau_l=1.6)
        else:
            terre(t, 14.2, 17.4, 12.4, taille > 32)
            b.plume(t, (30.8, 1.2), (13.5, 28.6), 5.8, ep, barbes=taille > 32, teintes=TEINTE, bout=IVOIRE, tuyau_l=1.7 if taille <= 32 else 1.25)
    elif petit:
        b.page(t, 1, 0, 14, 16, 4, ep, [(3, 3, 7, 1, (0x33, 0x33, 0x66))])
        terre(t, 7.5, 9.8, 4.0, False)
    else:
        b.page(t, 4, 1, 28, 31, 7, ep, [(8, 6, 17, 2, (0x33, 0x33, 0x66)), (8, 26, 24, 1, (0x66, 0x66, 0x99))])
        terre(t, 16, 17.3, 7.4, False)
    return t.reduire()

# Palettes de 256 et 16 couleurs : les bleus sombres de l'océan y tomberaient dans
# les gris ; on avive les teintes avant de choisir la couleur la plus proche.
def vives(rgb, n):
    gris = rgb.mean(axis=-1, keepdims=True)
    ecart = rgb - gris
    k = np.clip(np.abs(ecart).max(axis=-1, keepdims=True) / 14, 0, 1)      # le blanc, le noir et les gris ne bougent pas
    k = np.where(rgb[..., 1:2] > rgb[..., 2:3] + 6, k * .25, k)            # la plume reste d'un vert léger
    return np.clip(gris * (1 + .22 * k) + ecart * (1 + (2.1 if n > 16 else 3.0) * k), 0, 255)

# --- barre : 16 x 16, au pixel. # noir, b bleu, r rouge, j jaune, g gris, c gris clair, o blanc (dedans), . dehors
BARRE = {
200: """
................
................
......##........
.....#b#........
....#bb#........
...#bbb#######..
..#bbbbbbbbbb#..
.#bbbbbbbbbbb#..
.#bbbbbbbbbbb#..
..#bbbbbbbbbb#..
...#bbb#######..
....#bb#........
.....#b#........
......##........
................
................""",
201: """
................
.......##.......
......#rr#.##...
.....#rrrr##r#..
....#rrrrrrr##..
...#rrrrrrrrr#..
..#rrrrrrrrrrr#.
.##############.
...#oooooooo#...
...#oggooooo#...
...#oggoo##o#...
...#ooooo#j##...
...#ooooo#j##...
...#ooooo#j##...
...##########...
................""",
202: """
................
....#####.......
...#ccccc#......
..#cocccccc#....
..#occccccc#....
..#occccccc#....
..#cccccccc#....
..#cccccccc#....
...#cccccc##....
....######g##...
.........#gg##..
..........#gg##.
...........#gg#.
............##..
................
................""",
}
COUL = {"#": (0, 0, 0), "b": (0x33, 0x66, 0xCC), "r": (0xCC, 0x33, 0x33), "j": (0xFF, 0xCC, 0x33), "g": (0x88, 0x88, 0x88), "c": (0xCC, 0xEE, 0xFF), "o": (0xFF, 0xFF, 0xFF)}

def barre(ident, dessin, apercus):
    rangs = [l.ljust(16, ".")[:16] for l in dessin.strip("\n").split("\n")]
    assert len(rangs) == 16, ident
    rgb = np.zeros((16, 16, 3)); m = np.zeros((16, 16), dtype=bool)
    for y, l in enumerate(rangs):
        for x, c in enumerate(l):
            if c != ".": rgb[y, x] = COUL[c]; m[y, x] = True
    noir = m & np.array([[c == "#" for c in l] for l in rangs])
    s8 = b.indexe(rgb, m, b.PAL8).astype(np.uint8)
    if apercus:
        im = b.PAL8[s8].astype(np.uint8); im[~m] = (221, 221, 221)
        Image.fromarray(im, "RGB").resize((128, 128), Image.NEAREST).save(os.path.join(apercus, "barre_%d.png" % ident))
    return b.rez("ics#", ident, b.bits(noir) + b.bits(m)) + b.rez("ics8", ident, bytes(s8.flatten()))

if __name__ == "__main__":
    sortie = sys.argv[1]
    apercus = sys.argv[2] if len(sys.argv) > 2 else None
    if apercus: os.makedirs(apercus, exist_ok=True)
    b.dessiner = dessiner
    b.indexe = lambda rgb, m, pal, simple=b.indexe: simple(vives(rgb, len(pal)), m, pal)
    b.noir_blanc = lambda rgb, m: ((0.30 * rgb[..., 0] + 0.59 * rgb[..., 1] + 0.11 * rgb[..., 2]) < 100) & m   # noir et blanc : les traits, pas les ombres
    texte = "/* Genere par outils/gen_icone_plumeweb.py - ne pas editer a la main. */\n"
    texte += b.famille("navigateur", 128, apercus) + b.famille("onglet", 129, apercus)
    for i, d in BARRE.items(): texte += barre(i, d, apercus)
    open(sortie, "w").write(texte)
