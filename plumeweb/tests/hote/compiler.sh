#!/bin/sh
# Compile le chargeur complet pour Linux (ASAN, UBSAN). usage : tests/hote/compiler.sh <sortie> [options gcc]
cd "$(dirname "$0")/../.." || exit 1
S=$1; shift
W=../third_party/libwebp
WB=../commun/web
I="-Itests/hote -I$WB -I../commun -I../third_party/certainly/include -I../third_party/certainly/src -I../third_party/stb -I$W -I$W/src"
sh tests/hote/commun.sh || exit 1
gcc -std=gnu99 -g -O1 -fsanitize=address,undefined -DNAV_TEMOIN -Wall -Wno-unused-parameter $I "$@" -o "$S" tests/page_test.c tests/hote/reseau_hote.c \
    $WB/nav_net.c $WB/nav_page.c $WB/nav_ff.c src/nav_onglet.c $WB/nav_interne.c $WB/nav_html.c $WB/nav_css.c $WB/nav_doc.c $WB/nav_mise.c $WB/nav_url.c $WB/nav_gzip.c \
    ../plume/src/texte.c /tmp/plume_hote/commun.a -lssl -lcrypto -lm
