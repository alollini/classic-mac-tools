#!/usr/bin/env python3
# faire_installeur.py - « Classic Mac Tools cN.sit » : tout en clair (Alex, 29 déc. 2026). Un dossier : l'installeur, son
# Lisez-moi, et un sous-dossier par outil, avec le sien : on peut s'en servir sans l'installeur. Ni archive dans l'archive,
# ni .bin, rien de comprimé : StuffIt Expander rend des fichiers prêts à ouvrir. (GitHub, lui, n'y perd rien.)
#
#   python3 -I outils/faire_installeur.py downloads <dossier de sortie>
#
# L'installeur n'a en lui que la liste : noms, places, types, dates, un CRC-32 par fourche. Une seule copie de chaque outil.
# Entrées : installeur/Installer cN.bin (Retro68) et, dans downloads/, les .sit des outils ; leurs octets sont ceux des
# archives essayées. Le résultat ne dépend que de ces fichiers (aucune heure du jour) : le même partout, à l'octet près ;
# ce que les labos ont essayé est ce qui se publie.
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
# Posés par l'installeur dans Applications : ni type ni créateur, Tiger les reconnaît à leur extension (essayé par PP).
# Dans le .sit, donc dans leur dossier : type '????', créateur 'trmx' (le Terminal). Sans eux, StuffIt Expander 5.5 leur donne TEXT et
# 'ttxt' (vu par SSS, 28 déc.), et Tiger, qui regarde le créateur avant l'extension, ouvrirait TextEdit [80 %].
# Pas TEXT : Expander n'a alors aucune raison de toucher à leurs fins de ligne.
PROPRE = os.path.join(ici, '..', 'classic-propre')
SECOURS = [('Classic propre.term', 'Classic propre.term'), ('Classic propre.command', 'classic-propre.command')]
def secours():
    t = [(nom, open(os.path.join(PROPRE, source), 'rb').read()) for nom, source in SECOURS]
    assert b'python "Classic propre.command"' in t[0][1], 'le .term ne lance plus le .command sous ce nom'
    return t

PANNEAUX, OUTILS, GUIDES, THEMES, TIGER = range(5)      # les mêmes numéros que dans installeur/installeur.c
POUR_68K, POUR_PPC = 0x100, 0x200                       # avec le lieu : seulement sur ce processeur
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
    ('uxfx', r'UX fixer d\d+\.sit', [(r'UX fixer', PANNEAUX, None), (r'UX fixer d\d+ - Read Me\.txt', GUIDES, 'UX fixer - Read Me')]),
    ('plum', r'Plume d\d+\.sit', [(r'Plume d\d+', OUTILS, None), (r'Plume - .*|Convertir .*', GUIDES, None)]),
    ('plwb', r'PlumeWeb b\d+\.sit', [(r'PlumeWeb b\d+', OUTILS, None), (r'PlumeWeb - .*', GUIDES, None)]),
    ('icnz', r'Iconizer d\d+\.sit', [(r'Iconizer d\d+', OUTILS, None), (r'Iconizer d\d+ - Read Me\.txt', GUIDES, 'Iconizer - Read Me')]),
    ('clea', r'System Folder Cleaner \d+\.sit', [(r'System Folder Cleaner', OUTILS, None), (r'Read Me', GUIDES, 'System Folder Cleaner - Read Me')]),
    ('gaia', r'GaiaBench \d+\.sit', [(r'GaiaBench_68k', OUTILS | POUR_68K, None), (r'GaiaBench_Altivec', OUTILS | POUR_PPC, None), (r'GaiaBench - .*', GUIDES, None)]),
    ('grey', r'Alex grey\.sit', [(r'Alex grey', THEMES, None), (r'Read Me', GUIDES, 'Alex grey - Read Me')]),
]

def crc(octets, ressources): # une fourche de ressources sans ses octets 16 à 255, où Mac OS 8.1 écrit (installeur.c, parcourir)
    return zlib.crc32(octets[:16] + octets[256:] if ressources else octets)

