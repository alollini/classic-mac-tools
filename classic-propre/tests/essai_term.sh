#!/bin/bash
# essai_term.sh : l'ordre de « Classic propre.term » se lance-t-il ? Sous Linux, avec le vrai Python 2
# (image python:2.7-slim de Docker), un faux module MacOS et un faux Dossier Système : le programme doit
# se trouver lui-même, garder ses accents, lire la réponse au clavier et trier les extensions.
# Il s'arrête ensuite, exprès : Linux n'a pas les fourches de ressources de Tiger (« .../rsrc »).
# Le Terminal et Classic ne sont pas essayés ici : c'est à faire dans Tiger (labo de PP).
#   bash classic-propre/tests/essai_term.sh
set -e
ici=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
python3 -I "$ici/faire_term.py" "$t/Classic propre.term"
python3 -I -c "import plistlib, sys; print(plistlib.load(open(sys.argv[1], 'rb'))['WindowSettings'][0]['ExecutionString'])" "$t/Classic propre.term" > "$t/ordre"
docker run --rm -i --network none -v "$t:/t:ro" python:2.7-slim sh -c '
  ln -s /usr/local/bin/python /usr/bin/python; mkdir -p /Applications "$HOME/Desktop/Classic Mac Tools c1" "/System Folder/Extensions" "/System Folder/Control Panels" "/System Folder/Startup Items" "/System Folder/Preferences" /Volumes
  export TERM=xterm PYTHONPATH=/faux; mkdir /faux; echo "def SetCreatorAndType(*x): pass" > /faux/MacOS.py
  echo "=== absent :"; sh /t/ordre || true
  cp "/t/Classic propre.term" "$HOME/Desktop/Classic Mac Tools c1/"
  echo "=== présent, sur le bureau :"; (echo; sleep 1) | timeout 5 sh /t/ordre; echo "fin : $?"' 2>&1 | tr -d '\033' | tee "$t/sortie"
grep -q "Mettez « Classic propre.term » sur le bureau" "$t/sortie" && grep -q "Dossier : /System Folder/" "$t/sortie" && grep -q "Entrée : commencer" "$t/sortie" \
  && grep -q "CLASSIC PROPRE, " "$t/sortie" && grep -q "^Ajoutés" "$t/sortie" && ! grep -qE "SyntaxError|NameError|ValueError" "$t/sortie" && echo "Classic propre.term : tout est bon" || { echo "ÉCHEC"; exit 1; }
