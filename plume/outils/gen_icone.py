# Icône ICN# 32x32 de Plume : une bulle de dialogue avec deux lignes de texte.
import sys
W = 32
img = [[0]*W for _ in range(W)]; mask = [[0]*W for _ in range(W)]
def plein(x0, y0, x1, y1, m):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1): m[y][x] = 1
# bulle : rectangle aux coins arrondis de (2,3) à (29,22)
for y in range(3, 23):
    for x in range(2, 30):
        coin = (x in (2, 29) and y in (3, 22))
        if not coin:
            mask[y][x] = 1
            if y in (3, 22) or x in (2, 29): img[y][x] = 1
# queue de la bulle
for k in range(6):
    for x in range(8, 13 - k):
        y = 23 + k
        mask[y][x] = 1
        if x in (8, 12 - k) or k == 5: img[y][x] = 1
for x in range(9, 12): img[22][x] = 0
# deux lignes de « texte »
for x in list(range(6, 20)) + list(range(22, 26)): img[9][x] = img[10][x] = 1
for x in list(range(6, 13)) + list(range(15, 24)): img[15][x] = img[16][x] = 1
def hexa(m): return "".join("%08X" % int("".join(map(str, r)), 2) for r in m)
open(sys.argv[1], "w").write("resource 'ICN#' (128) {\n\t{\n\t\t$\"%s\",\n\t\t$\"%s\"\n\t}\n};\n" % (hexa(img), hexa(mask)))
for r in img: print("".join("#" if b else "." for b in r))
