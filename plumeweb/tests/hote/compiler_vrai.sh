#!/bin/sh
# Le chargeur pour Linux avec le vrai chiffrement du Mac (Certainly et BearSSL),
# comme dans l'application. usage : tests/hote/compiler_vrai.sh <sortie>
set -e
cd "$(dirname "$0")/../.."
S=$1; C=../third_party/certainly; T=/tmp/plume_tls; WB=../commun/web; mkdir -p $T/br
[ -f /tmp/plume_hote/commun.a ] || tests/hote/compiler.sh /tmp/plume_hote/page_test
if [ ! -f $T/libbearssl.a ]; then
    find $C/bearssl/src -name '*.c' | xargs -P 4 -I{} sh -c 'gcc -O2 -w -I'$C'/bearssl/inc -I'$C'/bearssl/src -c {} -o '$T'/br/$(echo {} | md5sum | cut -c1-16).o'
    ar rcs $T/libbearssl.a $T/br/*.o
fi
gcc -std=gnu99 -g -O1 -fsanitize=address,undefined -w -DVRAI_TLS -DCERTAINLY_X509_ORDRE -DCERTAINLY_SESSIONS=12 -DMACTLS_RECHERCHE -include Events.h -DNAV_TEMOIN \
    -Itests/hote -I$WB -I../commun -I$C/include -I$C/src -I$C/bearssl/inc -o "$S" \
    tests/page_test.c tests/hote/reseau_hote.c $C/src/certainly.c $WB/racines.c $WB/nav_x509.c $C/src/tls13_handshake.c $C/src/tls13_keysched.c $C/src/tls13_record.c \
    $WB/nav_net.c $WB/nav_page.c src/nav_onglet.c $WB/nav_interne.c $WB/nav_html.c $WB/nav_css.c $WB/nav_doc.c $WB/nav_mise.c $WB/nav_url.c $WB/nav_gzip.c \
    ../plume/src/texte.c /tmp/plume_hote/commun.a $T/libbearssl.a -lm
