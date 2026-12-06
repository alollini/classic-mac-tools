#!/bin/bash
# JPEG au 1/8 (Iconizer d7) : chaque pixel de l'image au 1/8 est la moyenne
# du bloc 8 x 8 de l'image entière (même décodeur) ; proche de libjpeg en
# scale 1/8 (Pillow, draft) ; JPEG ordinaires 4:4:4, 4:2:2, 4:2:0, gris,
# RST, progressifs, tailles impaires ; icône d'un JPEG de 1024 px et plus
# presque identique à celle du décodage entier ; JPEG coupés : coupure vue,
# lignes d'avant justes ; durées et mémoire comparées. ASan, puis -O2.
# Usage, depuis atelier/iconizer : bash tests/huitieme.sh   (Pillow, numpy)
set -eu
R=..; W=$R/third_party/libwebp; T=$(mktemp -d)
trap "${GARDER:+:} rm -rf \"$T\"" EXIT; ${GARDER:+echo "$T"}
python3 -I - "$T" <<'PY'
import sys, numpy as np
from PIL import Image, ImageDraw
rng = np.random.default_rng(8)
def champ(w, h, pente):                # bruit en 1/f^pente, ramené à 0..1
    f = np.fft.fft2(rng.standard_normal((h, w)))
    fy = np.fft.fftfreq(h)[:, None]; fx = np.fft.fftfreq(w)[None, :]
    k = np.sqrt(fx**2 + fy**2); k[0, 0] = 1
    v = np.real(np.fft.ifft2(f / k**pente)); return (v - v.min()) / (v.max() - v.min())
def photo(w, h):                      # comme une photo : luminance détaillée (1/f), couleurs plus douces
    y = champ(w, h, 1.1) * 255         # (1/f^1,8), et quelques formes nettes de couleur
    cb = 128 + (champ(w, h, 1.8) - 0.5) * 120; cr = 128 + (champ(w, h, 1.8) - 0.5) * 120
    im = Image.fromarray(np.stack([y, cb, cr], -1).clip(0, 255).astype(np.uint8), 'YCbCr').convert('RGB')
    d = ImageDraw.Draw(im)
    for _ in range(10):
        x, y, r = rng.integers(0, w), rng.integers(0, h), rng.integers(w // 30 + 1, w // 6 + 2)
        d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(int(c) for c in rng.integers(0, 256, 3)))
    return im
d = sys.argv[1]
for i, (w, h) in enumerate([(333, 251), (640, 480), (1023, 767), (1024, 683), (1601, 1203), (2400, 1600), (1500, 2250)]):
    im = photo(w, h)
    im.save(f"{d}/s444_{i}.jpg", quality=92, subsampling=0)
    im.save(f"{d}/s422_{i}.jpg", quality=85, subsampling=1)
    im.save(f"{d}/s420_{i}.jpg", quality=80, subsampling=2)
    im.convert('L').save(f"{d}/gris_{i}.jpg", quality=85)
    im.save(f"{d}/prog_{i}.jpg", quality=85, progressive=True)
    im.save(f"{d}/rst_{i}.jpg", quality=85, restart_marker_rows=1)
photo(4000, 3000).save(f"{d}/grand_base.jpg", quality=90)
photo(4000, 3000).save(f"{d}/grand_prog.jpg", quality=90, progressive=True)
PY
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
CC="tests/huitieme_test.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $R/commun/cv_icone.c $WEBP -lm"
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -DCV_AVEC_GIF \
    -I$R/commun -I$W -I$W/src -I$R/third_party/stb $CC -o "$T/asan"
