#!/bin/bash
# essai.sh : le nettoyeur sur des disques en mémoire, en 68k sous QEMU (test_cleaner.c dit quoi).
#   apt install gcc-m68k-linux-gnu libc6-dev-m68k-cross qemu-user ; bash nettoyeur/tests/essai.sh
set -e
cd "$(dirname "$0")/../.."; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
m68k-linux-gnu-gcc -static -std=gnu11 -O1 -w -Inettoyeur/tests/fake -Inettoyeur nettoyeur/tests/test_cleaner.c -o "$t/essai" -Wl,--unresolved-symbols=ignore-all
qemu-m68k "$t/essai"
