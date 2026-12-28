#!/bin/bash
# essai.sh : le programme se lance-t-il comme « Classic propre.term » le lance (cd dans son dossier, puis
# python "Classic propre.command") ? Sous Linux, avec le vrai Python 2 (image python:2.7-slim de Docker), un
# faux module MacOS et un faux Dossier Système, dans un dossier à accent : il doit garder ses accents, lire
# la réponse au clavier et trier les extensions. Il s'arrête ensuite, exprès : Linux n'a pas les fourches
# de ressources de Tiger (« .../rsrc »). Le Terminal, le Finder et Classic ne sont pas essayés ici : labo de PP.
#   bash classic-propre/tests/essai.sh
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
grep -q 'python "Classic propre.command"; exit' "$ici/Classic propre.term"
docker run --rm -i --network none -v "$ici:/d:ro" python:2.7-slim sh -c '
  ln -s /usr/local/bin/python /usr/bin/python; mkdir -p "/Applications/Dépôt" "/System Folder/Extensions" "/System Folder/Control Panels" "/System Folder/Startup Items" "/System Folder/Preferences" /Volumes
  export TERM=xterm PYTHONPATH=/faux; mkdir /faux; echo "def SetCreatorAndType(*x): pass" > /faux/MacOS.py
  cp /d/classic-propre.command "/Applications/Dépôt/Classic propre.command"; chmod 644 "/Applications/Dépôt/Classic propre.command"
  cd "/Applications/Dépôt" && (echo; sleep 1) | timeout 5 python "Classic propre.command"; echo "fin : $?"' 2>&1 | tr -d '\033' | tee "$t/sortie"
grep -q "Dossier : /System Folder/" "$t/sortie" && grep -q "Entrée : commencer" "$t/sortie" && grep -q "CLASSIC PROPRE, " "$t/sortie" && grep -q "^Ajoutés" "$t/sortie" \
  && ! grep -qE "SyntaxError|NameError|ValueError" "$t/sortie" && echo "Classic propre : tout est bon" || { echo "ÉCHEC"; exit 1; }
