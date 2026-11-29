#!/bin/bash
# Essais hors Mac de la chaîne du droplet :
#   0. référence : l'encodeur JPEG de stb_image_write (versions 1.0 à 1.2) ;
#   1. PC (x86) ; 2. PowerPC big-endian sous qemu-ppc, comme les G4/G5 ;
#   3. PowerPC avec AltiVec (qemu-ppc -cpu 7400) ;
#   4. allocateur Mac OS 9 (cv_mem_mac.c) sur un Memory Manager simulé,
#      avec beaucoup, peu (30 Mo), puis pas du tout de mémoire temporaire.
# Les sorties doivent être identiques octet pour octet, sans bloc perdu.
# Usage, depuis atelier/ : bash convertir-webp/tests/lancer.sh
set -eu
R=.; W=$R/third_party/libwebp; T=$(mktemp -d); E=convertir-webp/tests
python3 -I $E/gen_jeu.py $T/jeu
INC="-I$W -I$W/src -I$R/third_party/stb -I$R/commun"
SRC=$(cd $W && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
F="-O2 -ffp-contract=off"
WEBP=$(for s in $SRC; do echo $W/$s; done)
gcc $F -DCV_REFERENCE_STB $INC $E/chaine.c commun/cv_core.c commun/cv_jpeg.c $WEBP -lm -o $T/ref 2>/dev/null
gcc $F $INC $E/chaine.c commun/cv_core.c commun/cv_jpeg.c $WEBP -lm -o $T/pc 2>/dev/null
powerpc-linux-gnu-gcc $F -static $INC $E/chaine.c commun/cv_core.c commun/cv_jpeg.c $WEBP -lm -o $T/ppc 2>/dev/null
powerpc-linux-gnu-gcc $F -maltivec -DCV_AVEC_ALTIVEC $INC -c commun/cv_altivec.c -o $T/av.o 2>/dev/null
powerpc-linux-gnu-gcc $F -static -DCV_AVEC_ALTIVEC $INC $E/chaine.c commun/cv_core.c commun/cv_jpeg.c $T/av.o $WEBP -lm -o $T/ppc_av 2>/dev/null
mkdir -p $T/o; for s in $SRC; do o=$T/o/$(echo $s | tr / _).o
    if [ $s = src/utils/utils.c ]; then gcc $F $INC -Dmalloc=cv_mem_malloc -Dcalloc=cv_mem_calloc -Dfree=cv_mem_free -c $W/$s -o $o
    else gcc $F $INC -c $W/$s -o $o; fi; done
sed 's/^int main(/int principal(/' $E/chaine.c > $T/chaine_p.c
gcc $F -DCV_MEM_EXTERNE -I$E/mac_simule $INC $T/chaine_p.c $E/mac_simule/*.c commun/cv_core.c commun/cv_jpeg.c commun/cv_mem_mac.c $T/o/*.o -lm -o $T/mac 2>/dev/null
ko=0
for f in $T/jeu/*.webp; do b=$(basename $f .webp)
    $T/ref $f $T/$b.ref > /dev/null
    $T/pc $f $T/$b.pc > $T/$b.txt; qemu-ppc $T/ppc $f $T/$b.ppc > /dev/null
    CV_ALTIVEC=1 qemu-ppc -cpu 7400 $T/ppc_av $f $T/$b.av > /dev/null || { echo "ÉCHEC $b (AltiVec)"; ko=1; }
    for m in 2000 30 0; do $T/mac $f $T/$b.mac$m $m > /dev/null || { echo "ÉCHEC $b (temp $m Mo)"; ko=1; }; done
    if [ -f $T/$b.pc ]; then
        for v in ref ppc av mac2000 mac30 mac0; do [ ! -f $T/$b.$v ] || cmp -s $T/$b.pc $T/$b.$v || { echo "DIFFÉRENT $b ($v)"; ko=1; }; done
    fi
    printf "%-24s %s\n" $b "$(head -1 $T/$b.txt)"
done
rm -rf $T
[ $ko = 0 ] && echo "Tout est identique, aucun bloc perdu." || exit 1
