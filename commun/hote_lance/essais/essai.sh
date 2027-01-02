#!/bin/sh
# essai.sh - compile le côté hôte avec le contrôle de la mémoire, et l'essaie pour de vrai (Linux). 30 s.
set -e
cd "$(dirname "$0")"; T=$(mktemp -d /var/tmp/hl-XXXXXX); trap 'rm -rf "$T"' EXIT
${CC:-gcc} -std=gnu99 -g -O1 -fsanitize=address,undefined -Wall -Wextra -Wno-unused-result -o "$T/essai" essai.c ../hl_commun.c
${CXX:-g++} -x c++ -fsyntax-only -Wall ../hote_lance.h 2>/dev/null
mkdir "$T/lieu"; ASAN_OPTIONS=detect_leaks=0 "$T/essai" "$T/lieu"
