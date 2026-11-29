# Génère src/cv_macroman_tab.h depuis le codec mac_roman de Python
# (table Apple ROMAN.TXT) + la table de composition NFD -> MacRoman.
import unicodedata, sys
hi = [bytes([b]).decode('mac_roman') for b in range(0x80, 0x100)]
out = ["/* Généré par tools/gen_macroman.py - ne pas éditer à la main. */",
       "/* Unicode des octets MacRoman 0x80 a 0xFF */",
       "static const unsigned short cv_mr_hi[128] = {"]
for i in range(0, 128, 8):
    out.append("  " + ", ".join("0x%04X" % ord(c) for c in hi[i:i+8]) + ",")
out.append("};")
# composition : lettre de base + diacritique combinant -> octet MacRoman
comp = []
for i, c in enumerate(hi):
    d = unicodedata.normalize('NFD', c)
    if len(d) == 2 and ord(d[0]) < 0x80:
        comp.append((ord(d[0]), ord(d[1]), 0x80 + i))
out.append("/* base ASCII, diacritique combinant, octet MacRoman */")
out.append("static const unsigned short cv_mr_comp[%d][3] = {" % len(comp))
for a, b, m in comp:
    out.append("  {0x%02X, 0x%04X, 0x%02X}," % (a, b, m))
out.append("};")
open(sys.argv[1], "w").write("\n".join(out) + "\n")
print(len(comp), "compositions; 0xDB =", hi[0x5B], "; 0xF0 =", hex(ord(hi[0x70])))
