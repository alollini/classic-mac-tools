#!/bin/sh
# Décodage des images pour les essais sous Linux : /tmp/plume_hote/commun.a, compilé une fois (ASAN)
[ -f /tmp/plume_hote/commun.a ] && exit 0
cd "$(dirname "$0")/../.." || exit 1
R=$(cd .. && pwd); W=$R/third_party/libwebp
S=$(python3 -I - "$W" <<'PY'
import re, sys
m = open(sys.argv[1] + '/makefile.unix').read()
for g in ('DEC_OBJS', 'DSP_DEC_OBJS', 'UTILS_DEC_OBJS', 'DEMUX_OBJS'):
    b = re.search(g + r' = \\\n((?:[^\n]*\\\n)*)', m).group(1)
    print(' '.join(x.replace('.o', '.c') for x in re.findall(r'src/[a-z_/0-9]+\.o', b)))
PY
)
mkdir -p /tmp/plume_hote && cd /tmp/plume_hote && rm -f ./*.o || exit 1
for f in $S; do echo "$W/$f"; done > sources; echo "$R/commun/cv_core.c" >> sources; echo "$R/commun/cv_jpeg.c" >> sources
xargs -P "$(nproc)" -I{} sh -c 'gcc -std=gnu99 -O2 -g -w -fsanitize=address -DCV_AVEC_GIF -DCV_MEM_EXTERNE "-I$2/commun" "-I$2/third_party/stb" "-I$1" "-I$1/src" \
    -c "$3" -o "o$(echo "$3" | tr -c "A-Za-z0-9\n" _).o"' _ "$W" "$R" {} < sources || exit 1
ar rcs commun.a ./*.o
