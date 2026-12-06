#!/bin/sh
# tls_long.sh - un téléchargement https de plus de 30 s, avec le vrai code
# de Certainly et de BearSSL compilé pour Linux (voir test_tls_long.c).
# Plume 1.0d21 : avant la correction, il était coupé à 30 s.
# Usage (depuis plume/) : bash tests/tls_long.sh
set -eu
R=..
C=$R/third_party/certainly
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
# autorité et serveur d'essai (EC P-256), le temps de l'essai
openssl ecparam -name prime256v1 -genkey -noout -out "$T/ca.key" 2>/dev/null
openssl req -new -x509 -key "$T/ca.key" -subj "/CN=Autorite d'essai Plume" -days 30 \
    -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign" \
    -outform DER -out "$T/ca.der" 2>/dev/null
openssl x509 -inform DER -in "$T/ca.der" -out "$T/ca.pem"
openssl ecparam -name prime256v1 -genkey -noout -out "$T/srv.key" 2>/dev/null
openssl req -new -key "$T/srv.key" -subj "/CN=essai.example" -out "$T/srv.csr" 2>/dev/null
printf 'subjectAltName=DNS:essai.example\nextendedKeyUsage=serverAuth\n' > "$T/ext"
openssl x509 -req -in "$T/srv.csr" -CA "$T/ca.pem" -CAkey "$T/ca.key" -CAcreateserial -days 30 \
    -extfile "$T/ext" -outform DER -out "$T/srv.der" 2>/dev/null
openssl pkcs8 -topk8 -nocrypt -in "$T/srv.key" -outform DER -out "$T/srv.k8"
# BearSSL pour Linux (toutes ses sources), puis Certainly tel qu'il est dans Plume
mkdir "$T/br"
for f in $(find $C/bearssl/src -name '*.c'); do
    gcc -O1 -w -I$C/bearssl/inc -I$C/bearssl/src -c "$f" -o "$T/br/$(echo "$f" | md5sum | cut -c1-16).o" &
done
wait
ar rcs "$T/libbearssl.a" "$T"/br/*.o
gcc -std=gnu99 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -Itests/stub_tls -include Events.h -I$C/include -I$C/src -I$C/bearssl/inc \
    tests/test_tls_long.c $C/src/certainly.c $C/src/ca_roots.c $C/src/tls13_handshake.c \
    $C/src/tls13_keysched.c $C/src/tls13_record.c "$T/libbearssl.a" -o "$T/essai"
"$T/essai" "$T/ca.der" "$T/srv.der" "$T/srv.k8"
