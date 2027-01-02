#!/bin/bash
# construire.sh <dossier de sortie> : UX fixer dN.sit, avec l'image ghcr.io/autc04/retro68 (dockerd en marche).
# Le code (deux fragments PowerPC, deux débuts 68k) est compilé dans l'image ; faire_tdb.py l'assemble ici (Pillow, numpy).
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); s=$(mkdir -p "$1" && cd "$1" && pwd)
v=$(sed -n "s/^VERSION = '\(d[0-9]*\)'.*/\1/p" "$ici/ux-fixer/outils/faire_tdb.py")
docker run --rm --network none -v "$ici:/depot:ro" -v "$s:/out" ghcr.io/autc04/retro68 bash -c '
  cmake -S /depot/ux-fixer -B /tmp/ux -DCMAKE_TOOLCHAIN_FILE=/Retro68-build/toolchain/powerpc-apple-macos/cmake/retroppc.toolchain.cmake > /tmp/cmake.log || { cat /tmp/cmake.log; exit 1; }
  touch /tmp/ux/apercus; cd /tmp/ux; make -f CMakeFiles/paquet.dir/build.make init68.bin panneau68.bin > /tmp/make.log 2>&1 && make init panneau >> /tmp/make.log 2>&1 &&
  make -f CMakeFiles/paquet.dir/build.make init.pef panneau.pef >> /tmp/make.log 2>&1 || { tail -40 /tmp/make.log; exit 1; }
  grep warning /tmp/make.log; cp init init.pef panneau.pef init68.bin panneau68.bin init68.o panneau68.o /out/'
python3 -I "$ici/ux-fixer/outils/faire_tdb.py" "$s/init.pef" "$s/panneau.pef" "$s/init68.bin" "$s/panneau68.bin" "$s/UX fixer $v.sit" --fourche "$s/UXfixer.rsrc" --apercus "$s/apercus"
# L'essai en images se passe sur CE tirage-ci : le 29 déc., une retouche faite après lui avait effacé la croix rouge sans qu'on le voie
if [ -n "$EXECUTOR" ] && [ -f "$MONTRE" ]; then python3 "$ici/ux-fixer/tests/essai_montre.py" "$MONTRE" "$s/UXfixer.rsrc" "$s/photos"
else echo "PAS ESSAYÉ : tests/essai_montre.py (EXECUTOR=…, MONTRE=<Montre68k.bin>)"; fi
