#!/usr/bin/env python3
"""verifier_app.py <application.pef>... : contrôle avant livraison des appels au système.

La b1 de PlumeWeb employait Open Transport sans l'ouvrir (InitOpenTransport) :
invisible dans l'émulateur d'essai, fatal sur un vrai Mac. Ce contrôle lit la table
des fonctions importées et refuse une application à qui il manque un geste."""
import struct, sys
def imports(chemin):
    d = open(chemin, 'rb').read()
    assert d[:8] == b'Joy!peff', chemin + " : pas un PEF"
    b = b''
    for i in range(struct.unpack('>H', d[32:34])[0]):
        s = struct.unpack('>iIIIIIBBBB', d[40 + 28 * i:68 + 28 * i])
        if s[6] == 4: b = d[s[5]:s[5] + s[4]]
    h = struct.unpack('>iIiIiIIIIIIIII', b[:56]); nl, noms = h[6], h[10]; r = {}
    for k in range(nl):
        l = struct.unpack('>IIIIIBBH', b[56 + 24 * k:80 + 24 * k])
        t = lambda o: b[noms + o:].split(b'\0')[0].decode('mac_roman')
        r[t(l[0])] = {t(struct.unpack('>I', b[56 + 24 * nl + 4 * j:60 + 24 * nl + 4 * j])[0] & 0xFFFFFF) for j in range(l[4], l[4] + l[3])}
    return r
# si l'une de ces fonctions est appelée... il faut aussi celles-ci
REGLES = [('OTCreateConfiguration', ('InitOpenTransportPriv', 'CloseOpenTransportPriv')),
          ('OTOpenEndpointPriv', ('OTInstallNotifier', 'OTCloseProviderPriv')),
          ('TENew', ('TEInit',)), ('NewWindow', ('InitWindows', 'InitFonts', 'InitGraf')), ('GetNewDialog', ('InitDialogs',))]
faux = 0
for c in sys.argv[1:]:
    r = imports(c); tout = set().union(*r.values())
    for a, b in REGLES:
        for x in b:
            if a in tout and x not in tout: print('%s : %s sans %s' % (c, a, x)); faux = 1
    print('%s : %d fonctions du système, %d bibliothèques%s' % (c.split('/')[-1], len(tout), len(r), '' if faux else ', rien ne manque'))
sys.exit(faux)
