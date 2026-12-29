#!/usr/bin/env python3
# faire_installeur.py - « Classic Mac Tools cN.sit » : l'installeur avec, dans sa fourche de données, tous les
# outils de downloads/ ; à côté de lui, Classic propre (le secours, deux fichiers) et un Lisez-moi.
#
#   python3 -I outils/faire_installeur.py downloads <dossier de sortie>
#
# downloads/ : « Installer cN.bin » (installeur/, Retro68), « System Folder Cleaner N.sit » (nettoyeur/),
# Plume, PlumeWeb, Iconizer, UX fixer et Alex grey, en .sit. Les octets des outils sont ceux des archives
# essayées. Le résultat ne dépend que de ces fichiers (aucune heure du jour) : le même partout, à l'octet
# près ; ce que les labos ont essayé est ce qui se publie.
# Pourquoi rien n'est comprimé : 2,4 Mo seulement, et rien à décomprimer dans un 68k. (GitHub, lui, n'y perd rien.)
import importlib.util, os, re, struct, sys, zlib

ici = os.path.dirname(os.path.abspath(__file__))
def module(nom, chemin):
    spec = importlib.util.spec_from_file_location(nom, chemin)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m
sit = module('paquet_sit', os.path.join(ici, 'paquet_sit.py'))

# Classic propre : toujours deux fichiers ensemble. Un .sit, comme tout ce qu'écrit Classic, ôte le droit d'exécution :
# Tiger refuse alors le .command. Le .term, lui, n'a besoin d'aucun droit : il demande au Finder où il est et lance
# le .command posé à côté de lui (Ptolemy-Ports, essayé dans Tiger le 28 déc.).
# Posés par l'installeur : ni type ni créateur, Tiger les reconnaît à leur extension (essayé par PP).
# Dans le .sit : type '????', créateur 'trmx' (le Terminal). Sans eux, StuffIt Expander 5.5 leur donne TEXT et
# 'ttxt' (vu par SSS, 28 déc.), et Tiger, qui regarde le créateur avant l'extension, ouvrirait TextEdit [80 %].
# Pas TEXT : Expander n'a alors aucune raison de toucher à leurs fins de ligne.
PROPRE = os.path.join(ici, '..', 'classic-propre')
SECOURS = [('Classic propre.term', 'Classic propre.term'), ('Classic propre.command', 'classic-propre.command')]
def secours():
    t = [(nom, open(os.path.join(PROPRE, source), 'rb').read()) for nom, source in SECOURS]
    assert b'python "Classic propre.command"' in t[0][1], 'le .term ne lance plus le .command sous ce nom'
    return t

PANNEAUX, OUTILS, GUIDES, THEMES, TIGER = range(5)      # les mêmes numéros que dans installeur/installeur.c
DATE = 3881260800                                       # 28 déc. 2026, 0 h, en secondes depuis 1904 : la date du .sit et de ce qui n'en a pas

def lire_sit(chemin):
    """Les fichiers d'une archive de paquet_sit.py (ni comprimée, ni chiffrée) : nom -> (type, créateur, drapeaux, ressources, données, créé, modifié)."""
    d, pos, tout = open(chemin, 'rb').read(), 22, {}
    sit.verifier_sauts(d)
    while pos < len(d):
        h = d[pos:pos + 112]
        pos += 112
        if h[1] in (sit.DEBUT_DOSSIER, sit.FIN_DOSSIER): continue
        assert h[0] == h[1] == 0, 'archive comprimée : ' + chemin
        drap, cree, modifie = struct.unpack('>HII', h[74:84])
        lr, ld = struct.unpack('>II', h[92:100])
        r, dn = d[pos:pos + lr], d[pos + lr:pos + lr + ld]
        assert (sit.crc16_arc(r), sit.crc16_arc(dn)) == struct.unpack('>HH', h[100:104]), 'CRC : ' + chemin
        tout[h[3:3 + h[2]].decode('mac_roman')] = (h[66:70], h[70:74], drap, r, dn, cree, modifie)
        pos += lr + ld
    return tout

def pascal(s, n):
    b = s.encode('mac_roman')
    assert 0 < len(b) < n and b':' not in b, s
    return bytes([len(b)]) + b + bytes(n - 1 - len(b))

def trouver(dossier, motif):
    t = [n for n in sorted(os.listdir(dossier)) if re.fullmatch(motif, n)]
    if len(t) != 1: sys.exit('downloads/ : il faut exactement un fichier « %s » (trouvés : %s)' % (motif, t))
    return t[0]

