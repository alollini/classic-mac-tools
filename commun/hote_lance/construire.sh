#!/bin/bash
# construire.sh <dossier de sortie> : le lanceur, compilé (image ghcr.io/autc04/retro68, dockerd en marche), puis habillé de l'icône UNIX
# et mis en AppleDouble, comme le lisent les dossiers partagés des trois émulateurs : commun/hote_lance/poser/lanceur.appledouble
set -e
ici=$(cd "$(dirname "$0")" && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd)
docker run --rm --network none -v "$ici:/d:ro" -v "$s:/o" ghcr.io/autc04/retro68 bash -c '
  T=/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
  { cmake -S /d -B /tmp/b -DCMAKE_TOOLCHAIN_FILE=$T -DCMAKE_BUILD_TYPE=Release && make -C /tmp/b ; } > /tmp/log 2>&1 || { tail -40 /tmp/log; exit 1; }
  grep -A4 "warning:" /tmp/log; cp /tmp/b/Lanceur.bin /o/'
python3 -I "$ici/../../outils/lanceur.py" "$s/Lanceur.bin" "$ici/poser/lanceur.appledouble"