def paquet(dossier, numero):
    """La fourche de données de l'installeur : en-tête, parties, fichiers (installeur.c, « la liste ») ; et les dossiers en clair : [(nom, [(type, créateur, drapeaux, nom, ressources, données, créé, modifié)])]."""
    parties, fichiers, clair = [], [], []
    def mettre(code, lieu, nom, source, f):
        typ, cre, drap, r, d, cree, modifie = f
        fichiers.append((code, lieu, drap, typ, cre, len(d), len(r), crc(d, 0), crc(r, 1), cree, modifie, nom, source))
    for code, motif, regles in PARTIES:
        archive = trouver(dossier, motif)
        parties.append((code, archive[:-4]))
        tout = lire_sit(os.path.join(dossier, archive))
        clair.append((archive[:-4], [(t, c, dr, n, r, d, a, b) for n, (t, c, dr, r, d, a, b) in tout.items()]))
        reste = dict(tout)
        for m, lieu, nom in regles:
            pris = [n for n in reste if re.fullmatch(m, n)]
            assert pris, (archive, m)
            for n in pris: mettre(code, lieu, nom or n, n, reste.pop(n))
        assert not reste, 'oubliés dans %s : %s' % (archive, list(reste))
        assert any('Lisez-moi' in n or 'Read Me' in n or 'LISEZMOI' in n for n in tout), 'pas de Lisez-moi dans ' + archive
    parties.append(('clpr', 'Classic propre'))
    clair.append(('Classic propre', [(b'????', b'trmx', 0, n, b'', o, DATE, DATE) for n, o in secours()]
        + [(b'TEXT', b'ttxt', 0, 'Classic propre - Lisez-moi', b'', sit.texte_ascii(os.path.join(PROPRE, 'Lisez-moi.txt')), DATE, DATE)]))
    for nom, octets in secours(): mettre('clpr', TIGER, nom, nom, (bytes(4), bytes(4), 0, b'', octets, DATE, DATE))
    t = struct.pack('>4shh', b'CMT2', len(parties), len(fichiers)) + pascal(numero, 32)
    for code, nom in parties: t += code.encode() + pascal(nom, 32)
    for f in fichiers:
        t += struct.pack('>4shH4s4sIIIIII', f[0].encode(), *f[1:11]) + pascal(f[11], 32) + pascal(f[12], 32)
    assert len(t) == 40 + 36 * len(parties) + 104 * len(fichiers), len(t)
    return t, parties, fichiers, clair

# L'icône de chaque dossier dit pour quel processeur est son contenu (Alex, 29 déc. ; icones_plateforme.py). System Folder Cleaner est
# en 68k : il marche partout. Neutre : GaiaBench (une application pour chacun, avec son icône) et Alex grey (un thème, pas un programme).
PLATEFORMES = {'uxfx': 'PPC', 'plum': 'PPC', 'plwb': 'PPC', 'icnz': 'PPC', 'clea': 'M68K', 'gaia': None, 'grey': None, 'clpr': 'UNIX'}

def avec_icones(r):
    """L'installeur, et les deux icônes qu'il peut donner à son dossier d'Applications : 'CMTf' 1, M68K ; 2, PPC (installeur.c, habiller)"""
    sys.path.insert(0, ici)
    import icones_plateforme as ip, porte68k
    return porte68k.ecrire(porte68k.lire(r) + [(b'CMTf', k, None, 0, ip.fichier_icone(p, DATE)[4]) for k, p in ((1, 'M68K'), (2, 'PPC'))])

def faire(dossier, sortie):
    chez = os.path.join(ici, '..', 'installeur')
    app = trouver(chez, r'Installer c\d+\.bin')
    numero = re.search(r'c\d+', app).group(0)
    liste, parties, fichiers, clair = paquet(dossier, numero)
    vide, r = sit.lire_macbinary(os.path.join(chez, app))
    assert not vide, 'l\'installeur ne doit pas avoir de fourche de données à lui'
    sys.path.insert(0, ici)
    import icones_plateforme as ip
    noms = {n: c for c, n in parties}
    vetus = [(d, contenu + [ip.fichier_icone(PLATEFORMES[noms[d]], DATE)], ip.PERSO) for d, contenu in clair]
    nom = 'Classic Mac Tools ' + numero
    chemin = os.path.join(sortie, nom + '.sit')
    sit.archive(chemin, nom, [(b'APPL', b'CMTi', sit.HAS_BUNDLE, 'Installer', avec_icones(r), liste),
        (b'TEXT', b'ttxt', 0, 'Read Me - Lisez-moi', b'', sit.texte_ascii(os.path.join(chez, 'Lisez-moi.txt')))] + vetus, DATE)
    return chemin, numero, parties, clair

if __name__ == '__main__':
    os.makedirs(sys.argv[2], exist_ok=True)
    chemin, numero, parties, clair = faire(sys.argv[1], sys.argv[2])
    for d, contenu in clair:
        print(d)
        for f in contenu: print('    %-33s %8d %8d' % (f[3], len(f[5]), len(f[4])))
    import hashlib
    print('%s : %d octets\nSHA-256 %s' % (chemin, os.path.getsize(chemin), hashlib.sha256(open(chemin, 'rb').read()).hexdigest()))
