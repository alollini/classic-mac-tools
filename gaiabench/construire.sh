#!/bin/bash
# construire.sh <dossier de sortie> : les deux GaiaBench, avec l'image ghcr.io/autc04/retro68 (dockerd en marche).
# Sort GaiaBench_Altivec.bin (PowerPC) et GaiaBench_68k.bin (68020 et plus ; images : 68040), en MacBinary : outils/faire_installeur.py et
# outils/paquet_sit.py les prennent tels quels. paquet_sonde.py corrige au passage une taille que MakePEF compte trop court (PowerPC seulement ;
# doc/, PLAN.txt 29.4) : le GaiaBench_Altivec.bin de Retro68 seul (dossier brut) ne se livre pas.
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd)
docker run --rm --network none -v "$ici:/depot:ro" -v "$s:/out" ghcr.io/autc04/retro68 bash -c '
  T=/Retro68-build/toolchain; which python3 >/dev/null || { echo "pas de python3 dans l image"; exit 1; }
  faire() {   # nom, dossier du source, fichier de chaîne
    cmake -S /depot/gaiabench/Portable/$2 -B /tmp/$1 -DCMAKE_TOOLCHAIN_FILE=$T/$3 -DRETRO68_ROOT=$T -DCMAKE_BUILD_TYPE=Release > /tmp/cmake.log || { cat /tmp/cmake.log; exit 1; }
    make -C /tmp/$1 -j2 $1_APPL > /tmp/make.log 2>&1 || { grep -vE "Building|Built|Generating" /tmp/make.log | tail -40; exit 1; }
    grep -E "warning|verifier.py :" /tmp/make.log | sort | uniq -c | head
  }
  faire GaiaBench_Altivec mac9 powerpc-apple-macos/cmake/retroppc.toolchain.cmake
  faire GaiaBench_68k mac68k m68k-apple-macos/cmake/retro68.toolchain.cmake
  mkdir -p /out/brut; cp /tmp/GaiaBench_Altivec/GaiaBench_Altivec.bin /tmp/GaiaBench_Altivec/GaiaBench_Altivec.xcoff /out/brut/; cp /tmp/GaiaBench_68k/GaiaBench_68k.bin /out/
  mkdir -p /out/brut/calculs; for f in noyau monde maths; do cp $(find /tmp/GaiaBench_68k/CMakeFiles -name $f.c.obj) /out/brut/calculs/$f.o; done'
bash "$ici/gaiabench/Outils/essai_objets68k.sh" "$s/brut/calculs"
python3 -I "$ici/gaiabench/Outils/paquet_sonde.py" "$s/brut/GaiaBench_Altivec.bin" - 41 "$s/GaiaBench_Altivec.bin" - "GaiaBench_Altivec"
python3 -I "$ici/outils/porte68k.py" "$s/GaiaBench_Altivec.bin" "$s/brut/porte.bin" "GaiaBench_Altivec needs a Power Macintosh. On this Mac, open GaiaBench_68k: it is beside it."
mv "$s/brut/porte.bin" "$s/GaiaBench_Altivec.bin"
for a in "Altivec PPC" "68k M68K"; do set -- $a      # chacune son icône : même créateur, le Finder les confondrait
  python3 -I "$ici/outils/icones_plateforme.py" --app $2 "$s/GaiaBench_$1.bin" "$s/brut/icone.bin"; mv "$s/brut/icone.bin" "$s/GaiaBench_$1.bin"; done
sha256sum "$s"/GaiaBench_*.bin
