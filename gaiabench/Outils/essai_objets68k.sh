#!/bin/bash
# essai_objets68k.sh <dossier de noyau.o, monde.o, maths.o> : les vrais calculs de GaiaBench_68k, tels que Retro68 les a compilés, sur un 68040
# émulé (qemu) : trois images du petit monde, aux empreintes du vrai G4. construire.sh le lance ; faux : rien ne se livre.
# Pourquoi : le 29 déc., les bancs recompilaient ces sources avec un autre gcc, tout était juste, et l'application dessinait du noir chez Alex.
#   apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user
set -e
o=$(cd "$1" && pwd); cd "$(dirname "$0")/.."; t=$(mktemp -d); trap 'rm -f "$t"/*; rmdir "$t"' EXIT
command -v m68k-linux-gnu-gcc > /dev/null && command -v qemu-m68k > /dev/null || { echo "PAS ESSAYE : il manque m68k-linux-gnu-gcc ou qemu-m68k ; ne pas livrer"; exit 1; }
# d2, fp2 et fp3 : perdus à chaque appel sur un Mac, gardés sous Linux : le programme d'essai suit la règle du Mac
m68k-linux-gnu-gcc -static -O1 -m68040 -fcall-used-d2 -fcall-used-fp2 -fcall-used-fp3 -w -IPortable -Dpf_secondes=h_secondes Outils/essai_image.c Outils/monde/pont.c Portable/mac68k/texte68k.c "$o"/*.o -o "$t/image" -lm 2> "$t/lien.txt" || { cat "$t/lien.txt"; exit 1; }
qemu-m68k -cpu m68040 "$t/image" Portable/Monde.bin 1 > "$t/image.txt" || { cat "$t/image.txt"; exit 1; }
for e in aaa6bb18 92d7c7a4 f3d4fc30; do grep -q "$e" "$t/image.txt" || { cat "$t/image.txt"; echo "FAUX : empreinte $e absente ; le compilateur de Retro68 a mal traduit les calculs (Portable/mac68k/CMakeLists.txt)"; exit 1; }; done
echo "objets 68k de Retro68 : BON (trois images justes)"
