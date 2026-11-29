#!/bin/bash
# Onglet Web sous Linux, avec AddressSanitizer : web_doc.c sur des pages
# types, puis coupées ou abîmées (aucun plantage admis) ; puis web.c avec une
# boîte à outils et un réseau simulés (chemins, historique, redirections).
# Usage, depuis atelier/plume : bash tests/web.sh
set -eu
R=..; T=$(mktemp -d)        # chemins relatifs : le dossier des sources a des espaces dans son nom
O="-std=gnu99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-unused-parameter"
I="-Itests/stub -Isrc -I$R/commun -I$R/third_party/jsmn"
S="src/web_doc.c src/texte.c src/api.c src/format.c tests/stub/cv_mem_stub.c"
gcc $O $I tests/test_web.c $S -o $T/web
gcc $O $I tests/fuzz_web.c $S -o $T/fuzz
gcc $O -Wno-multichar -Itests/stub_img $I tests/test_web_mac.c $S -o $T/onglet
$T/web tests/web
$T/fuzz tests/web
ASAN_OPTIONS=detect_leaks=1 $T/onglet tests/web
# requete.c : en-têtes de réponse (redirections, type), code TLS d'un échec
C=$R/third_party/certainly
gcc $O -w $I -I$C/examples/postman tests/test_requete.c src/requete.c $S $C/examples/postman/http.c -o $T/req
$T/req | tail -1
rm -rf "$T"
