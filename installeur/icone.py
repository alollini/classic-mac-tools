#!/usr/bin/env python3
# icone.py SORTIE.r [APERCU.png] : l'icône de l'installeur, 32 x 32 et 16 x 16, dessinée
# point par point avec les couleurs de la table de Mac OS : une caisse ouverte, et une
# flèche verte qui en descend vers le disque. GPL 2 ou suivante (d'après nettoyeur/icon.py).
import sys
from PIL import Image, ImageDraw
def dessin(grand):
    n = 32 if grand else 16
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    trait, face, clair, ombre = '#333333', '#cccccc', '#ffffff', '#999999'
    vert, vert_clair, vert_fonce = '#339933', '#99cc66', '#003300'
    if grand:
        d.rectangle([3, 15, 28, 28], fill=face, outline=trait)              # la caisse
        d.line([(4, 16), (27, 16)], fill=clair); d.line([(4, 16), (4, 27)], fill=clair)
        d.line([(5, 27), (27, 27)], fill=ombre); d.line([(27, 17), (27, 27)], fill=ombre)
        d.polygon([(3, 15), (0, 11), (11, 11), (14, 15)], fill=face, outline=trait); d.line([(3, 12), (10, 12)], fill=clair)
        d.polygon([(28, 15), (31, 11), (20, 11), (17, 15)], fill=face, outline=trait); d.line([(21, 12), (28, 12)], fill=clair)
        d.line([(5, 29), (29, 29)], fill=ombre); d.line([(29, 17), (29, 29)], fill=ombre)
        d.polygon([(12, 1), (19, 1), (19, 13), (25, 13), (16, 23), (15, 23), (6, 13), (12, 13)], fill=vert, outline=vert_fonce)
        d.line([(13, 2), (13, 13)], fill=vert_clair); d.line([(9, 14), (15, 21)], fill=vert_clair)
    else:
        d.rectangle([1, 7, 14, 14], fill=face, outline=trait); d.line([(2, 8), (13, 8)], fill=clair); d.line([(2, 13), (13, 13)], fill=ombre)
        d.polygon([(6, 0), (9, 0), (9, 6), (12, 6), (8, 11), (7, 11), (3, 6), (6, 6)], fill=vert, outline=vert_fonce)
    return im
def rang(p):        # la 'clut' 8 de Mac OS : le cube 6 x 6 x 6 à l'envers, puis les gris
    r, g, b = p[:3]
    if (r, g, b) == (0, 0, 0): return 255
    assert not (r % 51 or g % 51 or b % 51), p
    return (5 - r // 51) * 36 + (5 - g // 51) * 6 + 5 - b // 51
def hexa(b): return '\n'.join('\t$"%s"' % b[i:i + 16].hex().upper() for i in range(0, len(b), 16))
def res(im, un, huit):
    n = im.size[0]; px = im.load(); bits = bytearray(); masque = bytearray(); coul = bytearray()
    for y in range(n):
        for x in range(0, n, 8):
            k = m = 0
            for i in range(8):
                p = px[x + i, y]; k = k << 1 | (p[3] > 0 and sum(p[:3]) < 330); m = m << 1 | (p[3] > 0)
            bits.append(k); masque.append(m)
        for x in range(n): coul.append(rang(px[x, y]) if px[x, y][3] else 0)
    return "data '%s' (128) {\n%s\n};\n" % (un, hexa(bytes(bits + masque))) + "data '%s' (128) {\n%s\n};\n" % (huit, hexa(bytes(coul)))
a, b = dessin(True), dessin(False)
open(sys.argv[1], 'w').write("/* L'icone : faite par icone.py, pas a la main */\n" + res(a, 'ICN#', 'icl8') + res(b, 'ics#', 'ics8'))
if len(sys.argv) > 2:
    s = Image.new('RGB', (620, 410), '#dddddd')
    for im, x, k in ((a, 12, 12), (b, 408, 12), (a, 408, 1), (b, 460, 1)):
        q = im.resize((im.size[0] * k, im.size[1] * k), Image.NEAREST); s.paste(q, (x, 12 if k > 1 else 260), q)
    s.save(sys.argv[2])
