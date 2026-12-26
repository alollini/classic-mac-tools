#!/bin/sh
# Compile le chargeur complet pour Linux (ASAN, UBSAN). usage : tests/hote/compiler.sh <sortie> [options gcc]
cd "$(dirname "$0")/../.." || exit 1
S=$1; shift
W=../third_party/libwebp
WB=../commun/web
WEBP=$(python3 -I - "$W" <<'PY'
import re, sys
m = open(sys.argv[1] + '/makefile.unix').read()
for g in ('DEC_OBJS', 'DSP_DEC_OBJS', 'UTILS_DEC_OBJS', 'DEMUX_OBJS'):
    b = re.search(g + r' = \\\n((?:[^\n]*\\\n)*)', m).group(1)
    print(' '.join(sys.argv[1] + '/' + x.replace('.o', '.c') for x in re.findall(r'src/[a-z_/0-9]+\.o', b)))
PY
)
I="-Itests/hote -I$WB -I../commun -I../third_party/certainly/include -I../third_party/certainly/src -I../third_party/stb -I$W -I$W/src"
mkdir -p /tmp/plume_hote
if [ ! -f /tmp/plume_hote/commun.a ]; then      # images : compilées une fois
    (cd /tmp/plume_hote && for f in $WEBP ../commun/cv_core.c ../commun/cv_jpeg.c; do gcc -std=gnu99 -O2 -g -w -fsanitize=address -DCV_AVEC_GIF -DCV_MEM_EXTERNE $(echo $I | sed "s#-I#-I$OLDPWD/#g") -c "$OLDPWD/$f" -o "o$(echo $f | tr / _).o" || exit 1; done; ar rcs commun.a *.o)
fi
gcc -std=gnu99 -g -O1 -fsanitize=address,undefined -DNAV_TEMOIN -Wall -Wno-unused-parameter $I "$@" -o "$S" tests/page_test.c tests/hote/reseau_hote.c \
    $WB/nav_net.c $WB/nav_page.c src/nav_onglet.c $WB/nav_interne.c $WB/nav_html.c $WB/nav_css.c $WB/nav_doc.c $WB/nav_mise.c $WB/nav_url.c $WB/nav_gzip.c \
    ../plume/src/texte.c /tmp/plume_hote/commun.a -lssl -lcrypto -lm