gcc -std=gnu99 -O2 -w -DCV_AVEC_GIF -I$R/commun -I$W -I$W/src -I$R/third_party/stb $CC -o "$T/rapide"
"$T/asan" $(ls "$T"/*.jpg | grep -v grand_) > "$T/sortie.txt"
for f in "$T"/s420_4.jpg "$T"/s444_5.jpg "$T"/rst_6.jpg "$T"/prog_4.jpg "$T"/prog_5.jpg; do   # coupés, au 1/8
    n=$(stat -c %s "$f")
    for p in 20 45 70 93; do "$T/asan" -c "$f" $((n * p / 100)) >> "$T/coupes.txt"; done
done
"$T/rapide" "$T"/grand_base.jpg "$T"/grand_prog.jpg "$T"/s420_5.jpg "$T"/prog_5.jpg > "$T/durees.txt"
python3 -I - "$T" <<'PY'
import sys, os, io, numpy as np
from PIL import Image
T = sys.argv[1]; ko = 0
def rvb(f, w, h): return np.fromfile(f, np.uint8).reshape(h, w, 3).astype(int)
def echec(*m):
    global ko; ko += 1; print('ÉCHEC :', *m)
vus = 0
for l in open(T + '/sortie.txt'):
    p = l.split()
    if len(p) < 3: echec('illisible', l.strip()); continue
    f, w, h, w8, h8 = p[0], int(p[1]), int(p[2]), int(p[3]), int(p[4]); iw, ih = int(p[9]), int(p[10])
    nom = os.path.basename(f)
    if (w8, h8) != ((w + 7) // 8, (h + 7) // 8): echec(nom, 'taille au 1/8', w8, h8)
    plein = rvb(f + '.plein.rvb', w, h); huit = rvb(f + '.huit.rvb', w8, h8)
    bw, bh = w // 8, h // 8                       # blocs entiers seulement
    moy = plein[:bh * 8, :bw * 8].reshape(bh, 8, bw, 8, 3).mean(axis=(1, 3))
    lum = lambda a: a[..., 0] * 0.299 + a[..., 1] * 0.587 + a[..., 2] * 0.114
    d = np.abs(lum(huit[:bh, :bw]) - lum(moy))    # luminance : la moyenne du bloc, à l'arrondi près, pour tous
    if d.mean() > 0.8 or np.percentile(d, 99.5) > 3: echec(nom, 'luminance contre moyenne de bloc : écart moyen', round(d.mean(), 2), 'p99,5', np.percentile(d, 99.5))
    if nom.startswith(('s444', 'gris')):         # sans sous-échantillonnage : les couleurs aussi
        d = np.abs(huit[:bh, :bw] - moy)
        if d.mean() > 0.8 or np.percentile(d, 99.5) > 3: echec(nom, 'moyenne de bloc : écart moyen', round(d.mean(), 2), 'p99,5', np.percentile(d, 99.5))
    # (couleurs sous-échantillonnées, 4:2:0, 4:2:2 : au 1/8, une valeur par bloc de 16 px, interpolée :
    #  le détail de couleur plus fin que 16 px se perd ; sans effet mesurable sur l'icône, voir plus bas)
    ref = Image.open(f); ref.draft('RGB', (max(1, w // 8), max(1, h // 8))); ref = np.asarray(ref.convert('RGB')).astype(int)   # libjpeg 1/8
    if ref.shape[:2] != (h8, w8): echec(nom, 'libjpeg rend', ref.shape)
    else:
        e = np.abs(lum(huit) - lum(ref))
        if e.mean() > 1.0 or np.percentile(e, 99) > 4: echec(nom, 'luminance contre libjpeg 1/8 : moyen', round(e.mean(), 2), 'p99', np.percentile(e, 99))
    grand = max(w, h)
    if (iw, ih) != ((w8, h8) if grand >= 1024 else (w, h)): echec(nom, 'cv_decode_icone : 1/8 dès 1024 px seulement', iw, ih)
    i1 = np.fromfile(f + '.icone1', np.uint8).astype(int); i8 = np.fromfile(f + '.icone8', np.uint8).astype(int)
    di = np.abs(i1 - i8)
    if grand >= 1024 and (di.mean() > 1.6 or np.percentile(di, 99) > 16):   # mesuré : 1,0 à 1,5 ; p99 9 à 13
        echec(nom, 'icône au 1/8 : écart moyen', round(di.mean(), 2), 'p99', np.percentile(di, 99))
    if grand < 1024 and di.max(): echec(nom, 'icône sous 1024 px : doit être celle du décodage entier')
    vus += 1
print(f"{vus} JPEG au 1/8 : moyennes des blocs, libjpeg 1/8, icônes : vérifiés")
for l in open(T + '/coupes.txt'):
    f, c, m, w8, h8 = l.split(); nom = os.path.basename(f)
    if m == 'ERREUR': echec(nom, c, 'coupé illisible'); continue
    c, m, w8, h8 = int(c), int(m), int(w8), int(h8)
    if not 0 <= m <= h8: echec(nom, c, 'coupure non vue au 1/8', m); continue
    tout = rvb(f + '.huit.rvb', w8, h8); part = rvb(f'{f}.{c}.huit.rvb', w8, h8)
    if nom.startswith('prog'):                   # sans le dernier bit du continu : à 1 ou 2 niveaux près
        if m and np.abs(part[:m] - tout[:m]).mean() > 2: echec(nom, c, 'lignes d\'avant (progressif)')
    elif m and (part[:m] != tout[:m]).any(): echec(nom, c, 'lignes d\'avant la coupure fausses au 1/8')
print('JPEG coupés au 1/8 :', sum(1 for _ in open(T + '/coupes.txt')), 'cas')
print('durées (ms, -O2)         décodage entier  au 1/8   icône entière  icône au 1/8')
for l in open(T + '/durees.txt'):
    p = l.split(); nom = os.path.basename(p[0])
    t1, t8, i1, i8 = map(float, p[5:9])
    print(f'  {nom:22s} {p[1]}x{p[2]:5s} {t1:8.1f} {t8:8.1f} {i1:12.1f} {i8:12.1f}   x{i1 / i8:.1f}')
    if nom.startswith('grand') and not i8 * 1.5 < i1: echec(nom, 'icône au 1/8 pas plus rapide')
import subprocess, resource
def pic(mode, f):                                  # mémoire maximale d'un processus qui ne fait que ce décodage
    r = subprocess.run(['python3', '-I', '-c', 'import subprocess, resource, sys; subprocess.run(sys.argv[1:], check=True, '
                        'stdout=subprocess.DEVNULL); print(resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss)',
                        T + '/rapide', '-m', mode, f], capture_output=True, text=True, check=True)
    return int(r.stdout) / 1024
base = pic('1', f'{T}/gris_0.jpg')                  # le processus lui-même, presque sans image
for f in ('grand_base', 'grand_prog'):
    m1, m8 = pic('1', f'{T}/{f}.jpg') - base, pic('8', f'{T}/{f}.jpg') - base
    print(f'  mémoire pour {f} (4000 x 3000, fichier de {os.path.getsize(f"{T}/{f}.jpg") / 1e6:.1f} Mo compris) :'
          f' entier {m1:.0f} Mo, au 1/8 {"moins de 1" if m8 < 1 else f"{m8:.1f}"} Mo')
    if not m8 * 5 < m1: echec(f, 'mémoire au 1/8 pas plus petite')
print('TOUT EST BON' if not ko else f'{ko} ÉCHEC(S)')
sys.exit(1 if ko else 0)
PY
