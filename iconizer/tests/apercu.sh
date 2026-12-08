#!/bin/bash
# Aperçus d'EPS (Iconizer d9) : PICT et TIFF décodés par cv_apercu.c,
# comparés à des fichiers faits par d'autres logiciels : PICT d'ImageMagick
# (palette, couleurs directes, JPEG QuickTime, noir et blanc) et de netpbm
# (ppmtopict) ; TIFF de Pillow (non compressés, PackBits, LZW, prédicteur ;
# RVB, gris, palette, 1 bit, RVBA) ; EPS de biconv.sh (epstool -t6p) et EPS
# DOS à TIFF RVBA brut comme l'EPT d'ImageMagick. PICT en bandes, à 144 dpi, version 1, 16 bits : faites ici
# d'après Inside Macintosh. Puis chaque fichier abîmé 1500 fois : aucun
# plantage (ASan, UBSan).
# Usage, depuis atelier/iconizer : bash tests/apercu.sh
#   (ImageMagick, netpbm, Ghostscript, epstool, Pillow, numpy)
set -eu
R=..; T=$(mktemp -d)
trap "${GARDER:+:} rm -rf \"$T\"" EXIT; ${GARDER:+echo "$T"}
W=$R/third_party/libwebp
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -DCV_AVEC_GIF \
    -I$R/commun -I$W -I$W/src -I$R/third_party/stb tests/apercu_test.c $R/commun/cv_apercu.c $R/commun/cv_core.c $R/commun/cv_jpeg.c $WEBP -lm -o "$T/ap"
python3 -I - "$T" <<'PY'
import sys, struct, numpy as np, subprocess as sp
from PIL import Image, ImageDraw
T = sys.argv[1]; rng = np.random.default_rng(4)
def eps_ps(im):                                # EPS en PostScript simple, fait ici (la politique d'ImageMagick
    w, h = im.size                             # d'Ubuntu interdit souvent d'en écrire) ; Ghostscript le dessine
    hx = np.asarray(im.convert('RGB')).tobytes().hex()
    lignes = '\n'.join(hx[i:i + 72] for i in range(0, len(hx), 72))
    return (f'%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 {w} {h}\n%%EndComments\n/pix {w * 3} string def\n'
            f'gsave {w} {h} scale {w} {h} 8 [{w} 0 0 -{h} 0 {h}] {{currentfile pix readhexstring pop}} false 3 colorimage\n'
            f'{lignes}\ngrestore showpage\n%%EOF\n').encode()
def eps_dos(ps, tif):                          # EPS DOS : en-tête C5 D0 D3 C6, PostScript, TIFF (comme l'EPT d'ImageMagick)
    return b'\xc5\xd0\xd3\xc6' + struct.pack('<6I', 30, len(ps), 0, 0, 30 + len(ps), len(tif)) + b'\xff\xff' + ps + tif
def photo(w, h):
    f = np.fft.fft2(rng.standard_normal((h, w, 3)), axes=(0, 1))
    fy = np.fft.fftfreq(h)[:, None, None]; fx = np.fft.fftfreq(w)[None, :, None]
    k = np.sqrt(fx**2 + fy**2); k[0, 0] = 1
    v = np.real(np.fft.ifft2(f / k**1.4, axes=(0, 1))); v = (v - v.min()) / (v.max() - v.min()) * 255
    im = Image.fromarray(v.astype(np.uint8)); d = ImageDraw.Draw(im)
    for _ in range(6):
        x, y, r = rng.integers(0, w), rng.integers(0, h), rng.integers(8, w // 4)
        d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(int(c) for c in rng.integers(0, 256, 3)))
    return im
