#!/bin/bash
# essai.sh : l'installeur sur des disques en mémoire, en 68k sous QEMU (essai_installeur.c dit quoi).
#   apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user unar python3-numpy python3-pil ; bash installeur/tests/essai.sh
set -e
cd "$(dirname "$0")/../.."; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
python3 -I - "$t" <<'P'
import importlib.util, struct, sys
spec = importlib.util.spec_from_file_location('f', 'outils/faire_installeur.py'); f = importlib.util.module_from_spec(spec); spec.loader.exec_module(f)
# deux fichiers pour l'essai : la liste (la fourche de données de l'installeur), et les dossiers en clair, tels qu'ils sont dans le .sit
liste, parties, fichiers, clair = f.paquet('downloads', 'c0')
dossiers = dict((c, n) for c, n in parties)
def ecrire(nom, coupe):                                                  # « petit » : chaque fourche coupée à 40 000 octets, CRC refaits
    l, corps = bytearray(liste), b''
    for d, contenu in clair:
        for typ, cre, drap, n, r, dn, a, b in contenu:
            r, dn = r[:coupe], dn[:coupe]
            corps += f.pascal(d, 32) + f.pascal(n, 32) + typ + cre + struct.pack('>HII', drap, len(dn), len(r)) + dn + r
            for i, x in enumerate(fichiers):
                if dossiers[x[0]] == d and x[12] == n: struct.pack_into('>IIII', l, 40 + 36 * len(parties) + 104 * i + 16, len(dn), len(r), f.crc(dn, 0), f.crc(r, 1))
    open(sys.argv[1] + '/' + nom + '.liste', 'wb').write(l); open(sys.argv[1] + '/' + nom, 'wb').write(corps)
ecrire('grand', None); ecrire('petit', 40000)
import re                                                                # "\\p..." : le gcc de Linux ne connaît pas les chaînes Pascal
c = re.sub(r'"\\p([^"]*)"', lambda m: '"\\%03o" "%s"' % (len(re.sub(r'\\.', '.', m.group(1))), m.group(1)), open('installeur/installeur.c', encoding='utf-8').read())
open(sys.argv[1] + '/installeur.c', 'w', encoding='utf-8').write(c)
P
W=$(basename downloads/PlumeWeb\ b*.sit .sit)   # son nom change à chaque version : pris là, pas écrit ici
m68k-linux-gnu-gcc -DPLUMEWEB="\"$W\"" -static -std=gnu11 -O1 -w -fexec-charset=UTF-8 -I"$t" -Inettoyeur/tests/fake installeur/tests/essai_installeur.c -o "$t/essai" -Wl,--unresolved-symbols=ignore-all
qemu-m68k "$t/essai" "$t/grand.liste" "$t/grand" "$t/petit.liste" "$t/petit"
python3 -I outils/faire_installeur.py downloads "$t/sit" > "$t/sit.txt"; python3 -I outils/essai_icones.py "$t"/sit/*.sit     # les icônes de plateforme, dans le .sit même
