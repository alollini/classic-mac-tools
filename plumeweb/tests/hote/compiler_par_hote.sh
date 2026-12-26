#!/bin/sh
# Le chargeur de PlumeWeb pour Linux, relié au module ../commun/hote_web (libcurl) par la
# porte 'SSSh', comme dans ShapeShiftShaver. usage : tests/hote/compiler_par_hote.sh <sortie> [options gcc]
set -e
cd "$(dirname "$0")/../.."
S=$1; shift; C=../third_party/certainly; WB=../commun/web; H=../commun/hote_web
[ -f /tmp/plume_hote/commun.a ] || tests/hote/compiler.sh /tmp/plume_hote/page_test
gcc -std=gnu99 -g -O1 -fsanitize=address,undefined -Wall -Wno-unused-parameter -DPAR_HOTE -DNAV_TEMOIN "$@" \
    -Itests/hote -I$WB -I../commun -I$C/include -I$C/src -o "$S" tests/page_test.c tests/hote/par_hote.c ../commun/reseau.c \
    $H/hw_commun.c $H/hw_curl.c $H/essais/porte_essai.c \
    $WB/nav_net.c $WB/nav_page.c src/nav_onglet.c $WB/nav_interne.c $WB/nav_html.c $WB/nav_css.c $WB/nav_doc.c $WB/nav_mise.c $WB/nav_url.c $WB/nav_gzip.c \
    ../plume/src/texte.c /tmp/plume_hote/commun.a -lm -ldl -lpthread
