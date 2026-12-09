#!/usr/bin/env python3
# verifier_coffre.py - relit la sortie de « essai_coffre vecteurs » et refait
# chaque calcul avec hashlib (SHA-256) et la bibliothèque cryptography
# (ChaCha20-Poly1305 de la RFC 8439, celle d'OpenSSL).
#   essai_coffre vecteurs | python3 -I verifier_coffre.py
import hashlib, sys
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

def b(h):
    return b'' if h == '-' else bytes.fromhex(h)

n_sha = n_aead = fautes = 0
for ligne in sys.stdin:
    mots = ligne.split()
    if mots[0] == 'sha':
        n_sha += 1
        if hashlib.sha256(b(mots[1])).digest() != b(mots[2]):
            fautes += 1; print('SHA-256 faux :', ligne[:80])
    elif mots[0] == 'aead':
        n_aead += 1
        k, n, ad, m, c, tag = (b(x) for x in mots[1:7])
        if ChaCha20Poly1305(k).encrypt(n, m, ad or None) != c + tag:
            fautes += 1; print('AEAD faux :', ligne[:80])
if fautes or n_sha < 100 or n_aead < 300:
    sys.exit('coffre : %d faute(s) sur %d SHA-256 et %d AEAD' % (fautes, n_sha, n_aead))
print('coffre : %d SHA-256 et %d ChaCha20-Poly1305 identiques à hashlib et cryptography' % (n_sha, n_aead))
