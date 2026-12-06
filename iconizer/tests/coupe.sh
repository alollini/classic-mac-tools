#!/bin/bash
# JPEG coupés (Iconizer d6, Plume 1.0d21) : cv_decode_tronque lit un JPEG
# dont la fin manque, dit d'où il manque, et les lignes d'avant sont
# exactement celles du fichier entier (JPEG progressif coupé dans son premier
# balayage : celles de ce premier balayage complet). JPEG ordinaires (4:4:4,
# 4:2:2, 4:2:0, avec ou sans marques RST) et progressifs, coupés à 24
# longueurs, et coupés puis refermés par une marque de fin (FF D9) ; ASan.
# Usage, depuis atelier/iconizer : bash tests/coupe.sh   (Pillow, numpy)
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)
trap "${GARDER:+:} rm -rf \"$T\"" EXIT; ${GARDER:+echo "$T"}
python3 -I - "$T" <<'PY'
import sys, numpy as np
from PIL import Image
rng = np.random.default_rng(11)
for k in range(8):
    w, h = int(rng.integers(120, 420)), int(rng.integers(120, 420))
    fond = Image.fromarray(rng.integers(0, 256, (h // 8 + 1, w // 8 + 1, 3)).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    a = np.clip(np.asarray(fond).astype(int) + rng.integers(-30, 30, (h, w, 3)), 0, 255).astype(np.uint8)
    Image.fromarray(a).save(f"{sys.argv[1]}/b{k}.jpg", quality=85, subsampling=k % 3,
                            **({'restart_marker_rows': 1 + k % 2} if k >= 5 else {}))   # b5 à b7 : marques RST
    Image.fromarray(a).save(f"{sys.argv[1]}/p{k}.jpg", quality=85, progressive=True)
    d = open(f"{sys.argv[1]}/p{k}.jpg", 'rb').read()         # référence du 1er balayage seul (couleurs moyennes
    open(f"{sys.argv[1]}/d{k}.jpg", 'wb').write(d[:d.find(b'\xff\xda', d.find(b'\xff\xda') + 2)])   # des blocs)
PY
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -DCV_AVEC_GIF \
    -I$R/commun -I$W -I$W/src -I$R/third_party/stb tests/coupe_test.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $WEBP -lm -o "$T/coupe"
"$T/coupe" "$T"/*.jpg > "$T/sortie.txt"
python3 -I - "$T" <<'PY'
import sys, os, numpy as np
T = sys.argv[1]; ko = 0; vus = {'b': [0, 0, 0], 'p': [0, 0, 0]}; ref = {}
lignes = [l.split() for l in open(T + '/sortie.txt') if not l.startswith('ÉCHEC') or print(l.strip()) or (ko := ko + 1) and False]
dc = {}
for f, c, manque, w, h in lignes:                   # référence : le même décodeur sur le fichier entier
    if c == str(os.path.getsize(f)) and manque in ('-1', h):
        (dc if os.path.basename(f)[0] == 'd' else ref)[f] = np.fromfile(f'{f}.{c}.rvb', dtype=np.uint8).reshape(int(h), int(w), 3)
for f, c, manque, w, h in lignes:
    if os.path.basename(f)[0] == 'd': continue
    nomc, fin = c, c.endswith(':fin')               # « :fin » : coupé puis refermé par FF D9
    c, w, h = int(c.split(':')[0]), int(w), int(h)
    n = os.path.getsize(f); g = os.path.basename(f)[0]
    if manque == 'ERREUR': print('ÉCHEC : illisible', os.path.basename(f), nomc, 'sur', n); ko += 1; continue
    manque = int(manque)
    if f not in ref: print('ÉCHEC : fichier entier illisible ou dit coupé', f); ko += 1; continue
    if c < n - 2 and not (0 <= manque <= h): print('ÉCHEC : coupure non vue', f, nomc); ko += 1
    vus[g][0] += c < n and not fin; vus[g][2] += fin
    if 0 < manque < h:                              # lignes d'avant la coupure : exactement celles du fichier entier
        px = np.fromfile(f'{f}.{nomc}.rvb', dtype=np.uint8).reshape(h, w, 3)
        r = dc[f.replace('/p', '/d')] if g == 'p' else ref[f]   # progressif coupé dans le 1er balayage :
        if (px[:manque] != r[:manque]).any():                  # couleurs moyennes des blocs, toutes là
            y = int(np.nonzero((px[:manque] != ref[f][:manque]).any(axis=(1, 2)))[0][0])
            print('ÉCHEC : lignes d\'avant fausses', os.path.basename(f), nomc, 'dès la ligne', y, 'sur', manque); ko += 1
        vus[g][1] += 1
    if g == 'b' and c < n - 2 and abs(manque / h - c / n) > 0.25:   # la coupure suit les octets (JPEG ordinaire)
        print('ÉCHEC : ligne de coupure loin des octets', os.path.basename(f), c / n, manque / h); ko += 1
print(f"JPEG ordinaires coupés : {vus['b'][0]} et {vus['b'][2]} refermés (lignes d'avant vérifiées : {vus['b'][1]}) ;"
      f" progressifs coupés : {vus['p'][0]} et {vus['p'][2]} refermés (vérifiés : {vus['p'][1]})")
print('TOUT EST BON' if not ko else f'{ko} ÉCHEC(S)')
sys.exit(1 if ko else 0)
PY