# code de la partie, archive, et où va chaque fichier : nom dans l'archive (motif), lieu, nom posé (None : le même)
PARTIES = [
    ('uxfx', r'UX fixer d\d+\.sit', [(r'UX fixer', PANNEAUX, None), (r'UX fixer d\d+ - Lisez-moi\.txt', GUIDES, 'UX fixer - Lisez-moi.txt')]),
    ('plum', r'Plume d\d+\.sit', [(r'Plume d\d+', OUTILS, None), (r'Plume - .*|Convertir .*', GUIDES, None)]),
    ('plwb', r'PlumeWeb b\d+\.sit', [(r'PlumeWeb b\d+', OUTILS, None), (r'PlumeWeb - .*', GUIDES, None)]),
    ('icnz', r'Iconizer d\d+\.sit', [(r'Iconizer d\d+', OUTILS, None), (r'Iconizer d\d+ - Lisez-moi\.txt', GUIDES, 'Iconizer - Lisez-moi.txt')]),
    ('clea', r'System Folder Cleaner \d+\.sit', [(r'System Folder Cleaner', OUTILS, None), (r'Read Me', GUIDES, 'System Folder Cleaner - Read Me')]),
    ('grey', r'Alex grey\.sit', [(r'Alex grey', THEMES, None), (r'Read Me', GUIDES, 'Alex grey - Read Me')]),
]

def crc(octets, ressources): # une fourche de ressources sans ses octets 16 à 255, où Mac OS 8.1 écrit (installeur.c, parcourir)
    return zlib.crc32(octets[:16] + octets[256:] if ressources else octets)

def paquet(dossier, numero):
    """La fourche de données de l'installeur : en-tête, parties, fichiers, puis les fourches bout à bout (installeur.c, « le paquet »)."""
    parties, fichiers, corps = [], [], b''
    def mettre(code, lieu, nom, f):
        nonlocal corps
        typ, cre, drap, r, d, cree, modifie = f
        fichiers.append((code, lieu, drap, typ, cre, len(d), len(r), crc(d, 0), crc(r, 1), len(corps), cree, modifie, nom))
        corps += d + r
    for code, motif, regles in PARTIES:
        archive = trouver(dossier, motif)
        parties.append((code, archive[:-4]))
        reste = lire_sit(os.path.join(dossier, archive))
        for m, lieu, nom in regles:
            pris = [n for n in reste if re.fullmatch(m, n)]
            assert pris, (archive, m)
            for n in pris: mettre(code, lieu, nom or n, reste.pop(n))
        assert not reste, 'oubliés dans %s : %s' % (archive, list(reste))
    parties.append(('clpr', 'Classic propre'))
    for nom, octets in secours(): mettre('clpr', TIGER, nom, (bytes(4), bytes(4), 0, b'', octets, DATE, DATE))
    debut = 40 + 36 * len(parties) + 76 * len(fichiers)
    t = struct.pack('>4shh', b'CMT1', len(parties), len(fichiers)) + pascal(numero, 32)
    for code, nom in parties: t += code.encode() + pascal(nom, 32)
    for f in fichiers:
        t += struct.pack('>4shH4s4sIIIIIII', f[0].encode(), f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], debut + f[9], f[10], f[11]) + pascal(f[12], 32)
    assert len(t) == debut, (len(t), debut)
    return t + corps, parties, fichiers

def faire(dossier, sortie):
    app = trouver(dossier, r'Installer c\d+\.bin')
    numero = re.search(r'c\d+', app).group(0)
    donnees, parties, fichiers = paquet(dossier, numero)
    vide, r = sit.lire_macbinary(os.path.join(dossier, app))
    assert not vide, 'l\'installeur ne doit pas avoir de fourche de données à lui'
    nom = 'Classic Mac Tools ' + numero
    lisez = sit.texte_ascii(os.path.join(ici, '..', 'installeur', 'Lisez-moi.txt'))
    chemin = os.path.join(sortie, nom + '.sit')
    sit.archive(chemin, nom, [(b'APPL', b'CMTi', sit.HAS_BUNDLE, 'Installer', r, donnees)]
        + [(b'????', b'trmx', 0, n, b'', o) for n, o in secours()] + [(b'TEXT', b'ttxt', 0, 'Read Me - Lisez-moi', b'', lisez)], DATE)
    return chemin, numero, parties, fichiers

if __name__ == '__main__':
    os.makedirs(sys.argv[2], exist_ok=True)
    chemin, numero, parties, fichiers = faire(sys.argv[1], sys.argv[2])
    for f in fichiers: print('%s  %-16s %-33s %8d %8d' % (f[0], ('Control Panels', 'Classic Mac Tools', 'Guides', 'Schemes', 'Tiger')[f[1]], f[12], f[5], f[6]))
    import hashlib
    print('%s : %d octets\nSHA-256 %s' % (chemin, os.path.getsize(chemin), hashlib.sha256(open(chemin, 'rb').read()).hexdigest()))
