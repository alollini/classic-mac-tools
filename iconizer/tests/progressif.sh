#!/bin/bash
# JPEG progressifs : cv_decode (stb_image) doit tous les lire, et comme
# libjpeg (Pillow) à 3 niveaux près. stb_image 2.31 à 2.34 refusait certains
# JPEG progressifs parfaitement justes (« bad huffman code ») et faussait le
# bas de beaucoup d'autres : correction f602184 d'stb (26/11/2026) appliquée
# dans third_party/stb. progressif_refuse.jpg : un cas refusé par 2.34.
# Usage, depuis atelier/iconizer : bash tests/progressif.sh   (Pillow, numpy)
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)   # relatifs : espaces possibles dans le nom du dossier
python3 -I - "$T" <<'PY'
import sys, numpy as np
from PIL import Image
rng = np.random.default_rng(7)
for k in range(40):
    w, h = int(rng.integers(40, 400)), int(rng.integers(40, 400))
    fond = Image.fromarray(rng.integers(0, 256, (h // 8 + 1, w // 8 + 1, 3)).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    a = np.clip(np.asarray(fond).astype(int) + rng.integers(-40, 40, (h, w, 3)), 0, 255).astype(np.uint8)
    Image.fromarray(a).save(f"{sys.argv[1]}/p{k:02d}.jpg", quality=int(rng.choice([60, 75, 85, 92])),
                            progressive=True, optimize=True)
PY
cp tests/progressif_refuse.jpg "$T/refuse.jpg"
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -w -DCV_AVEC_GIF -I$R/commun -I$W -I$W/src -I$R/third_party/stb \
    tests/progressif_test.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $WEBP -lm -o "$T/prog"
"$T/prog" "$T"/*.jpg > "$T/sortie.txt"
python3 -I - "$T" <<'PY'
import sys, glob, numpy as np
from PIL import Image
T = sys.argv[1]; ko = 0; pire = 0
lignes = dict(l.rsplit(' ', 1) for l in open(T + '/sortie.txt').read().split('\n') if l)
for f in sorted(glob.glob(T + '/*.jpg')):
    if lignes.get(f) != 'OK': print('ÉCHEC : refusé', f.split('/')[-1]); ko += 1; continue
    ref = np.asarray(Image.open(f).convert('RGB')).astype(int)
    d = np.abs(np.fromfile(f + '.rvb', dtype=np.uint8).reshape(ref.shape).astype(int) - ref).max()
    pire = max(pire, d)
    if d > 3: print('ÉCHEC : écart', d, 'avec libjpeg :', f.split('/')[-1]); ko += 1
print(f'{len(lignes)} JPEG progressifs, écart maximal avec libjpeg {pire}')
print('TOUT EST BON' if not ko else f'{ko} ÉCHEC(S)')
sys.exit(1 if ko else 0)
PY
rm -rf "$T"
