#!/bin/bash
# Plume par l'ordinateur hôte, sous Linux : requete.c et le module ../commun/hote_web dans
# un seul programme, contre le serveur piégé du module. Usage, depuis plume/ :
#   bash tests/hote.sh [reseau]      (reseau : aussi le vrai Web et l'API, avec une fausse clé)
set -eu
R=..; H=$R/commun/hote_web; C=$R/third_party/certainly; T=$(mktemp -d); S=
trap '[ -n "$S" ] && kill $S 2>/dev/null; rm -rf "$T"' EXIT
for n in inconnu perime; do openssl req -x509 -newkey rsa:2048 -nodes -keyout $T/$n.cle -out $T/$n.pem -subj "/CN=127.0.0.1" -days 30 >/dev/null 2>&1; done
gcc -std=gnu99 -O1 -g -fsanitize=address,undefined -Wall -Wno-unused-parameter -DHW_ESSAIS -DHW_DELAI=2 -DHW_DELAI_REPONSE=4 \
    -Itests/stub -Isrc -I$R/commun -I$C/examples/postman -o $T/hote tests/test_hote.c src/requete.c src/texte.c $R/commun/reseau.c tests/stub/cv_mem_stub.c \
    $C/examples/postman/http.c $H/hw_commun.c $H/hw_curl.c $H/essais/porte_essai.c -ldl -lpthread
python3 -I $H/essais/serveur.py $T > $T/ports & S=$!
for i in 1 2 3 4 5 6 7 8 9 10; do grep -q PRET $T/ports && break; sleep .3; done
read -r _ P Q _ < $T/ports
$T/hote $P $Q "$@"
