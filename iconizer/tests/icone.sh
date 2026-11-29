#!/bin/bash
# Essais de commun/cv_icone.c hors Mac, contre Pillow et le kit d'essais.
# Usage, depuis atelier/iconizer : bash tests/icone.sh
#   1. mêmes octets que Pillow (moyenne de blocs, LANCZOS, UnsharpMask 0,6 / 60 %,
#      ICN# tramée) ;
#   2. images de moins de 256 px : même fourche que kit_icones.famille(A2, B1, C3),
#      c'est-à-dire exactement ce qui a été essayé et choisi ;
#   3. grandes images : écart avec le kit (sans pré-réduction) mesuré en dB ;
#   4. fichiers coupés reconnus ; fourche relue (icône présente ou non).
set -eu
R=$(cd .. && pwd); T=$(mktemp -d)
gcc -std=c99 -O2 -ffp-contract=off -Wall -Wextra -I"$R/commun" -o "$T/icone_test" \
    tests/icone_test.c "$R/commun/cv_icone.c" -lm
if command -v powerpc-linux-gnu-gcc >/dev/null && command -v qemu-ppc >/dev/null; then
    # même essai sur PowerPC (gros-boutiste, comme les G4 et G5), sans contraction fmadd
    powerpc-linux-gnu-gcc -std=c99 -O2 -ffp-contract=off -static -I"$R/commun" -o "$T/icone_ppc" \
        tests/icone_test.c "$R/commun/cv_icone.c" -lm
fi
python3 -I - "$T" "$R/outils" <<'PY'
import sys, os, io, math, random, subprocess, struct
from PIL import Image, ImageFilter
import numpy as np
T, OUTILS = sys.argv[1], sys.argv[2]
sys.path.insert(0, OUTILS)
import kit_icones as K
prog = os.path.join(T, "icone_test")
ppc = os.path.join(T, "icone_ppc") if os.path.exists(os.path.join(T, "icone_ppc")) else None
vu_ppc = []
erreurs = 0

