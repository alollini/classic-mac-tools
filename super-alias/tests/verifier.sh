#!/bin/bash
# verifier.sh - essais de Super alias sous Linux (sans Mac) :
#   1. le coffre (src/coffre.c) : RFC 8439, exemple du Technote 1111, fiches
#      scellées et abîmées ; 300 ChaCha20-Poly1305 et 145 SHA-256 refaits par
#      cryptography et hashlib ; mêmes octets en PowerPC gros-boutiste
#      (comme le Mac) sous qemu-ppc ;
#   2. l'archive « downloads/Super alias dN.sit » (tests/verifier.py) ;
#   3. l'application de l'archive sur un Mac simulé (tests/sim : fichiers,
#      ressources, dialogue, AppleShare et pilote TCP simulés, sous
#      AddressSanitizer) : création, double-clic, sonde (serveur éteint :
#      message en moins de 35 s), erreurs ; la fiche de l'icône créée est
#      ensuite ouverte par cryptography.
# Depuis la racine du dépôt : bash super-alias/tests/verifier.sh
# Demande : gcc, python3 (cryptography, Pillow, numpy), unar/lsar ;
# gcc-powerpc-linux-gnu et qemu-user pour l'essai gros-boutiste.
cd "$(dirname "$0")/../.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
echec() { echo "ÉCHEC : $*"; exit 1; }
S=super-alias

gcc -std=c99 -O2 -Wall -Wextra -I$S/src -o "$T/essai" $S/tests/essai_coffre.c $S/src/coffre.c \
    || echec "compilation de l'essai du coffre"
"$T/essai" || echec "coffre"
"$T/essai" vecteurs > "$T/v.txt" || echec "vecteurs"
python3 -I $S/tests/verifier_coffre.py < "$T/v.txt" || echec "coffre contre cryptography et hashlib"
if command -v powerpc-linux-gnu-gcc >/dev/null && command -v qemu-ppc >/dev/null; then
    powerpc-linux-gnu-gcc -std=c99 -O2 -static -I$S/src -o "$T/essai_ppc" \
        $S/tests/essai_coffre.c $S/src/coffre.c || echec "compilation PowerPC"
    qemu-ppc "$T/essai_ppc" >/dev/null || echec "coffre en PowerPC"
    qemu-ppc "$T/essai_ppc" vecteurs | cmp -s - "$T/v.txt" || echec "PowerPC et PC ne donnent pas les mêmes octets"
    echo "ok : coffre en PowerPC gros-boutiste (qemu-ppc) = PC, octet pour octet"
else
    echo "(qemu-ppc absent : essai gros-boutiste sauté)"
fi

set -- downloads/Super\ alias\ d*.sit
[ $# -eq 1 ] && [ -f "$1" ] || echec "il faut exactement une archive downloads/Super alias dN.sit"
SIT=$1
lsar -t "$SIT" >/dev/null 2>&1 || echec "CRC de l'archive"
echo "ok : CRC de l'archive"
unar -q -k visible -o "$T/x" "$SIT" >/dev/null || echec "décompression"
V=$(basename "$SIT" .sit); V=${V#Super alias }
LISTE=$(lsar -L "$SIT")
for e in "Super alias:APPL:UXsa" "Super alias $V - Lisez-moi.txt:TEXT:ttxt"; do
    IFS=: read -r nom typ cre <<< "$e"
    bloc=$(printf '%s\n' "$LISTE" | awk -v n="Super alias $V/$nom:" 'index($0, n) == 1 {p=1; next} /^Super alias/ && p {exit} p')
    grep -q "$typ" <<< "$bloc" && grep -q "$cre" <<< "$bloc" || echec "$nom : type/créateur attendus $typ/$cre"
    echo "ok : $nom : $typ/$cre"
done
python3 -I $S/tests/verifier.py "$SIT" "$T/x" || echec "archive"

A="$T/x/Super alias $V/Super alias"
python3 -I - "$A.rsrc" "$T/rsrc" <<'PY'
import struct, sys
b = open(sys.argv[1], 'rb').read()
for k in range(struct.unpack('>H', b[24:26])[0]):
    eid, off, ln = struct.unpack('>III', b[26 + 12 * k:38 + 12 * k])
    if eid == 2: open(sys.argv[2], 'wb').write(b[off:off + ln])
PY
gcc -std=c99 -O1 -Wall -Wextra -Wno-multichar -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -DSA_SIM -I$S/tests/sim -I$S/src -o "$T/essai_mac" $S/tests/sim/essai_mac.c $S/src/coffre.c \
    || echec "compilation du Mac simulé"
mkdir -p "$T/mac"
ASAN_OPTIONS=detect_leaks=0 "$T/essai_mac" "$T/rsrc" "$A" "$T/mac" || echec "Mac simulé"
python3 -I $S/tests/sim/verifier_mac.py "$T/mac" "$A" || echec "icône du Mac simulé"
echo "Super alias : tout est bon"
