#!/bin/bash
# construire.sh <dossier de sortie> : GaiaBench pour PowerPC, avec l'image ghcr.io/autc04/retro68 (dockerd en marche).
# Sort GaiaBench.bin (MacBinary, à ouvrir tel quel dans SSS ou par StuffIt Expander). paquet_sonde.py corrige au passage une
# taille que MakePEF compte trop court (doc/, PLAN.txt 29.4) : le .bin de Retro68 seul ne se livre pas.
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd)
docker run --rm --network none -v "$ici:/depot:ro" -v "$s:/out" ghcr.io/autc04/retro68 bash -c '
  T=/Retro68-build/toolchain; which python3 >/dev/null || { echo "pas de python3 dans l image"; exit 1; }
  cmake -S /depot/gaiabench/Portable/mac9 -B /tmp/b -DCMAKE_TOOLCHAIN_FILE=$T/powerpc-apple-macos/cmake/retroppc.toolchain.cmake -DRETRO68_ROOT=$T -DCMAKE_BUILD_TYPE=Release > /tmp/cmake.log || { cat /tmp/cmake.log; exit 1; }
  make -C /tmp/b -j2 GaiaBench_APPL > /tmp/make.log 2>&1 || { tail -40 /tmp/make.log; exit 1; }
  grep -E "warning" /tmp/make.log | sort | uniq -c | head; cp /tmp/b/GaiaBench.bin /tmp/b/GaiaBench.xcoff /out/'
mkdir -p "$s/brut"; mv "$s/GaiaBench.bin" "$s/GaiaBench.xcoff" "$s/brut/"
python3 -I "$ici/gaiabench/Outils/paquet_sonde.py" "$s/brut/GaiaBench.bin" - 39 "$s/GaiaBench 39.bin" - "GaiaBench 39"
sha256sum "$s/GaiaBench 39.bin"
