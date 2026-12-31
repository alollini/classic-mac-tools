#!/bin/bash
# construire.sh <dossier de sortie> : PlumeWeb.bin (MacBinary), avec l'image ghcr.io/autc04/retro68 (dockerd en marche).
# Rien d'Apple (31 déc. 2026) : commun/entetes_libres et commun/ot_libre.c. Dans third_party/ : libwebp, certainly et sa retouche, stb, altivec (README.md).
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd)
docker run --rm --network none -v "$ici:/depot:ro" -v "$s:/out" ghcr.io/autc04/retro68 bash -c '
  cmake -S /depot/plumeweb -B /tmp/b -DLIBRE=ON -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake -DCMAKE_BUILD_TYPE=Release > /tmp/cmake.log 2>&1 || { cat /tmp/cmake.log; exit 1; }
  make -k -C /tmp/b -j8 PlumeWeb_APPL > /tmp/make.log 2>&1 || { grep -E "error|undefined" -A3 /tmp/make.log | head -${LIGNES:-90}; exit 1; }
  grep -E "(plumeweb|commun).*warning" /tmp/make.log | head; cp /tmp/b/PlumeWeb.bin /out/; cp /tmp/b/PlumeWeb.pef /out/ 2>/dev/null || true'
ls -l "$s"
