#!/bin/bash
# Encodeur JPEG AltiVec : ce que fabrique vraiment le compilateur Mac, et le
# contrôle de démarrage. Usage, depuis atelier/iconizer : bash tests/encodeur.sh
#  1. Dans les objets Mac (Plume, Iconizer), aucune fusion vmrg* dont la
#     destination est aussi une source : l'émulateur de SheepShaver les
#     calcule faux (pixels à zéro, grille de points dans le JPEG).
#  2. Empreinte de l'image d'essai : PC, PowerPC, PowerPC + AltiVec (qemu G4).
#  3. Le code AltiVec d'avant la correction, rejoué avec le comportement de
#     SheepShaver (fusions fautives remplacées par leur résultat sous
#     l'émulateur : zéro) : le contrôle de démarrage doit le refuser.
set -eu
R=..; T=$(mktemp -d); OBJDUMP=${OBJDUMP:-powerpc-apple-macos-objdump}   # Retro68 : toolchain/bin dans le PATH
ko=0
for o in "$R"/build/iconizer/CMakeFiles/Iconizer.dir/*/*/*/commun/cv_altivec.c.obj \
         "$R"/build/plume/CMakeFiles/Plume.dir/*/*/*/commun/cv_altivec.c.obj; do
    [ -f "$o" ] || continue
    n=$($OBJDUMP -d "$o" | grep -c "vmrg" || true)
    a=$($OBJDUMP -d "$o" | awk '/vmrg/ { split($NF, r, ","); if (r[1] == r[2] || r[1] == r[3]) print }')
    if [ -n "$a" ]; then echo "FUSION RISQUÉE dans $o :"; echo "$a"; ko=1
    else echo "objet Mac $(echo "$o" | sed 's|.*/build/\([a-z]*\)/.*|\1|') : $n fusions, aucune destination = source"; fi
done
cat > $T/e.c <<'EOF'
#include <stdio.h>
#include <stdlib.h>
#include "cv_jpeg.h"
unsigned long cv_jpeg_empreinte_essai(void);
int main(void)
{
    int c;
    cv_altivec = getenv("CV_ALTIVEC") != NULL;
    printf("  empreinte %s 0x%08lX", cv_altivec ? "AltiVec" : "C      ", cv_jpeg_empreinte_essai());
    c = cv_jpeg_controler();
    printf("  contrôle : %s\n", c == 0 ? "juste" : c == 1 ? "AltiVec écarté" : "JPEG refusé");
    return 0;
}
EOF
F="-std=gnu99 -O2 -ffp-contract=off -I$R/commun -I$R/third_party/altivec"   # 7400 : objets AltiVec seuls
gcc -std=c99 -O2 -ffp-contract=off -I$R/commun $T/e.c $R/commun/cv_jpeg.c -o $T/pc
echo "PC :"; $T/pc
powerpc-linux-gnu-gcc $F -mcpu=7400 -maltivec -DCV_AVEC_ALTIVEC -c $R/commun/cv_altivec.c -o $T/av.o 2>/dev/null
powerpc-linux-gnu-gcc $F -static -DCV_AVEC_ALTIVEC $T/e.c $R/commun/cv_jpeg.c $T/av.o -o $T/ppc 2>/dev/null
echo "PowerPC (qemu) :"; qemu-ppc $T/ppc; CV_ALTIVEC=1 qemu-ppc -cpu 7400 $T/ppc
if [ -f tests/cv_altivec_avant_correction.c ]; then
    powerpc-linux-gnu-gcc $F -mcpu=7400 -maltivec -DCV_AVEC_ALTIVEC -c tests/cv_altivec_avant_correction.c -o $T/vieux.o 2>/dev/null
    python3 -I - $T/vieux.o <<'PY'
import sys, subprocess, re
o = sys.argv[1]
dis = subprocess.run(["powerpc-linux-gnu-objdump", "-d", o], capture_output=True, text=True).stdout
deb = int(re.search(r"\.text\s+\S+\s+\S+\s+\S+\s+(\S+)", subprocess.run(["powerpc-linux-gnu-objdump", "-h", o],
          capture_output=True, text=True).stdout).group(1), 16)
zero = set(int(m.group(1)) for m in re.finditer(r"vxor\s+v(\d+),v\1,v\1", dis))
b = bytearray(open(o, "rb").read()); n = 0
for m in re.finditer(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} ){4}\s*vmrgh[bhw]\s+v(\d+),v(\d+),v(\d+)", dis, re.M):
    off, d, a, s = int(m.group(1), 16), *map(int, m.group(2, 3, 4))
    if d == s and a in zero:                      # SheepShaver : résultat entièrement tiré de vA = 0
        b[deb + off:deb + off + 4] = ((4 << 26) | (d << 21) | (d << 16) | (d << 11) | 1220).to_bytes(4, "big"); n += 1
open(o, "wb").write(b)
print("  ancien code AltiVec : %d fusion(s) rejouée(s) comme sous SheepShaver" % n)
PY
    powerpc-linux-gnu-gcc $F -static -DCV_AVEC_ALTIVEC $T/e.c $R/commun/cv_jpeg.c $T/vieux.o -o $T/vieux 2>/dev/null
    echo "Ancien code, comportement de SheepShaver :"; CV_ALTIVEC=1 qemu-ppc -cpu 7400 $T/vieux
fi
rm -rf "$T"
[ $ko = 0 ] && echo "Encodeur : conforme" || { echo "Encodeur : ÉCHEC"; exit 1; }
