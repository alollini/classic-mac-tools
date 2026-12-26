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
gcc $O -w $I -I$C/examples/postman tests/test_requete.c src/requete.c $R/commun/reseau.c $S $C/examples/postman/http.c -o $T/req
$T/req > $T/req.txt || { grep -B2 "ÉCHEC" $T/req.txt; exit 1; }   # 1.0d21 : tout échec compte (avant : tail -1, échecs cachés)
tail -1 $T/req.txt
# 1.0d21 : journal en ASCII pur (lu ailleurs en Latin-1) : la vraie fonction, extraite de journal.c
{ echo '#include <stdio.h>'; echo '#include <string.h>'; sed -n '/^static size_t utf8_vers_ascii/,/^}/p' src/journal.c
  cat <<'C'
int main(void)
{
    static const char *const cas[][2] = {
        { "Réponse incomplète : « liaison coupée » — 1,6 Mo… œuvre · 20 °C", "Reponse incomplete : \" liaison coupee \" - 1,6 Mo... oeuvre . 20 oC" },
        { "Ça, l’été ; Ægir ß ÿ\tfin", "Ca, l'ete ; AEgir ss y fin" },
        { "emoji \xF0\x9F\x9A\x80 coupé \xC3", "emoji ? coupe " } };
    unsigned char o[200];
    int k, e = 0;
    for (k = 0; k < 3; k++) {
        size_t n = utf8_vers_ascii(cas[k][0], strlen(cas[k][0]), o, sizeof o), i;
        o[n] = 0;
        for (i = 0; i < n; i++) if (o[i] >= 0x80 || o[i] < 0x20) e++;
        if (strcmp((char *)o, cas[k][1])) { printf("ÉCHEC : « %s » au lieu de « %s »\n", o, cas[k][1]); e++; }
    }
    printf(e ? "journal ASCII : %d ÉCHEC(S)\n" : "journal ASCII : TOUT EST BON\n", e);
    return e != 0;
}
C
} > $T/ascii.c
gcc $O -w $T/ascii.c -o $T/ascii && $T/ascii
rm -rf "$T"
