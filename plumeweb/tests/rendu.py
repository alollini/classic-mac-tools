# rendu.py - mesure les polices (polices.bin) ou dessine la sortie de mise_test en PNG
import sys, struct
from PIL import Image, ImageDraw, ImageFont
B = '/usr/share/fonts/truetype/dejavu/'
CORPS = {9: (9, 9, 12, 14), 10: (10, 9, 12, 14), 12: (12, 10, 14, 18), 14: (14, 12, 18, 24)}; MONO = {9: 9, 10: 9, 12: 10, 14: 12}
def police(k, t):
    if k == 32: return ImageFont.truetype(B + 'DejaVuSansCondensed-Bold.ttf', 12)
    mono, c, g = k & 16, (k >> 2) & 3, k & 2
    corps = MONO[t] if mono and c < 2 else CORPS[t][c]
    return ImageFont.truetype(B + ('DejaVuSansMono' if mono else 'DejaVuSansCondensed') + ('-Bold' if g else '') + '.ttf', corps + (0 if mono else 1))
def mesurer(t, sortie):
    o = struct.pack('<h', t)
    for k in range(33):
        f = police(k, t); w = bytes(min(255, round(f.getlength(bytes([i]).decode('mac_roman')))) if i >= 32 else 0 for i in range(256))
        a, d = f.getmetrics(); o += w + struct.pack('<hhh', a, d, 1)
    open(sortie, 'wb').write(o)
def dessiner(t, entree, sortie, haut_max=1500):
    L = open(entree, 'rb').read().decode('utf-8', 'replace').split('\n'); w, h, pf = L[0].split(); w = int(w); h = int(h); h = min(h + 10, haut_max)
    im = Image.new('RGB', (w, max(h, 20)), '#' + pf); d = ImageDraw.Draw(im); P = {}
    for l in L[1:]:
        p = l.split(' ', 12)
        if len(p) < 13: continue
        enc, fo = p[11].split(',')
        g, x, y, lg, ht, ba, po, st, li, ex, nb = map(int, p[:11]); q = p[12]
        if y > h: continue
        if g == 9: d.rectangle((x, y, x + lg - 1, y + int(q) - 1), fill='#' + fo)
        if g == 1:
            f = P.setdefault(po, police(po, t)); s = bytes.fromhex(q).decode('mac_roman'); cx = x; b = 0; coul = '#' + enc if enc != '-' else (0, 0, 200) if li else (0, 0, 0)
            for c in s:
                d.text((cx + (ex * b // nb if nb else 0), y), c, font=f, fill=coul); cx += round(f.getlength(c)); b += c == ' '
            if li: d.line((x, y + ba + 1, x + lg - 1, y + ba + 1), fill=coul)
        elif g == 2:
            if lg: d.rectangle((x, y, x + lg - 1, y + ht - 1), fill=(225, 230, 240), outline=(150, 150, 170)); d.text((x + 3, y + 3), q[-28:], font=P.setdefault('i', ImageFont.truetype(B + 'DejaVuSansCondensed.ttf', 9)), fill=(110, 110, 130))
        elif g == 3: d.rounded_rectangle((x, y, x + lg - 1, y + ht - 1), 4, outline='black'); d.text((x + 8, y + 3), q[:40], font=P.setdefault('b', police(32, t)), fill='black')
        elif g == 4: d.ellipse((x, y + 4, x + 5, y + 9), fill='black')
        elif g == 5: d.text((x, y), q + '.', font=P.setdefault(0, police(0, t)), fill='black')
        elif g == 6: d.line((x, y, x + lg, y), fill=(130, 130, 130))
        elif g == 7: d.rectangle((x, y, x + 1, y + ht), fill=(170, 170, 170))
        elif g == 8: d.line((x, y, x + lg, y), fill=(200, 200, 200))
    im.save(sortie)
if __name__ == '__main__':
    if sys.argv[1] == 'polices': mesurer(int(sys.argv[2]), sys.argv[3])
    else: dessiner(int(sys.argv[2]), sys.argv[3], sys.argv[4], int(sys.argv[5]) if len(sys.argv) > 5 else 1500)
