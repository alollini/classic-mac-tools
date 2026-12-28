#!/usr/bin/env python3
# faire_term.py : « Classic propre.term », un seul fichier que Tiger ouvre d'un double-clic.
#
# Pourquoi : un .sit perd le droit d'exécution d'Unix, et le Terminal refuse alors d'ouvrir un
# .command. Un .term est un réglage du Terminal (une liste XML), sans droit à garder ; la clé
# ExecutionString y donne l'ordre à lancer. Le programme est dans le même fichier, lisible, dans
# une deuxième clé que le Terminal ignore : rien à garder ensemble. [85 % ; PP l'essaiera]
# Le Terminal ne dit pas quel fichier il a ouvert : l'ordre le cherche par son nom, dans
# Applications, puis sur le bureau et dans les dossiers courants, et prend le premier trouvé.
#
# Licence : GNU GPL 2 ou suivante, comme classic-propre.command.
import os, sys
from xml.sax.saxutils import escape

NOM = 'Classic propre.term'
# /bin/sh, car le shell d'un vieux compte peut être tcsh ; ni « ! » ni guillemet simple dedans, pour la même raison.
ORDRE = ("clear; exec /bin/sh -c '"
         'f=`find /Applications "$HOME/Desktop" "$HOME/Documents" "$HOME/Downloads" "$HOME" -maxdepth 3 -name "Classic propre*.term" -type f 2>/dev/null | head -1`; '
         '[ -f "$f" ] || { echo "Mettez « Classic propre.term » sur le bureau, puis ouvrez-le."; exit 1; }; '
         'exec /usr/bin/python -c "import sys; f = sys.argv[1]; s = open(f).read(); sys.argv = [f]; a = s.index(chr(35) + chr(33)); exec s[a:s.index(chr(93) * 2 + chr(62), a)]" "$f"'
         "'")

def term(commande):
    s = open(commande, encoding='utf-8').read()
    assert s.startswith('#!') and ']]>' not in s and "'" not in ORDRE[len("clear; exec /bin/sh -c '"):-1] and '!' not in ORDRE
    return ('''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple Computer//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<!-- Classic propre : secours pour Classic, a ouvrir d'un double-clic dans Mac OS X Tiger. -->
<plist version="1.0">
<dict>
	<key>WindowSettings</key>
	<array>
		<dict>
			<key>CustomTitle</key>
			<string>Classic propre</string>
			<key>Columns</key>
			<string>110</string>
			<key>Rows</key>
			<string>40</string>
			<key>StringEncoding</key>
			<string>4</string>
			<key>ExecutionString</key>
			<string>%s</string>
		</dict>
	</array>
	<key>ClassicPropre</key>
	<string><![CDATA[%s]]></string>
</dict>
</plist>
''' % (escape(ORDRE), s)).encode('utf-8')

if __name__ == '__main__':
    open(sys.argv[1], 'wb').write(term(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'classic-propre.command')))