def blanc(im):                     # comme cv_icone.c : (c·a + 255·(255 − a)) // 255
    if im.mode != "RGBA": return im.convert("RGB")
    a = np.asarray(im, dtype=np.int64); al = a[:, :, 3:4]
    return Image.fromarray(((a[:, :, :3] * al + 255 * (255 - al)) // 255).astype(np.uint8), "RGB")

def moyenne(im, k):                # reduce(k) de Pillow, mais en division exacte : Pillow
    a = np.asarray(im, dtype=np.int64)  # l'approche par un multiplicateur (écart de 1 possible)
    h, w = a.shape[:2]; ih, iw = -(-h // k), -(-w // k)
    s = np.zeros((ih, iw, 3), np.int64); n = np.zeros((ih, iw, 1), np.int64)
    np.add.at(s, (np.arange(h)[:, None] // k, np.arange(w)[None, :] // k), a)
    np.add.at(n, (np.arange(h)[:, None] // k, np.arange(w)[None, :] // k), 1)
    return Image.fromarray(((s + n // 2) // n).astype(np.uint8), "RGB")

def attendu(im):                   # même chaîne, faite par Pillow
    w, h = im.size; g = max(w, h); k = max(1, g // 128)
    tw, th = max(1, (w * 64 + g) // (2 * g)), max(1, (h * 64 + g) // (2 * g))
    r = blanc(im)
    if k > 1: r = moyenne(r, k)
    r = r.resize((tw, th), Image.Resampling.LANCZOS)
    r = r.filter(ImageFilter.UnsharpMask(radius=0.6, percent=60, threshold=0))
    c = Image.new("RGB", (32, 32), (255, 255, 255)); c.paste(r, ((32 - tw) // 2, (32 - th) // 2))
    return c

def fourche_a2(carre):             # A2 (ICN# + il32 + l8mk), B1 (masque plein), comme le kit
    icn = K.bits(carre.convert("L").convert("1")) + K.masque_bits(Image.new("L", (32, 32), 255))
    el = [(b"ICN#", icn), (b"il32", K.il32(carre)), (b"l8mk", bytes([255]) * 1024)]
    return K.fourche([(b"icns", K.ID_PERSO, K.icns(el))])

def psnr(a, b):
    d = sum((x - y) ** 2 for x, y in zip(a.tobytes(), b.tobytes())) / (32 * 32 * 3)
    return 99.0 if d == 0 else 10 * math.log10(255 * 255 / d)

def essai(nom, im, kit=False):
    global erreurs
    base = os.path.join(T, nom)
    comp = 4 if im.mode == "RGBA" else 3
    open(base + ".rvb", "wb").write(im.tobytes())
    subprocess.run([prog, base + ".rvb", str(im.width), str(im.height), str(comp), base], check=True)
    c = Image.frombytes("RGB", (32, 32), open(base + ".carre", "rb").read())
    f = open(base + ".fourche", "rb").read()
    if ppc:
        subprocess.run(["qemu-ppc", ppc, base + ".rvb", str(im.width), str(im.height), str(comp), base + "-ppc"], check=True)
        if open(base + "-ppc.fourche", "rb").read() != f: erreurs += 1; print("  PowerPC : FOURCHE DIFFÉRENTE")
        else: vu_ppc.append(nom)
    a = attendu(im)
    ok_px = c.tobytes() == a.tobytes()
    ok_f = f == fourche_a2(c)
    lu = K.relire_fourche(f)
    ok_r = list(lu) == [(b"icns", K.ID_PERSO)]
    msg = "%-22s %5dx%-5d %s  pixels %s  fourche %s (%d o)" % (
        nom, im.width, im.height, "RGBA" if comp == 4 else "RGB ",
        "identiques" if ok_px else "ÉCART %.1f dB" % psnr(c, a), "identique" if ok_f else "DIFFÉRENTE", len(f))
    if kit:                                             # ce qu'a produit le kit essayé
        res, grand, _ = K.famille(im.convert("RGB"), {"icns_ICN", "icns_il32"})
        fk = K.fourche(res)
        msg += "  kit : " + ("même fourche" if fk == f else "%.1f dB" % psnr(c, grand))
        if max(im.size) < 256 and fk != f: erreurs += 1; msg += " <- ATTENDU IDENTIQUE"
    print(msg)
    if not (ok_px and ok_f and ok_r): erreurs += 1

# images du kit (320 x 200, 200 x 320) et d'autres tailles et formes
essai("kit-timbre", K.timbre(320, 200, 7), kit=True)
essai("kit-pli", K.pli(320, 200, 11), kit=True)
essai("kit-photo", K.photo(320, 200, 3), kit=True)
essai("kit-vertical", K.timbre(200, 320, 21), kit=True)
essai("petit-timbre", K.timbre(240, 150, 5), kit=True)
essai("petite-photo", K.photo(200, 133, 9), kit=True)
essai("vignette-plume", K.pli(160, 100, 4), kit=True)
essai("photo-moyenne", K.photo(1000, 700, 1))
essai("scan-A4", K.photo(2480, 3508, 2))
essai("bandeau", K.photo(6000, 50, 8))
essai("colonne", K.photo(31, 900, 6))
essai("minuscule", K.photo(20, 13, 5))
essai("carre-exact", K.photo(32, 32, 4))
rnd = random.Random(1)
a = K.photo(300, 300, 7).convert("RGBA")
a.putalpha(Image.frombytes("L", (300, 300), bytes(rnd.choice((0, 40, 128, 255)) for _ in range(90000))))
essai("transparence", a)

# fichiers entiers / coupés
def enc(im, f, **o):
    b = io.BytesIO(); im.save(b, f, **o); return b.getvalue()
src = K.photo(400, 300, 2)
jp, jp_prog = enc(src, "JPEG", quality=90), enc(src, "JPEG", quality=90, progressive=True)
exif = Image.Exif(); exif[0x010F] = "Essai"
jp_exif = enc(src, "JPEG", quality=90, exif=exif.tobytes())
pn, gi = enc(src, "PNG"), enc(src.convert("P"), "GIF")
cas = [("JPEG", 4, jp), ("JPEG progressif", 4, jp_prog), ("JPEG + EXIF", 4, jp_exif),
       ("JPEG + octets ajoutés", 4, jp + b"\0" * 300 + b"FIN"), ("PNG", 3, pn), ("GIF", 5, gi)]
for nom, t, d in cas:
    for coupe, attendu_ in ((0, "complet"), (len(d) // 2, "coupé"), (3, "coupé")):
        if coupe and nom == "JPEG + octets ajoutés": continue
        p = os.path.join(T, "f.bin"); open(p, "wb").write(d[:len(d) - coupe] if coupe else d)
        r = subprocess.run([prog, "-c", p, str(t)], capture_output=True, text=True).stdout.strip()
        ok = r == attendu_
        if not ok: erreurs += 1
        print("%-24s %-8s -> %-8s %s" % (nom, "entier" if not coupe else "-%d o" % coupe, r, "" if ok else "<- FAUX"))

# icône présente ? (fourche du kit, fourche vide, fourche abîmée, autre ressource)
f = open(os.path.join(T, "kit-timbre.fourche"), "rb").read()
autre = K.fourche([(b"ICN#", K.ID_PERSO, bytes(256))])
for nom, d, att in (("fourche Iconizer", f, "oui"), ("vide", b"", "non"), ("coupée", f[:600], "non"),
                    ("ICN# seule", autre, "non"), ("carte abîmée", f[:-50] + bytes(50), "non")):
    p = os.path.join(T, "r.bin"); open(p, "wb").write(d)
    r = subprocess.run([prog, "-p", p], capture_output=True, text=True).stdout.strip()
    ok = r == att
    if not ok: erreurs += 1
    print("icône présente, %-18s -> %s %s" % (nom, r, "" if ok else "<- FAUX"))
print("PowerPC (qemu) : %d images, mêmes octets qu'en x86" % len(vu_ppc) if ppc else "PowerPC : pas essayé")
print("Tout est conforme" if not erreurs else "%d ÉCART(S)" % erreurs)
sys.exit(1 if erreurs else 0)
PY
rm -rf "$T"
