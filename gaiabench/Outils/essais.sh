#!/bin/bash
# essais.sh : les bancs courts de GaiaBench, deux minutes en tout (ceux de GitHub). Finit par « GaiaBench : BON ».
#   apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user ; bash gaiabench/Outils/essais.sh
# Avant de livrer : aussi essai_enchainement.py en entier (PowerPC, 10 min) et avec « 68k » (6 min), et essai_executor.py.
set -e
cd "$(dirname "$0")/.."; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
echo "-- trois images du petit monde sur un 68040 : les empreintes du vrai G4"
m68k-linux-gnu-gcc -static -O2 -m68040 -ffp-contract=off -fcall-used-fp2 -fcall-used-fp3 -fno-caller-saves -w -IPortable Outils/essai_image.c Outils/monde/pont.c Portable/monde.c Portable/noyau.c Portable/maths.c -o "$t/image" -lm
qemu-m68k -cpu m68040 "$t/image" Portable/Monde.bin 1 | tee "$t/image.txt"
for e in aaa6bb18 92d7c7a4 f3d4fc30; do grep -q "$e" "$t/image.txt" || { echo "FAUX : empreinte $e absente"; exit 1; }; done
echo "-- le banc graphique : DrawSprocket coupe la fenêtre, on la refait ; une fonction qui plante"
gcc -g -O1 -fsanitize=address,undefined -w -IPortable -IPortable/mac9 Outils/essai_banc_graphique.c Portable/noyau.c Portable/maths.c -o "$t/gfx" -lm
for a in "1920 1200" "640 480 g" "1024 768 x - DSpStartup"; do ASAN_OPTIONS=detect_leaks=0 "$t/gfx" $a > "$t/gfx.txt" 2>&1 || { tail -20 "$t/gfx.txt"; echo "FAUX : $a"; exit 1; }; done
echo "-- la reprise après un plantage"
python3 -I Outils/essai_etats.py | tail -1 | grep BON
python3 -I Outils/essai_reprise.py | tail -1 | grep BON
echo "-- GaiaBench_68k d'un bout à l'autre, avec et sans coprocesseur"
python3 -I Outils/essai_enchainement.py 68k tout "sans coprocesseur" | tail -1 | grep BON
echo "GaiaBench : BON"
