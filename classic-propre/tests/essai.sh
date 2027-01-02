#!/bin/bash
# essai.sh : le programme se lance-t-il comme « Classic propre.term » le lance (cd dans son dossier, puis
# python "Classic propre.command") ? Sous Linux, avec le vrai Python 2 (image python:2.7-slim de Docker), un
# faux module MacOS et un faux Dossier Système, dans un dossier à accent : il doit garder ses accents, lire
# la réponse au clavier et trier les extensions. Il s'arrête ensuite, exprès : Linux n'a pas les fourches
# de ressources de Tiger (« .../rsrc »). Puis essai_disque.py le lance en entier sur un faux Tiger, et compare sa
# liste de l'inutile à celle du nettoyeur (nettoyeur/known.h), nom par nom. Le Terminal, le Finder et le vrai Classic
# ne sont pas essayés ici : labo de PP.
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
python3 -I "$ici/../outils/liste_classic.py" --verifier
mkdir "$t/noms"; cat > "$t/n.c" <<'C'
#include <stdio.h>
#include <string.h>
#include "known.h"
int main(void) {	/* « nom TAB type et créateur » en MacRoman : la raison de known.h dans Classic, ou « - » */
	char l[300];
	while (fgets(l, sizeof l, stdin)) { unsigned char p[256]; char *tc = strchr(l, '\t'); int k; tc[9] = 0; *tc++ = 0; p[0] = strlen(l); memcpy(p + 1, l, p[0]);
		k = useless(p, tc, CLASSIC); printf("%s\t%s\t%s\n", l, tc, k < 0 ? "-" : reasons[known[k].why][1]); }
	return 0; }
C
cc -w -I "$ici/../nettoyeur" "$t/n.c" -o "$t/n"
python3 -I - "$ici/../nettoyeur/known.h" <<'P' | "$t/n" | iconv -f MACINTOSH -t UTF-8 > "$t/noms/attendu"
import re, sys
# chaque début de nom de known.h : tel quel, en capitales, suivi d'un mot, accentué, précédé d'une lettre ; et des créateurs
s = open(sys.argv[1], encoding='latin-1').read(); s = s[s.index('known[] = {'):s.index('A letter of a name')]
noms = [n for m in re.findall(r'"([^"]*)"', s) for n in m.split('|') if n]
o = sys.stdout.buffer
for n in noms:
    if len(n) == 8 and (n.startswith('    ') or n[4:].islower() and n[:4].strip() in ('INIT', 'shlb', 'appe')):
        for t in (n, 'INIT' + n[4:], 'cdev' + n[4:]): o.write(('Un nom\t%s\n' % t.replace(' ', 'x' if t[4:].strip() == t[4:] else ' ')).encode('mac_roman'))
        continue
    for x in (n, n.upper(), n + ' 2', n + '\u2122', n.replace('e', '\u00e9'), n.replace("'", '\u2019').title(), 'x' + n, n[:-1]):
        if x and '\t' not in x: o.write((x + '\tINITzzzz\n').encode('mac_roman'))
for x in ('Quick' + 'Time\u2122', 'OpenGLEngine', 'OpenGLEngine 2', 'Modem', 'Modems', 'Apple CD/DVD Driver', 'Sound', 'Color Picker'): o.write((x + '\tINITzzzz\n').encode('mac_roman'))
P
test $(wc -l < "$t/noms/attendu") -gt 500
docker run --rm --network none -v "$ici:/d:ro" -v "$t/noms:/noms:ro" python:2.7-slim sh -c '
  mkdir -p /faux /Applications; cd /Applications; cp /d/classic-propre.command "Classic propre.command"; cp /d/tests/essai_disque.py /faux
  printf "%s\n" "import os" "class Error(Exception): pass" "types = {}" "def GetCreatorAndType(p):" "    if os.path.isdir(p): raise Error()" "    return types[os.stat(p).st_ino]" \
    "def SetCreatorAndType(p, c, t): types[os.stat(p).st_ino] = (c, t)" > /faux/MacOS.py
  PYTHONIOENCODING=utf-8 PYTHONPATH=/faux python /faux/essai_disque.py'
