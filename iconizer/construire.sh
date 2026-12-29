#!/bin/bash
# construire.sh <dossier de sortie> [dossier de libwebp 1.6.0] : Iconizer.bin (MacBinary), avec l'image ghcr.io/autc04/retro68 (dockerd en marche).
# Rien d'Apple : les en-têtes sont ceux, libres, de l'image, et les quelques lignes qui leur manquent sont dans commun/entetes_libres.
#   git clone --depth 1 -b v1.6.0 https://github.com/webmproject/libwebp third_party/libwebp      (pas dans le dépôt)
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd); w=$(cd "${2:-$ici/third_party/libwebp}" && pwd)
docker run --rm --network none -v "$ici:/depot:ro" -v "$w:/libwebp:ro" -v "$s:/out" ghcr.io/autc04/retro68 bash -c '
  mkdir /tmp/d; cp -r /depot/iconizer /depot/commun /depot/third_party /tmp/d/; rm -rf /tmp/d/third_party/libwebp; cp -r /libwebp /tmp/d/third_party/libwebp
  cmake -S /tmp/d/iconizer -B /tmp/b -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_FLAGS=-I/tmp/d/commun/entetes_libres > /tmp/cmake.log || { cat /tmp/cmake.log; exit 1; }
  make -C /tmp/b -j4 Iconizer_APPL > /tmp/make.log 2>&1 || { grep -E "rror|warning" -A4 /tmp/make.log | tail -60; exit 1; }
  grep -E "iconizer.*warning" /tmp/make.log | head; cp /tmp/b/Iconizer.bin /tmp/b/Iconizer.pef /out/ 2>/dev/null || cp /tmp/b/Iconizer.bin /out/'
python3 -I "$ici/outils/porte68k.py" "$s/Iconizer.bin" "$s/Iconizer 68k.bin" "Iconizer needs a Power Macintosh (PowerPC processor) with Mac OS 9."
mv "$s/Iconizer 68k.bin" "$s/Iconizer.bin"; ls -l "$s/Iconizer.bin"
