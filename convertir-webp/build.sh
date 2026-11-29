#!/bin/bash
# Compile webpconv pour une cible : linux | macos-arm64 | macos-x86_64
# Usage : bash convertir-webp/build.sh <cible>   (depuis atelier/)
set -eu
CIBLE=$1
RACINE=$(cd "$(dirname "$0")/.." && pwd)        # atelier/ : commun/, third_party/
W=$RACINE/third_party/libwebp
ZIG="python3 -m ziglang cc"
case $CIBLE in
    linux)         CC="gcc" ;;
    linux-static)  CC="$ZIG -target x86_64-linux-musl -static" ;;
    macos-arm64)   CC="$ZIG -target aarch64-macos.11.0" ;;
    macos-x86_64)  CC="$ZIG -target x86_64-macos.10.13" ;;
    *) echo "cible inconnue"; exit 1 ;;
esac
OBJ=$RACINE/build/$CIBLE
mkdir -p "$OBJ"

# Décodeur libwebp seul (+ demux pour les animations et le profil ICC),
# liste reprise de makefile.unix : DEC_OBJS, DSP_DEC_OBJS, UTILS_DEC_OBJS, DEMUX_OBJS.
SRC=$(cd "$W" && sed -n '/^\(DEC\|DSP_DEC\|UTILS_DEC\|DEMUX\)_OBJS/,/^$/p' makefile.unix \
      | grep -o 'src/[a-z_/0-9]*\.o' | sed 's/\.o$/.c/')
CFLAGS="-O2 -ffp-contract=off -I$W -I$W/src -I$RACINE/third_party/stb -I$RACINE/commun"

objs=()
for s in $SRC; do
    o=$OBJ/$(echo "$s" | tr / _).o
    [ "$o" -nt "$W/$s" ] || $CC $CFLAGS -c "$W/$s" -o "$o"
    objs+=("$o")
done
$CC $CFLAGS -Wall -Wextra -Wno-unused-function -c "$RACINE/commun/cv_core.c" -o "$OBJ/cv_core.o"
$CC $CFLAGS -Wall -Wextra -c "$RACINE/commun/cv_jpeg.c" -o "$OBJ/cv_jpeg.o"
$CC $CFLAGS -Wall -Wextra -c "$RACINE/convertir-webp/webpconv_unix.c" -o "$OBJ/webpconv_unix.o"
$CC -O2 "$OBJ/cv_core.o" "$OBJ/cv_jpeg.o" "$OBJ/webpconv_unix.o" "${objs[@]}" -lm -o "$OBJ/webpconv"
ls -l "$OBJ/webpconv"
