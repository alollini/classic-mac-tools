#!/bin/bash
# Iconizer d2 entier (iconizer.c, vraie logique) sur un volume Mac simulé,
# sous AddressSanitizer. Usage, depuis atelier/iconizer : bash tests/droplet.sh
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)   # relatifs : espaces possibles dans le nom du dossier
python3 -I - "$T" <<'PY'
import sys, os, io
from PIL import Image, ImageDraw
d = sys.argv[1]
def motif(w, h, mode="RGB"):
    im = Image.new(mode, (w, h), (30, 90, 200, 255)[:len(mode)])
    ImageDraw.Draw(im).ellipse((w // 4, h // 4, 3 * w // 4, 3 * h // 4), fill=(230, 40, 20, 255)[:len(mode)])
    return im
motif(640, 480).save(d + "/photo.jpg", quality=90)
open(d + "/coupe.jpg", "wb").write(open(d + "/photo.jpg", "rb").read()[:9000])
motif(300, 200).save(d + "/png.png")
motif(120, 90).convert("P").save(d + "/anim.gif")
motif(400, 300).save(d + "/logo.webp", quality=85)
a = motif(256, 256, "RGBA"); a.putalpha(Image.new("L", (256, 256), 120)); a.save(d + "/transp.webp", quality=85)
motif(200, 150).save(d + "/scan.tif")
motif(100, 80).save(d + "/logo.eps")
open(d + "/notes.txt", "w").write("Liste des timbres\n")
motif(180, 260).save(d + "/timbre.png")
motif(2000, 2000).save(d + "/grand.jpg", quality=80)
g = bytearray(open(d + "/grand.jpg", "rb").read()); i = g.find(b"\xff\xc0")   # d7 : 20000 x 20000 annoncés (en-tête
g[i + 5:i + 9] = (20000).to_bytes(2, "big") * 2; open(d + "/geant.jpg", "wb").write(g)   # seul) : trop grand même au 1/8
# d6 : images incomplètes (téléchargements coupés)
open(d + "/coupe_ff.jpg", "wb").write(open(d + "/photo.jpg", "rb").read()[:9000] + b"\xff\xd9")   # refermé par FF D9
open(d + "/coupe.png", "wb").write(open(d + "/png.png", "rb").read()[:-200])
motif(640, 480).save(d + "/prog_plein.jpg", quality=90, progressive=True)
p = open(d + "/prog_plein.jpg", "rb").read()
s2 = p.find(b"\xff\xda", p.find(b"\xff\xda") + 2)          # 2e balayage commencé : tout est là, moins net
open(d + "/prog.jpg", "wb").write(p[:s2 + 30])
# d9 : EPS. Aperçus PICT 256 comme ceux de Photoshop (8 bits en palette ; JPEG
# QuickTime suivi d'une image de secours, ici exprès d'une autre couleur pour
# voir qu'elle est sautée), EPS DOS à TIFF (epstool, biconv.sh), dessin seul.
import struct
def peint(w, h, fond, disque):
    im = Image.new("RGB", (w, h), fond)
    ImageDraw.Draw(im).ellipse((w // 5, h // 6, 4 * w // 5, 5 * h // 6), fill=disque)
    ImageDraw.Draw(im).rectangle((0, h - h // 5, w // 3, h - 1), fill=(250, 220, 40))
    return im
def rect(t, l, b, r): return struct.pack(">4h", t, l, b, r)
def entete(h, w): return (struct.pack(">H", 0) + rect(0, 0, h, w) + b"\x00\x11\x02\xff\x0c\x00\xff\xfe\x00\x00" +
                          b"\x00\x48\x00\x00" * 2 + rect(0, 0, h, w) + b"\x00" * 4 + b"\x00\x1e\x00\x01\x00\x0a" + rect(0, 0, h, w))
def aligner(o): return o + b"\x00" * (len(o) & 1)
def pack8(q):                                  # PackBitsRect 8 bits en palette
    w, h = q.size; rb = w + (w & 1); pal = (q.getpalette() + [0] * 768)[:768]; px = q.tobytes()
    o = b"\x00\x98" + struct.pack(">H", 0x8000 | rb) + rect(0, 0, h, w) + struct.pack(">hhIIIhhhhIII", 0, 0, 0, 0x480000, 0x480000, 0, 8, 1, 8, 0, 0, 0)
    o += struct.pack(">IHH", 0, 0, 255) + b"".join(struct.pack(">4H", i, *(c * 257 for c in pal[3 * i:3 * i + 3])) for i in range(256))
    o += rect(0, 0, h, w) * 2 + b"\x00\x00"
    for y in range(h):
        r = px[y * w:(y + 1) * w] + b"\x00" * (w & 1)
        k = b"".join(bytes([len(r[i:i + 128]) - 1]) + r[i:i + 128] for i in range(0, len(r), 128))
        o += (struct.pack(">H", len(k)) if rb > 250 else bytes([len(k)])) + k
    return o
def pict_pal(q): w, h = q.size; return aligner(entete(h, w) + pack8(q)) + b"\x00\xff"
def pict_jpeg(im, secours):
    w, h = im.size; b = io.BytesIO(); im.save(b, "JPEG", quality=88); j = b.getvalue()
    desc = (struct.pack(">I4sIHHHH4sII", 86, b"jpeg", 0, 0, 0, 0, 0, b"appl", 0, 0x200) +
            struct.pack(">HHIIIH", w, h, 0x480000, 0x480000, len(j), 1) + bytes([10]) + b"Photo-JPEG".ljust(31, b"\x00") +
            struct.pack(">hh", 24, -1))
    qt = (struct.pack(">H9I", 0, 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000) + struct.pack(">I", 0) + rect(0, 0, 0, 0) +
          struct.pack(">H", 0x40) + rect(0, 0, h, w) + struct.pack(">II", 0, 0) + desc + j)
    return aligner(aligner(entete(h, w) + b"\x82\x00" + struct.pack(">I", len(qt)) + qt) + pack8(secours)) + b"\x00\xff"
q = peint(160, 120, (20, 120, 60), (240, 240, 250)).quantize(200)
open(d + "/eps_pal.res", "wb").write(pict_pal(q)); q.convert("RGB").save(d + "/eps_pal_ref.png")
im = peint(150, 200, (180, 30, 120), (30, 200, 230))
open(d + "/eps_jpeg.res", "wb").write(pict_jpeg(im, Image.new("RGB", (150, 200), (128, 128, 128)).quantize(2)))
im.save(d + "/eps_jpeg_ref.png")
open(d + "/eps_dessin.res", "wb").write(aligner(entete(120, 160) + b"\x00\x30" + rect(10, 10, 100, 150)) + b"\x00\xff")
ps = b"%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 160 120\n%%Creator: Adobe Photoshop\n%%EndComments\nshowpage\n%%EOF\n"
open(d + "/eps_ps.eps", "wb").write(ps)
im = peint(120, 90, (240, 140, 20), (20, 30, 160)); b = io.BytesIO(); im.save(b, "TIFF", compression="packbits"); t = b.getvalue()
open(d + "/eps_dos.eps", "wb").write(b"\xc5\xd0\xd3\xc6" + struct.pack("<6I", 30, len(ps), 0, 0, 30 + len(ps), len(t)) + b"\xff\xff" + ps + t)
im.save(d + "/eps_dos_ref.png")
PY
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -Wall -Wno-multichar -Wno-unused-function \
    -DCV_AVEC_GIF -DCV_AVEC_ALTIVEC -Itests/sim -I$R/commun -I$W -I$W/src -I$R/third_party/stb \
    tests/droplet_test.c tests/sim/sim_fs.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $R/commun/cv_icone.c \
    $R/commun/cv_icone_mac.c $R/commun/cv_apercu.c $WEBP -lm -o $T/droplet 2>&1 | grep -v "third_party\|^In file\|^ *|\|^ *[0-9]* |" | head -30 || true
ASAN_OPTIONS=detect_leaks=1 $T/droplet $T
rm -rf "$T"
