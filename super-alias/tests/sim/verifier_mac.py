#!/usr/bin/env python3
# verifier_mac.py - relit ce qu'a écrit le Mac simulé (essai_mac) : la clé, et
# l'icône « Partage alias » (fourches). La fiche 'UXsr' est ouverte ici par la
# bibliothèque cryptography (ChaCha20-Poly1305 d'OpenSSL), sans coffre.c.
#   python3 -I verifier_mac.py <dossier de sortie d'essai_mac> <superalias.pef>
import hashlib, os, struct, sys
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

d, pef = sys.argv[1], sys.argv[2]
cle = open(os.path.join(d, 'cle'), 'rb').read()
rf = open(os.path.join(d, 'icone.rsrc'), 'rb').read()
do, mo = struct.unpack('>II', rf[:8])
tl = mo + struct.unpack('>H', rf[mo + 24:mo + 26])[0]
res = {}
for k in range(struct.unpack('>H', rf[tl:tl + 2])[0] + 1):
    t, n1, ro = struct.unpack('>4sHH', rf[tl + 2 + 8 * k:tl + 10 + 8 * k])
    for j in range(n1 + 1):
        i, _, ad = struct.unpack('>hHI', rf[tl + ro + 12 * j:tl + ro + 12 * j + 8])
        o = do + (ad & 0xFFFFFF)
        res[(t, i)] = rf[o + 4:o + 4 + struct.unpack('>I', rf[o:o + 4])[0]]

s = res[(b'UXsr', 128)]
fautes = []
if s[:4] != b'SA\x01\x00': fautes.append('en-tête')
if s[4:8] != hashlib.sha256(b'Super alias id' + cle).digest()[:4]: fautes.append('empreinte de la clé')
clair = ChaCha20Poly1305(cle).decrypt(s[8:20], s[20:228], s[:8])   # lève une exception si refusé
ps = lambda o: clair[o + 1:o + 1 + clair[o]]
if clair[:4] != bytes([192, 168, 1, 20]) or struct.unpack('>H', clair[4:6])[0] != 548: fautes.append('adresse')
if (ps(6), ps(38), ps(102)) != (b'Partage', b'alex', b'secret'): fautes.append('volume, nom, mot de passe')
if any(clair[167:]): fautes.append('remplissage')
if res[(b'icns', -16455)] != res[(b'icns', 129)]: fautes.append('icône personnalisée')
if open(os.path.join(d, 'icone.data'), 'rb').read() != open(pef, 'rb').read(): fautes.append('code PowerPC')
if fautes: sys.exit('ÉCHEC : icône du Mac simulé : ' + ', '.join(fautes))
print('ok : fiche de l\'icône ouverte par cryptography : 192.168.1.20:548, Partage, alex, secret ; code et icône recopiés')
