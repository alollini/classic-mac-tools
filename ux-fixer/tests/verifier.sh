#!/bin/bash
# verifier.sh - essais de UX fixer sur Linux (sans Mac) :
#   1. réglages : format du fichier de préférences, liste d'exclusion
#      (reglages.c compilé pour le PC, File Manager simulé) ; géométrie du
#      déplacement (glisse.c : décalage, bornes, marge, contours du Finder) ;
#      relais 68k du filtre d'événements, exécuté par un 68040 émulé
#      (essai_filtre.py, d5) ; places d'Exposé (places.c, d11) ;
#   2. l'archive « downloads/UX fixer dN.sit » : CRC, types et créateurs,
#      codes accélérés, fonctions importées, fourche = faire_tdb.py,
#      Lisez-moi (tests/verifier.py) ;
#   3. l'INIT et le tableau de bord de cette archive, dans un petit Mac OS 9
#      simulé (essai_init.py et mac_simule.py, d11) : coins, bureau, Exposé, langue ;
#      et leur début en 68k, là où ils ne peuvent pas marcher (essai_depart.py, d13).
# Depuis la racine du dépôt : bash ux-fixer/tests/verifier.sh
# Demande : gcc, python3 (Pillow, numpy, unicorn), unar/lsar.
cd "$(dirname "$0")/../.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
echec() { echo "ÉCHEC : $*"; exit 1; }

gcc -std=c99 -Wall -Wno-multichar -DUX_ESSAI_LINUX -Iux-fixer/tests/stub -o "$T/essai" \
    ux-fixer/tests/essai_reglages.c ux-fixer/src/reglages.c || echec "compilation de l'essai des réglages"
"$T/essai" || echec "réglages"
gcc -std=c99 -Wall -Wno-multichar -DUX_ESSAI_LINUX -Iux-fixer/tests/stub -o "$T/glisse" \
    ux-fixer/tests/essai_glisse.c ux-fixer/src/glisse.c || echec "compilation de l'essai de géométrie"
"$T/glisse" || echec "géométrie du déplacement"
python3 -I ux-fixer/tests/essai_filtre.py || echec "relais 68k du filtre d'événements"
gcc -O2 -std=c99 -Wall -Wno-multichar -DUX_ESSAI_LINUX -Iux-fixer/tests/stub -o "$T/places" \
    ux-fixer/tests/essai_places.c ux-fixer/src/places.c || echec "compilation de l'essai des places"
"$T/places" || echec "places d'Exposé"

set -- downloads/UX\ fixer\ d*.sit
[ $# -eq 1 ] && [ -f "$1" ] || echec "il faut exactement une archive downloads/UX fixer dN.sit"
SIT=$1
lsar -t "$SIT" >/dev/null 2>&1 || echec "CRC de l'archive"
echo "ok : CRC de l'archive"
unar -q -k visible -o "$T/x" "$SIT" >/dev/null || echec "décompression"
V=$(basename "$SIT" .sit); V=${V#UX fixer }
LISTE=$(lsar -L "$SIT")
for e in "UX fixer:cdev:UXfx" "UX fixer $V - Read Me.txt:TEXT:ttxt"; do
    IFS=: read -r nom typ cre <<< "$e"
    bloc=$(printf '%s\n' "$LISTE" | awk -v n="UX fixer $V/$nom:" 'index($0, n) == 1 {p=1; next} /^UX fixer/ && p {exit} p')
    grep -q "$typ" <<< "$bloc" && grep -q "$cre" <<< "$bloc" || echec "$nom : type/créateur attendus $typ/$cre"
    echo "ok : $nom : $typ/$cre"
done
python3 -I ux-fixer/tests/verifier.py "$SIT" "$T/x" "$T" || echec "archive"
python3 -I ux-fixer/tests/essai_depart.py "$T/INIT.bin" "$T/cdev.bin" || echec "début en 68k"
python3 -I ux-fixer/tests/essai_init.py "$T/INIT.pef" "$T/cdev.pef" || echec "INIT dans le Mac simulé"
echo "UX fixer : tout est bon"
