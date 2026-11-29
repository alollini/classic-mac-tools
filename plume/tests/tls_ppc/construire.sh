#!/bin/bash
# construire.sh <nom> <options> : bibliothèque BearSSL + client de test, PowerPC 32 bits
set -e
B=${BEARSSL:-../../../third_party/certainly/bearssl}   # depuis plume/tests/tls_ppc
NOM=$1; shift
mkdir -p obj_$NOM
for f in $(find $B/src -name '*.c'); do
  o=obj_$NOM/$(echo $f | sed "s#$B/src/##; s#/#_#g").o
  powerpc-linux-gnu-gcc -std=gnu99 "$@" -I$B/inc -I$B/src -c $f -o $o &
  while [ $(jobs -r | wc -l) -ge 16 ]; do sleep 0.05; done
done
wait
OUTILS=$(ls $B/tools/*.c | grep -v brssl.c)
powerpc-linux-gnu-gcc -std=gnu99 -O1 -static "$@" -I$B/inc -I$B/src -I$B/tools client_test.c $OUTILS obj_$NOM/*.o -o client_$NOM
powerpc-linux-gnu-size client_$NOM | tail -1