for nom, (w, h) in (('a', (333, 251)), ('b', (700, 503))):
    im = photo(w, h); im.save(f'{T}/{nom}.png')
    sp.run(['convert', f'{T}/{nom}.png', '-colors', '200', f'pict:{T}/{nom}_pal.pict'], check=True)
    sp.run(['convert', f'{T}/{nom}.png', '-colors', '200', f'{T}/{nom}_pal_ref.png'], check=True)
    sp.run(['convert', f'{T}/{nom}.png', f'pict:{T}/{nom}_direct.pict'], check=True)
    sp.run(['convert', f'{T}/{nom}.png', '-compress', 'JPEG', '-quality', '90', f'pict:{T}/{nom}_jpeg.pict'], check=True)
    sp.run(['convert', f'{T}/{nom}.png', '-monochrome', f'pict:{T}/{nom}_mono.pict'], check=True)
    sp.run(['convert', f'{T}/{nom}.png', '-monochrome', f'{T}/{nom}_mono_ref.png'], check=True)
    sp.run(f'pngtopnm {T}/{nom}.png | pnmquant 256 > {T}/{nom}_q.ppm 2>/dev/null && ppmtopict {T}/{nom}_q.ppm > {T}/{nom}_netpbm.pict 2>/dev/null', shell=True, check=True)
    for f in ('pal', 'direct', 'jpeg', 'mono', 'netpbm'):       # ressource PICT = fichier sans ses 512 premiers octets
        d = open(f'{T}/{nom}_{f}.pict', 'rb').read()[512:]; open(f'{T}/{nom}_{f}.res', 'wb').write(d)
    for c in ('raw', 'packbits', 'tiff_lzw'):
        for m in ('RGB', 'L', 'P', '1', 'RGBA'):
            (im.quantize(64) if m == 'P' else im.convert(m)).save(f'{T}/{nom}_{c}_{m}.tif', compression=c)
    im.save(f'{T}/{nom}_pred.tif', compression='tiff_lzw', tiffinfo={317: 2})
    open(f'{T}/{nom}_base.eps', 'wb').write(eps_ps(im))                  # biconv.sh : epstool -t6p sur l'EPS
    sp.run(['epstool', '-t6p', f'{T}/{nom}_base.eps', f'{T}/{nom}_biconv.eps'], check=True, capture_output=True)
    im.convert('RGBA').save(f'{T}/{nom}_ept_tif.tif', compression='raw')   # comme ImageMagick EPT : RVBA brut
    open(f'{T}/{nom}_ept.eps', 'wb').write(eps_dos(eps_ps(im), open(f'{T}/{nom}_ept_tif.tif', 'rb').read()))

# PICT faites ici d'après Inside Macintosh : bandes, 144 dpi, version 1, 16 bits
# (les PICT JPEG d'ImageMagick ont, comme celles de Photoshop, une image de
# secours après le JPEG, pour un Mac sans QuickTime : sautée, comme le fait QuickTime)
def pb(row):                                   # PackBits : morceaux tels quels de 128 octets au plus
    o = b''
    for i in range(0, len(row), 128): c = row[i:i + 128]; o += bytes([len(c) - 1]) + c
    return o
def rangees(rows, rb):
    o = b''
    for r in rows:
        p = pb(r); o += (struct.pack('>H', len(p)) if rb > 250 else bytes([len(p)])) + p
    return o
def rect(t, l, b, r): return struct.pack('>4h', t, l, b, r)
def entete(t, l, b, r): return struct.pack('>H', 0) + rect(t, l, b, r) + b'\x00\x11\x02\xff' + b'\x0c\x00' + b'\xff\xfe\x00\x00' + b'\x00\x48\x00\x00' * 2 + rect(t, l, b, r) + b'\x00' * 4 + b'\x00\x1e'
def aligner(o): return o + (b'\x00' if len(o) % 2 else b'')
def bande8(ind, pal, top, dst):                # PackBitsRect 8 bits, bande de rangées [top, top + len(ind))
    h, w = ind.shape; rb = w + (w & 1)
    rows = [bytes(r) + (b'\x00' if w & 1 else b'') for r in ind]
    pm = struct.pack('>H', 0x8000 | rb) + rect(top, 0, top + h, w) + struct.pack('>hhIIIhhhhIII', 0, 0, 0, 0x480000, 0x480000, 0, 8, 1, 8, 0, 0, 0)
    ct = struct.pack('>IHH', 0, 0, len(pal) - 1) + b''.join(struct.pack('>4H', i, *(c * 257 for c in pal[i])) for i in range(len(pal)))
    return b'\x00\x98' + pm + ct + rect(top, 0, top + h, w) + dst + b'\x00\x00' + rangees(rows, rb)
