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
PY
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -Wall -Wno-multichar -Wno-unused-function \
    -DCV_AVEC_GIF -DCV_AVEC_ALTIVEC -Itests/sim -I$R/commun -I$W -I$W/src -I$R/third_party/stb \
    tests/droplet_test.c tests/sim/sim_fs.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $R/commun/cv_icone.c \
    $R/commun/cv_icone_mac.c $WEBP -lm -o $T/droplet 2>&1 | grep -v "third_party\|^In file\|^ *|\|^ *[0-9]* |" | head -30 || true
ASAN_OPTIONS=detect_leaks=1 $T/droplet $T
rm -rf "$T"
