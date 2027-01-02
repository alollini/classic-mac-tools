#!/usr/bin/env python3
# lanceur.py <Lanceur.bin> <lanceur.appledouble> : le lanceur de commun/hote_lance, avec l'icône UNIX, en un seul fichier « ._ » (type APPL, créateur
# HLan, drapeau « icône à lui »). Une application 68k est toute dans ses ressources : le fichier du nom visible, lui, est vide.
# Poser un lanceur, c'est donc copier ce fichier sous le nom « ._NOM » et créer « NOM », vide : poser/poser.sh le fait.
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icones_plateforme as ic, paquet_sit, porte68k
data, r = paquet_sit.lire_macbinary(sys.argv[1])
if data: sys.exit('une fourche de données : poser.sh ne la porterait pas')
open(sys.argv[2], 'wb').write(ic.appledouble(b'APPLHLan', ic.PERSO, porte68k.ecrire(porte68k.lire(r) + ic.famille(ic.application, 'UNIX'))))
print(sys.argv[2], os.path.getsize(sys.argv[2]), 'octets')