q = Image.open(f'{T}/a.png').crop((0, 0, 332, 250)).quantize(100); ind = np.asarray(q); pal = np.asarray(q.getpalette()[:300]).reshape(100, 3)
h, w = ind.shape; m = (h // 4) * 2              # 332 x 250, coupure à 124 : moitiés exactes pour 144 dpi
o = entete(0, 0, h, w) + b'\x00\x01\x00\x0a' + rect(0, 0, h, w)
o = aligner(o + bande8(ind[:m], pal, 0, rect(0, 0, m, w))); o = aligner(o + bande8(ind[m:], pal, m, rect(m, 0, h, w))); o += b'\x00\xff'
open(f'{T}/bandes.res', 'wb').write(o); q.convert('RGB').save(f'{T}/bandes_ref.png')
fw, fh = w // 2, h // 2                         # 144 dpi : cadre en points (moitié), image entière
o = entete(0, 0, fh, fw) + b'\x00\x01\x00\x0a' + rect(0, 0, fh, fw)
o = aligner(o + bande8(ind[:m], pal, 0, rect(0, 0, m // 2, fw))); o = aligner(o + bande8(ind[m:], pal, m, rect(m // 2, 0, fh, fw))); o += b'\x00\xff'
open(f'{T}/dpi144.res', 'wb').write(o)
bits = (np.asarray(Image.open(f'{T}/a.png').convert('1')) == 0)            # version 1, carte de bits (1 : noir)
h, w = bits.shape; rb = ((w + 15) // 16) * 2; rows = [bytes(np.packbits(np.pad(r, (0, rb * 8 - w)))) for r in bits]
o = struct.pack('>H', 0) + rect(0, 0, h, w) + b'\x11\x01' + b'\x98' + struct.pack('>H', rb) + rect(0, 0, h, w) + rect(0, 0, h, w) + rect(0, 0, h, w) + b'\x00\x00' + rangees(rows, rb) + b'\xff'
open(f'{T}/v1.res', 'wb').write(o); Image.fromarray(((~bits) * 255).astype(np.uint8)).convert('RGB').save(f'{T}/v1_ref.png')
a = np.asarray(Image.open(f'{T}/a.png').convert('RGB')).astype(int) >> 3                       # 16 bits, compactage par mots
v = (a[..., 0] << 10) | (a[..., 1] << 5) | a[..., 2]; rb = w * 2
rows = [b''.join(struct.pack('>H', int(x)) for x in r) for r in v]
def pbm(row):                                  # PackBits par mots : 64 mots au plus par morceau
    o = b''
    for i in range(0, len(row), 128): c = row[i:i + 128]; o += bytes([len(c) // 2 - 1]) + c
    return o
pm = struct.pack('>I', 0xFF) + struct.pack('>H', 0x8000 | rb) + rect(0, 0, h, w) + struct.pack('>hhIIIhhhhIII', 0, 3, 0, 0x480000, 0x480000, 16, 16, 3, 5, 0, 0, 0)
data = b''.join((lambda p: (struct.pack('>H', len(p)) if rb > 250 else bytes([len(p)])) + p)(pbm(r)) for r in rows)
o = aligner(entete(0, 0, h, w) + b'\x00\x9a' + pm + rect(0, 0, h, w) + rect(0, 0, h, w) + b'\x00\x40' + data) + b'\x00\xff'
open(f'{T}/d16.res', 'wb').write(o)
c5 = lambda x: (x << 3) | (x >> 2); Image.fromarray(np.stack([c5(a[..., 0]), c5(a[..., 1]), c5(a[..., 2])], -1).astype(np.uint8)).save(f'{T}/d16_ref.png')
PY
python3 -I - "$T" <<'PY'
import sys, os, struct, subprocess as sp, numpy as np
from PIL import Image
T = sys.argv[1]; ko = 0; vus = 0
def dec(mode, f):
    r = sp.run([T + '/ap', mode, f, T + '/out.rvb'], capture_output=True, text=True)
    if r.returncode or 'REFUS' in r.stdout: return None, r.stdout + r.stderr
    d = open(T + '/out.rvb', 'rb').read(); l = d.index(b'\n'); w, h = map(int, d[:l].split())
    return np.frombuffer(d[l + 1:], np.uint8).reshape(h, w, 3).astype(int), ''
def ref(f): return np.asarray(Image.open(f).convert('RGB')).astype(int)
def verifier(nom, mode, f, attendu, moy=0.0, mx=0):
    if ' P ' in nom or 'palette' in nom or 'ept' in nom or 'netpbm' in nom or 'bandes' in nom or 'dpi' in nom:
        moy, mx = max(moy, 0.6), max(mx, 1)    # palettes : 8 -> 16 bits fait x256 (Pillow) ou x257 (Mac), à 1 niveau près
    global ko, vus
    a, err = dec(mode, f)
    if a is None: print('ÉCHEC :', nom, 'refusé', err.strip()[:200]); ko += 1; return
    if a.shape != attendu.shape: print('ÉCHEC :', nom, 'taille', a.shape, 'au lieu de', attendu.shape); ko += 1; return
    d = np.abs(a - attendu)
    if d.mean() > moy or d.max() > mx: print('ÉCHEC :', nom, 'écart moyen', round(d.mean(), 2), 'max', d.max()); ko += 1; return
    vus += 1
for n in ('a', 'b'):
    verifier(f'PICT palette ImageMagick ({n})', 'pict', f'{T}/{n}_pal.res', ref(f'{T}/{n}_pal_ref.png'))
    verifier(f'PICT couleurs directes ImageMagick ({n})', 'pict', f'{T}/{n}_direct.res', ref(f'{T}/{n}.png'))
    verifier(f'PICT JPEG QuickTime ImageMagick ({n})', 'pict', f'{T}/{n}_jpeg.res', ref(f'{T}/{n}.png'), moy=3.0, mx=80)
    verifier(f'PICT noir et blanc ImageMagick ({n})', 'pict', f'{T}/{n}_mono.res', ref(f'{T}/{n}_mono_ref.png'))
    verifier(f'PICT netpbm ({n})', 'pict', f'{T}/{n}_netpbm.res', ref(f'{T}/{n}_q.ppm'))
    for c in ('raw', 'packbits', 'tiff_lzw'):
        for m in ('RGB', 'L', 'P', '1', 'RGBA'):
            verifier(f'TIFF {c} {m} ({n})', 'tiff', f'{T}/{n}_{c}_{m}.tif', ref(f'{T}/{n}_{c}_{m}.tif'))
    verifier(f'TIFF LZW prédicteur 2 ({n})', 'tiff', f'{T}/{n}_pred.tif', ref(f'{T}/{n}_pred.tif'))
    for e in ('biconv', 'ept'):                # aperçu TIFF d'un EPS DOS, contre le même TIFF lu par Pillow
        dd = open(f'{T}/{n}_{e}.eps', 'rb').read(); off, lg = struct.unpack('<2I', dd[20:28])
        open(f'{T}/{n}_{e}.tif', 'wb').write(dd[off:off + lg])
        verifier(f'EPS {e} : aperçu TIFF ({n})', 'eps', f'{T}/{n}_{e}.eps', ref(f'{T}/{n}_{e}.tif'))
verifier('PICT en deux bandes', 'pict', f'{T}/bandes.res', ref(f'{T}/bandes_ref.png'))
verifier('PICT à 144 dpi (cadre en points, image entière gardée)', 'pict', f'{T}/dpi144.res', ref(f'{T}/bandes_ref.png'))
verifier('PICT version 1, carte de bits', 'pict', f'{T}/v1.res', ref(f'{T}/v1_ref.png'))
verifier('PICT 16 bits, compactage par mots', 'pict', f'{T}/d16.res', ref(f'{T}/d16_ref.png'))
a, err = dec('pict', f'{T}/a_base.eps')
if a is not None: print('ÉCHEC : du PostScript pris pour une PICT'); ko += 1
print(f'{vus} aperçus lus et justes')
for f, mode in (('a_pal.res', 'pict'), ('b_direct.res', 'pict'), ('a_jpeg.res', 'pict'), ('a_mono.res', 'pict'), ('b_netpbm.res', 'pict'),
                ('bandes.res', 'pict'), ('dpi144.res', 'pict'), ('v1.res', 'pict'), ('d16.res', 'pict'),
                ('a_tiff_lzw_RGB.tif', 'tiff'), ('a_packbits_P.tif', 'tiff'), ('a_pred.tif', 'tiff'), ('a_raw_1.tif', 'tiff'), ('a_biconv.eps', 'eps')):
    r = sp.run([T + '/ap', '-f', f'{T}/{f}', mode], capture_output=True, text=True)
    if r.returncode or 'ÉCHEC' in r.stdout: print('ÉCHEC : abîmé', f, r.stdout[-300:], r.stderr[-600:]); ko += 1
    else: print(' ', r.stdout.strip().replace(T + '/', ''))
print('TOUT EST BON' if not ko else f'{ko} ÉCHEC(S)')
sys.exit(1 if ko else 0)
PY
