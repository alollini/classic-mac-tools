#!/bin/bash
# verifier.sh - l'archive publiée « downloads/Alex grey v2.sit » contient-elle
# exactement ce que fabrique alex-grey/faire_alex_grey.py ?
#   - CRC de l'archive (lsar -t) ;
#   - types et créateurs (Colr/Acid pour les thèmes, TEXT/ttxt pour le Read Me) ;
#   - fourches de ressources des deux thèmes identiques octet pour octet ;
#   - Read Me identique au texte du dépôt.
# Depuis la racine du dépôt ou depuis alex-grey/ : bash alex-grey/tests/verifier.sh
# Demande : python3, unar/lsar (The Unarchiver).
cd "$(dirname "$0")/../.." || exit 1
SIT="downloads/Alex grey v2.sit"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
echec() { echo "ÉCHEC : $*"; exit 1; }

[ -f "$SIT" ] || echec "$SIT absent"
lsar -t "$SIT" >/dev/null 2>&1 || echec "CRC de l'archive"
echo "OK  CRC de l'archive"

unar -q -k visible -o "$T/x" "$SIT" >/dev/null || echec "décompression"
python3 -I alex-grey/faire_alex_grey.py --fourches "$T" || echec "fabrication des fourches"

python3 -I - "$T" <<'EOF' || exit 1
import os, struct, subprocess, sys
t = sys.argv[1]; d = os.path.join(t, 'x', 'Alex grey v2')
def fourche(chemin):
    """Fourche de ressources d'un fichier AppleDouble écrit par unar (-k visible)."""
    b = open(chemin, 'rb').read()
    assert struct.unpack('>I', b[:4])[0] == 0x00051607, 'pas AppleDouble'
    n = struct.unpack('>H', b[24:26])[0]
    for k in range(n):
        eid, off, ln = struct.unpack('>III', b[26 + 12 * k:38 + 12 * k])
        if eid == 2:
            return b[off:off + ln]
    return b''
ok = True
for nom in ('Alex grey v2', 'Alex grey v2 no cursor'):
    attendu = open(os.path.join(t, nom + '.rsrc'), 'rb').read()
    if fourche(os.path.join(d, nom + '.rsrc')) == attendu:
        print('OK  %s : fourche de ressources identique (%d octets)' % (nom, len(attendu)))
    else:
        print('ÉCHEC : %s : fourche différente de faire_alex_grey.py' % nom); ok = False
texte = open('alex-grey/Read Me.txt', encoding='utf-8').read().replace('\n', '\r').encode('mac_roman')
if open(os.path.join(d, 'Read Me'), 'rb').read() == texte:
    print('OK  Read Me identique à alex-grey/Read Me.txt')
else:
    print('ÉCHEC : Read Me différent de alex-grey/Read Me.txt'); ok = False
liste = subprocess.run(['lsar', '-L', os.path.join(os.getcwd(), 'downloads', 'Alex grey v2.sit')],
                       capture_output=True, text=True).stdout
for nom, typ, cre in (('Read Me', 'TEXT', 'ttxt'), ('Alex grey v2', 'Colr', 'Acid'),
                      ('Alex grey v2 no cursor', 'Colr', 'Acid')):
    bloc = liste.split('Alex grey v2/' + nom + '\n')[-1].split('Name:')[0] if ('Alex grey v2/' + nom + '\n') in liste else ''
    if ('type code:         ' in bloc or 'type code:' in bloc) and typ in bloc and cre in bloc:
        print('OK  %s : %s/%s' % (nom, typ, cre))
    else:
        print('ÉCHEC : %s : type/créateur attendus %s/%s' % (nom, typ, cre)); ok = False
sys.exit(0 if ok else 1)
EOF
echo "Alex grey : tout est OK"
