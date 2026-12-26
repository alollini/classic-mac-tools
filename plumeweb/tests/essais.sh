#!/bin/bash
# Essais de PlumeWeb sous Linux, sans réseau, avec AddressSanitizer : titres et noms de
# fichiers ; formulaires, recherche, planches d'images ; puis pages, onglets et réponses
# abîmés au hasard (60 000 tours, toujours les mêmes : le résultat ne dépend pas de la machine).
# Usage : bash plumeweb/tests/essais.sh [autre nombre de tours, « 900000t », ou de secondes]
set -eu
cd "$(dirname "$0")/../.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
W=commun/web
O="-std=gnu99 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused-parameter -I$W -Icommun"
gcc $O plumeweb/tests/noms_test.c $W/nav_url.c $W/nav_html.c $W/nav_doc.c $W/nav_css.c -o "$T/noms"
"$T/noms"
gcc $O plumeweb/tests/recherche_test.c $W/nav_interne.c $W/nav_url.c $W/nav_html.c $W/nav_doc.c $W/nav_css.c plume/src/texte.c -o "$T/recherche"
"$T/recherche"
F=$PWD/plume/tests/web
sh plumeweb/tests/fuzz.sh "${1:-60000t}" 2026 "$F"/*.html "$F"/*.xml "$F"/*.json
echo "PlumeWeb : TOUT EST BON"
