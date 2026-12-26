#!/bin/sh
# Entrées abîmées au hasard sous ASAN et UBSAN. usage : tests/fuzz.sh <secondes> <graine> <fichiers...>
cd "$(dirname "$0")/.." || exit 1
[ -f /tmp/plume_hote/commun.a ] || tests/hote/compiler.sh /tmp/plume_hote/page_test || exit 1
gcc -std=gnu99 -g -O2 -fno-omit-frame-pointer -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -DNAV_TEMOIN -w -Itests/hote -I../commun/web -I../commun -I../third_party/certainly/include -I../third_party/certainly/src -I../third_party/stb \
    -o /tmp/plume_hote/fuzz tests/fuzz.c ../commun/web/nav_net.c ../commun/web/nav_page.c src/nav_onglet.c ../commun/web/nav_interne.c ../commun/web/nav_html.c ../commun/web/nav_css.c ../commun/web/nav_doc.c ../commun/web/nav_mise.c ../commun/web/nav_url.c ../commun/web/nav_gzip.c ../plume/src/texte.c /tmp/plume_hote/commun.a -lm || exit 1
exec /tmp/plume_hote/fuzz "$@"
