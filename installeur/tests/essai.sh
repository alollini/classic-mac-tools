#!/bin/bash
# essai.sh : l'installeur sur des disques en mémoire, en 68k sous QEMU (essai_installeur.c dit quoi).
#   apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user ; bash installeur/tests/essai.sh
set -e
cd "$(dirname "$0")/../.."; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
python3 -I - "$t" <<'P'
import importlib.util, struct, sys, zlib
spec = importlib.util.spec_from_file_location('f', 'outils/faire_installeur.py'); f = importlib.util.module_from_spec(spec); spec.loader.exec_module(f)
d, parties, fichiers = f.paquet('downloads', 'c0')
open(sys.argv[1] + '/grand', 'wb').write(d)
tete, corps, reste = 40 + 36 * len(parties), b'', bytearray(d)          # le petit : chaque fourche coupée, CRC et places refaits
for i in range(len(fichiers)):
    o = tete + 76 * i
    n0, n1, _, _, a = struct.unpack_from('>IIIII', reste, o + 16)
    x, y = d[a:a + n0][:40000], d[a + n0:a + n0 + n1][:40000]
    struct.pack_into('>IIIII', reste, o + 16, len(x), len(y), zlib.crc32(x), zlib.crc32(y), tete + 76 * len(fichiers) + len(corps))
    corps += x + y
import re                                                                # "\\p..." : le gcc de Linux ne connaît pas les chaînes Pascal
c = re.sub(r'"\\p([^"]*)"', lambda m: '"\\%03o" "%s"' % (len(m.group(1)), m.group(1)), open('installeur/installeur.c', encoding='utf-8').read())
open(sys.argv[1] + '/installeur.c', 'w', encoding='utf-8').write(c)
open(sys.argv[1] + '/petit', 'wb').write(bytes(reste[:tete + 76 * len(fichiers)]) + corps)
P
m68k-linux-gnu-gcc -static -std=gnu11 -O1 -w -fexec-charset=UTF-8 -I"$t" -Inettoyeur/tests/fake installeur/tests/essai_installeur.c -o "$t/essai" -Wl,--unresolved-symbols=ignore-all
qemu-m68k "$t/essai" "$t/grand" "$t/petit"
