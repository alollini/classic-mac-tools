#!/bin/bash
# construire.sh : refait outils/pas68k/pas68k.bin (le code de pas68k.c, sans relocation à faire).
set -e
ici=$(cd "$(dirname "$0")" && pwd)
docker run --rm --network none -v "$ici:/d" ghcr.io/autc04/retro68 bash -c '
  B=/Retro68-build/toolchain/bin/m68k-apple-macos; cd /tmp
  $B-gcc -Os -m68000 -msoft-float -fomit-frame-pointer -ffreestanding -fno-builtin -fno-toplevel-reorder -Wall -Wno-multichar -c /d/pas68k.c -o p.o
  if $B-objdump -r -j .text p.o | grep R_68K; then echo "reste une adresse à résoudre"; exit 1; fi
  $B-objcopy -O binary -j .text p.o /d/pas68k.bin; $B-objdump -d p.o | tail -30'
ls -l "$ici/pas68k.bin"
