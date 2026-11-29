#!/bin/bash
# cv_icone_mac.c (pose de l'icône) sur un File Manager simulé, sous AddressSanitizer.
# Usage, depuis atelier/iconizer : bash tests/fourche.sh
set -eu
R=$(cd .. && pwd); T=$(mktemp -d)
gcc -std=c99 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-parameter \
    -Itests/stub -I"$R/commun" -o "$T/fourche_test" \
    tests/fourche_test.c "$R/commun/cv_icone_mac.c" "$R/commun/cv_icone.c" -lm
"$T/fourche_test"
rm -rf "$T"
