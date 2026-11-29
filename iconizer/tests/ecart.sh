#!/bin/bash
# Marge du contrôle « la copie montre la même image » (Iconizer, conversion WebP).
# Usage, depuis atelier/iconizer : bash tests/ecart.sh
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)   # relatifs : espaces possibles dans le nom du dossier
SEUIL=$(sed -n 's/^#define SEUIL_ECART \([0-9]*\).*/\1/p' iconizer.c)
POINT=$(sed -n 's/^#define SEUIL_POINT \([0-9]*\).*/\1/p' iconizer.c)
ARGS=$(python3 -I - "$T" <<'PY'
import sys, random
from PIL import Image, ImageDraw, ImageFilter
d = sys.argv[1]; rnd = random.Random(4)
def sauver(nom, im):
    open(f"{d}/{nom}", "wb").write(im.convert("RGB").tobytes()); print(f"{d}/{nom} {im.width} {im.height}")
bruit = Image.frombytes("RGB", (900, 600), bytes(rnd.randrange(256) for _ in range(900 * 600 * 3)))
sauver("bruit-plein", bruit)
sauver("photo-bruitee", Image.blend(Image.radial_gradient("L").resize((900, 600)).convert("RGB"), bruit, 0.25))
t = Image.new("RGB", (1200, 800), "white"); dr = ImageDraw.Draw(t)
for y in range(0, 800, 14): dr.text((10, y), "RF 2,50 Ariane 5 Kourou 1979 " * 6, fill=(rnd.randrange(80), 0, 90))
sauver("texte-noir", t)
sauver("degrade-ciel", Image.linear_gradient("L").resize((640, 480)).convert("RGB").point(lambda v: v // 2 + 60))
sauver("timbre-contours", Image.radial_gradient("L").resize((300, 200)).convert("RGB").filter(ImageFilter.FIND_EDGES))
sauver("minuscule", bruit.resize((12, 9)))
sauver("damier-1px", Image.frombytes("L", (256, 256), bytes(255 * ((x + y) & 1) for y in range(256) for x in range(256))).convert("RGB"))
sauver("noir", Image.new("RGB", (400, 300)))
sauver("rayures-rouge-bleu", Image.frombytes("RGB", (240, 160), b"".join((b"\xff\x00\x00" if x & 1 else b"\x00\x00\xff") for y in range(160) for x in range(240))))
sauver("bruit-5x5", bruit.resize((5, 5), Image.NEAREST))
sauver("bruit-33x33", bruit.resize((33, 33), Image.NEAREST))
sauver("bruit-64x40", bruit.resize((64, 40), Image.NEAREST))
c = Image.new("RGB", (300, 200), (255, 255, 0)); ImageDraw.Draw(c).text((5, 5), "ESA 1975 " * 8, fill=(255, 0, 255))
sauver("texte-couleur", c.resize((600, 400), Image.NEAREST))
PY
)
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
gcc -std=gnu99 -O2 -ffp-contract=off -w -DCV_AVEC_ALTIVEC -DSEUIL=$SEUIL -DSEUIL_POINT=$POINT -I$R/commun -I$W -I$W/src -I$R/third_party/stb \
    tests/ecart_test.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $R/commun/cv_icone.c \
    $(for s in $SRC; do echo $W/$s; done) -lm -o $T/ecart
$T/ecart $ARGS
rm -rf "$T"
