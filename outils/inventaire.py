#!/usr/bin/env python3
# inventaire.py : ce qu'il y a dans un Dossier Système, et ce que vaut chaque pièce face à la liste unique (ORCHESTRE 008, section 4).
# La liste : nettoyeur/reference.h (versions, preuves) et nettoyeur/known.h (l'inutile), lues ici telles quelles : on ne la recopie nulle part.
# Le même tableau partout, quelle que soit la source ; tout est en lecture seule :
#   image de disque HFS ou HFS+ (.dsk, .img, .iso, avec ou sans partitions), .zip qui en contient une, .sparsebundle, .smi.bin,
#   dossier de Linux (fourches en AppleDouble), et, si « unar » est là, tout ce qu'il ouvre (.sit, .hqx...).
#
#   python3 -I outils/inventaire.py SOURCE...                       un tableau par Dossier Système trouvé
#   python3 -I outils/inventaire.py --listes CIBLE [SOURCE...]      les trois listes : manque, plus vieux, plus récent ; et où prendre
#                                                                   (les sources données, et celles que connaît déjà la liste)
#   python3 -I outils/inventaire.py --preuves CIBLE [SOURCE...]     les lignes « PROOF » de reference.h
#   python3 -I outils/inventaire.py --sortir CHEMIN SOURCE X.bin    une pièce, ses deux fourches, en MacBinary (CHEMIN : celui du tableau)
#   python3 -I outils/inventaire.py --virus SOURCE...               tous les fichiers de la source : portent-ils la marque d'un vieux virus ?
#   python3 -I outils/inventaire.py --comparer DISQUE [DOSSIER]     un disque de travail face à la référence : quoi remplacer, et d'où. Il ne change rien.
#                                                                   DOSSIER : /EMULATION/REFERENCES si rien n'est dit ; il y prend les images de disque
#   options : --systeme 9.2.2 (si la cible a plusieurs Dossiers Système) ; --tout (Préférences, Polices et autres zones personnelles aussi)
#
# LE TABLEAU NOMME CE QU'IL Y A SUR UN DISQUE : pour le labo et pour Alex, jamais dans un dépôt. --preuves, lui, ne dit que des pièces d'Apple.
# Une pièce se reconnaît à deux empreintes, 16 chiffres d'un SHA-256 : D, la fourche de données telle quelle (le code : la même dans toutes
# les langues, le plus souvent) ; R, ses ressources une par une (type, numéro, nom, attributs, octets), pas la fourche brute : le Mac y
# laisse des traces de mémoire à chaque ouverture, deux copies saines n'y sont pas égales à l'octet. R ne compte pas « vers » 2 (le
# paquet qui l'apportait : la même pièce dit « Mac OS 9.0 » ou « Mac OS 9.2.2 ») ni la place gardée d'une fenêtre (wloc, wpos).
# (C) 2026 Alexandre Lollini (alollini) et contributeurs. GPL 2 ou suivante, comme la liste.
import bisect, hashlib, io, os, re, shutil, struct, subprocess, sys, tempfile, unicodedata, zipfile
ICI = os.path.dirname(os.path.abspath(__file__))
u16 = lambda b, o: struct.unpack_from('>H', b, o)[0]
u32 = lambda b, o: struct.unpack_from('>I', b, o)[0]
class Illisible(Exception): pass

# ---------------------------------------------------------------- la liste, lue dans les .h
def chaines(s):
    """les chaînes C d'un morceau de ligne, collées, en octets MacRoman ; None pour 0"""
    m = re.findall(r'"((?:[^"\\]|\\.)*)"', s)
    if not m: return None
    return b''.join(re.sub(rb'\\([0-7]{1,3})', lambda x: bytes([int(x.group(1), 8)]), x.encode('ascii')) for x in m)
NU, SOURCES = [], {}
def nu(nom): return ''.join(NU[c] for c in nom)                  # plain() de known.h : petites lettres sans accent ; ™ et autres : rien
def liste():
    d = os.path.join(ICI, '..', 'nettoyeur'); t = open(os.path.join(d, 'reference.h'), encoding='utf-8').read()
    refs = []
    for m in re.finditer(r'^\t\{ ([A-Z_0-9 |]+), ("(?:[^"\\]|\\.)*"|0), ((?:"(?:[^"\\]|\\.)*"\s*)+|0), ("(?:[^"\\]|\\.)*"), ("(?:[^"\\]|\\.)*"|0), \{ (\w+), (\w+), (\w+) \} \}', t, re.M):
        refs.append(dict(mots=set(m[1].split(' | ')) - {'0'}, tc=chaines(m[2]), noms=chaines(m[3]), nom=chaines(m[4]), francais=chaines(m[5]), v=[int(m[k], 16) for k in (6, 7, 8)]))
    k = open(os.path.join(d, 'known.h'), encoding='ascii').read()
    haut, plus = (chaines(re.search(r'char %s\[\] = (.*);' % x, k)[1]) for x in ('high', 'more'))
    NU[:] = [chr(c + 32) if 65 <= c <= 90 else chr(c) if c < 128 else chr(haut[c - 128]) if c < 160 else '' for c in range(256)]
    for c, l in zip(plus[::2], plus[1::2]): NU[c] = chr(l)
    mots = re.search(r'enum \{ (CARD[A-Z, ]+) \};', k)[1].split(', '); dits = re.findall(r'\{ "[^"]*", ("[^"]*") \}', k[k.index('reasons[]'):k.index('known[]')])
    pourquoi = {m: chaines(d).decode('mac_roman') for m, d in zip(mots, dits)}
    k = k[k.index('} known[] = {'):k.index('/* A letter of a name')]
    k = re.sub(r'/\*.*?\*/', '', k, flags=re.S)
    inutile = [(set(m[1].split(' | ')), pourquoi[m[2]], chaines(m[3]), chaines(m[4])) for m in re.finditer(r'\{ ([A-Z| ]+), ([A-Z]+), ("[^"]*"|0), ((?:"[^"]*"\s*)+|0) \}', k)]
    preuves = {}
    for m in re.finditer(r'^PROOF (\S+)  (.+?)  (\S+) (\S+)  D (\d+) (\w+|-)  R (\d+) (\w+|-)  (\S+)$', t, re.M):
        preuves.setdefault((m[1], nu(m[2].encode('mac_roman'))), []).append(dict(nom=m[2], version=m[3], langue=m[4], d=(int(m[5]), m[6]), r=(int(m[7]), m[8]), source=m[9]))
    if len(refs) < 100 or len(inutile) < 30: sys.exit('reference.h ou known.h : je ne sais plus les lire (%d, %d)' % (len(refs), len(inutile)))
    for m in re.finditer(r'^SOURCE (\w{8})\w*  (\S+)', t, re.M): SOURCES[m[1]] = m[2]
    return refs, inutile, preuves

def commence(nom, ceux, entier):
    n = nu(nom); return any(n == x if entier else n.startswith(x) for x in ceux.decode('ascii').split('|'))
SYSTEMES = {'8.1': (0, 'BASILISK', {'ONLY_PPC', 'ONLY_CLASSIC'}), '9.0.4': (1, 'SSS', {'ONLY_68K', 'ONLY_CLASSIC'}), '9.2.2': (2, 'CLASSIC', {'ONLY_68K'})}  # colonne ; où il tourne ; ce qui n'y a pas de sens

# ---------------------------------------------------------------- ce qui se lit comme un disque
class Fichier:
    def __init__(s, f): s.f = f; f.seek(0, 2); s.taille = f.tell()
    def lire(s, o, n): s.f.seek(o); return s.f.read(n)
class Bandes:
    def __init__(s, chemin):
        t = open(chemin + '/Info.plist', 'rb').read(); g = lambda c: int(re.search(rb'<key>%s</key>\s*<integer>(\d+)' % c, t)[1])
        s.chemin, s.bande, s.taille = chemin, g(b'band-size'), g(b'size')
    def lire(s, o, n):
        r = bytearray()
        while n > 0:
            i, d = divmod(o, s.bande); k = min(n, s.bande - d); b = b''
            if os.path.exists('%s/bands/%x' % (s.chemin, i)):
                with open('%s/bands/%x' % (s.chemin, i), 'rb') as f: f.seek(d); b = f.read(k)
            r += b + bytes(k - len(b)); o += k; n -= k
        return bytes(r)

class Fourche:
    """une fourche lue sur place, d'après ses morceaux (début, longueur) sur le disque : une image de disque peut y dormir"""
    def __init__(s, d, morceaux, taille): s.d, s.m, s.taille = d, morceaux, taille
    def lire(s, o, n):
        r = bytearray(); n = max(0, min(n, s.taille - o))
        for a, l in s.m:
            if n and o < l: k = min(n, l - o); r += s.d.lire(a + o, k); o += k; n -= k
            o -= l
            if not n: break
        return bytes(r)

class Piece:
    """un fichier du Mac : chemin (noms MacRoman), type, créateur, drapeaux, et de quoi lire ses fourches"""
    def __init__(s, chemin, tc, drapeaux, longueurs, lire): s.chemin, s.nom, s.tc, s.drapeaux, s.long, s.lire, s._r = chemin, chemin[-1], tc, drapeaux, longueurs, lire, None
    def data(s): return s.lire(0)
    def flux(s): return Fichier(io.BytesIO(s.data()))
    def ressources(s):
        """[(type, numéro, nom, attributs, octets)] ; Illisible si la carte ment ou si un octet manque"""
        if s._r is None:
            b = s.lire(1); s._r = []
            if b:
                try:
                    do, co, dl, cl = struct.unpack_from('>4I', b); c = b[co:co + cl]; tl, nl = struct.unpack_from('>HH', c, 24)
                    if len(c) != cl or do + dl > len(b): raise Illisible('coupée')
                    for k in range((u16(c, tl) + 1) & 0xFFFF):
                        t, n, ro = struct.unpack_from('>4sHH', c, tl + 2 + 8 * k)
                        for j in range(n + 1):
                            i, no, ad = struct.unpack_from('>hHI', c, tl + ro + 12 * j); o = do + (ad & 0xFFFFFF); l = u32(b, o)
                            if o + 4 + l > do + dl: raise Illisible('ressource coupée')
                            s._r.append((t, i, b'' if no == 0xFFFF else c[nl + no + 1:nl + no + 1 + c[nl + no]], ad >> 24 & 0x7C, b[o + 4:o + 4 + l]))
                except (struct.error, IndexError): s._r = None; raise Illisible('carte des ressources')
        return s._r
    def version(s):
        """(numéro BCD, texte court, langue) d'après « vers » 1"""
        for t, i, _, _, d in s.ressources():
            if t == b'vers' and i == 1 and len(d) >= 7:
                n = '%x.%x' % (d[0], d[1] >> 4) + ('.%x' % (d[1] & 15) if d[1] & 15 else '')
                if d[2] in (0x20, 0x40, 0x60): n += {0x20: 'd', 0x40: 'a', 0x60: 'b'}[d[2]] + '%x' % d[3]
                return u16(d, 0), n, {0: 'US', 1: 'FR', 2: 'GB', 3: 'DE', 4: 'IT', 7: 'SE', 8: 'ES', 37: 'WW', 91: 'FR'}.get(u16(d, 4), str(u16(d, 4)))
        return 0, '-', '-'
    def empreintes(s):
        h = hashlib.sha256()
        for t, i, n, a, d in sorted(r for r in s.ressources() if r[0] not in (b'wloc', b'wpos') and r[:2] != (b'vers', 2)): h.update(struct.pack('>4shBB', t, i, a, len(n)) + n + struct.pack('>I', len(d)) + d)
        return (s.long[0], hashlib.sha256(s.data()).hexdigest()[:16] if s.long[0] else '-'), (s.long[1], h.hexdigest()[:16] if s.long[1] else '-')

class DansTome(Piece):
    """une pièce serrée dans l'archive d'un installeur d'Apple (« Tome ») : nom, version et tailles se lisent, pas les octets ; l'installeur la sort"""
    def version(s): return s.v
    def empreintes(s): return tuple((n, '(tome)' if n else '-') for n in s.long)
def tome(p):
    x = p.data()
    for e in range(32, 32 + 128 * u32(x, 28), 128) if x[:4] == b'kc\0\1' and len(x) > 32 + 128 * u32(x, 28) else ():
        n = x[e + 11:e + 11 + min(x[e + 10], 31)]; q = DansTome(p.chemin + [n], x[e + 42:e + 50], 0, (u32(x, e + 64), u32(x, e + 80)), lambda g: b'')
        q.v = u16(x, e + 58), bcd(u16(x, e + 58)), '-'; yield q

class Volume:
    """HFS, ou HFS+ (aussi dans son enveloppe HFS) : le catalogue entier, puis les fourches à la demande"""
    def __init__(s, d, base):
        s.d, s.base = d, base; h = d.lire(base + 1024, 512); s.plus = h[:2] in (b'H+', b'HX')
        if h[:2] == b'BD' and h[124:126] in (b'H+', b'HX'): s.base += u16(h, 28) * 512 + u16(h, 126) * u32(h, 20); h = d.lire(s.base + 1024, 512); s.plus = True
        if not s.plus and h[:2] != b'BD': raise Illisible('ni HFS ni HFS+')
        s.etendues = {}
        if s.plus:
            s.bloc, s.debut = u32(h, 40), s.base; x, c = ((struct.unpack_from('>Q', h, o)[0], struct.unpack_from('>16I', h, o + 16)) for o in (192, 272))
        else:
            s.bloc, s.debut = u32(h, 20), s.base + u16(h, 28) * 512; x, c = ((u32(h, o), struct.unpack_from('>6H', h, o + 4)) for o in (130, 146))
        for cle, r in s.feuilles(s.fourche(3, 0, *x)):                      # la suite des fichiers en plus de 8 (3) morceaux
            if s.plus: s.etendues.setdefault((u32(cle, 4), cle[2]), []).append((u32(cle, 8), struct.unpack_from('>16I', r)))
            else: s.etendues.setdefault((u32(cle, 2), cle[1]), []).append((u16(cle, 6), struct.unpack_from('>6H', r)))
        s.dossiers, s.fichiers = {1: (0, b'')}, []
        for cle, r in s.feuilles(s.fourche(4, 0, *c)):
            if s.plus:
                g, parent, nom = u16(r, 0), u32(cle, 2), unicodedata.normalize('NFC', cle[8:8 + 2 * u16(cle, 6)].decode('utf-16-be', 'replace')).encode('mac_roman', 'replace')
                if g == 1: s.dossiers[u32(r, 8)] = (parent, nom)
                elif g == 2: s.fichiers.append((parent, nom, u32(r, 8), r[48:56], u16(r, 56), [(struct.unpack_from('>Q', r, o)[0], struct.unpack_from('>16I', r, o + 16)) for o in (88, 168)]))
            else:
                g, parent, nom = r[0], u32(cle, 2), cle[7:7 + cle[6]]
                if g == 1: s.dossiers[u32(r, 6)] = (parent, nom)
                elif g == 2: s.fichiers.append((parent, nom, u32(r, 20), r[4:12], u16(r, 12), [(u32(r, 26), struct.unpack_from('>6H', r, 74)), (u32(r, 36), struct.unpack_from('>6H', r, 86))]))
    def flux(s, numero, genre, longueur, morceaux):
        m = [x for x in zip(morceaux[::2], morceaux[1::2]) if x[1]]; eu = sum(n for _, n in m)
        for debut, suite in sorted(s.etendues.get((numero, 0xFF if genre else 0), [])):
            if debut >= eu: p = [x for x in zip(suite[::2], suite[1::2]) if x[1]]; m += p; eu += sum(n for _, n in p)
        return Fourche(s.d, [(s.debut + b * s.bloc, n * s.bloc) for b, n in m], longueur)
    def fourche(s, *f):
        r = s.flux(*f).lire(0, f[2])
        if len(r) < f[2]: raise Illisible('fourche coupée')
        return r
    def feuilles(s, b):
        if len(b) < 512: return
        t, n, vus = u16(b, 32), u32(b, 24), set()
        while n and n not in vus and (n + 1) * t <= len(b):
            vus.add(n); f = b[n * t:(n + 1) * t]; n = u32(f, 0)
            for i in range(u16(f, 10)):
                a, z = u16(f, t - 2 - 2 * i), u16(f, t - 4 - 2 * i); r = f[a:z]
                k = 2 + u16(r, 0) if s.plus else 1 + r[0]; yield r[:k], r[k + (k & 1):]
    def pieces(s):
        chemins = {}
        def chemin(i):
            if i not in chemins: p, n = s.dossiers.get(i, (0, b'?')); chemins[i] = [] if i <= 1 or not p else chemin(p) + [n]
            return chemins[i]
        for parent, nom, numero, tc, drap, f in s.fichiers:
            p = Piece(chemin(parent)[1:] + [nom], tc, drap, (f[0][0], f[1][0]), lambda g, numero=numero, f=f: s.fourche(numero, g, *f[g]))
            p.flux = lambda numero=numero, f=f: s.flux(numero, 0, *f[0]); yield p

def dossier(racine):
    """un dossier de Linux, les ressources dans « ._x », ou dans « x.rsrc » comme les pose unar"""
    for r, _, noms in os.walk(racine):
        for n in sorted(noms):
            if n.startswith('._') or (n.endswith('.rsrc') and n[:-5] in noms): continue
            def fourches(p=os.path.join(r, n), a=next((os.path.join(r, x) for x in ('._' + n, n + '.rsrc') if x in noms), None)):
                e = {}
                if a:
                    b = open(a, 'rb').read()
                    if b[:4] == b'\0\5\x16\7': e = {i: b[o:o + l] for i, o, l in (struct.unpack_from('>3I', b, 26 + 12 * k) for k in range(u16(b, 24)))}
                return p, e.get(2, b''), e.get(9, bytes(32))
            p, rs, fi = fourches()
            yield Piece([unicodedata.normalize('NFC', x).encode('mac_roman', 'replace') for x in os.path.relpath(p, racine).split(os.sep)], fi[:8], u16(fi, 8),
                        (os.path.getsize(p), len(rs)), lambda g, f=fourches: f()[1] if g else open(f()[0], 'rb').read())

def macbinaire(d):
    """la pièce d'un MacBinary, ou None"""
    h = d.lire(0, 128)
    if len(h) < 128 or h[0] or h[74] or not 0 < h[1] < 64 or h[122] not in (0, 129, 130): return None
    l = u32(h, 83), u32(h, 87)
    return Piece([h[2:2 + h[1]]], h[65:73], h[73] << 8 | h[101], l, lambda g: d.lire(128 + (l[0] + 127) // 128 * 128 if g else 128, l[g])) if 128 + sum(l) <= d.taille else None
class Ndif:
    """l'image d'Apple Disk Copy 6 (« .smi », « .img ») : la ressource « bcem » dit ses blocs, vides, bruts, ou serrés par ADC ; défaits à la demande"""
    def __init__(s, b, x):
        s.x, s.taille, s.faits = x, 512 * u32(b, 68), {}
        s.blocs = [(512 * (a >> 8), a & 255, o, l) for a, o, l in (struct.unpack_from('>3I', b, 128 + 12 * k) for k in range(u32(b, 124)))]
        if any(g not in (0, 2, 0x83, 0xFF) for _, g, _, _ in s.blocs): raise Illisible('image serrée autrement que par ADC')
        s.debuts = [a for a, _, _, _ in s.blocs]
    def adc(s, e):
        c, i, l = bytearray(), 0, len(e)
        while i < l:
            n = e[i]
            if n & 0x80: c += e[i + 1:i + 2 + (n & 127)]; i += 2 + (n & 127); continue
            if n & 0x40: n, loin, i = (n & 63) + 4, (e[i + 1] << 8 | e[i + 2]) + 1, i + 3
            else: n, loin, i = (n >> 2) + 3, ((n & 3) << 8 | e[i + 1]) + 1, i + 2
            q = len(c) - loin; c += c[q:q + n] if loin >= n else (c[q:] * (n // loin + 1))[:n]
        return bytes(c)
    def lire(s, o, n):
        r = bytearray(); n = max(0, min(n, s.taille - o))
        while n:
            k = bisect.bisect_right(s.debuts, o) - 1; a, g, p, l = s.blocs[k]; fin = s.debuts[k + 1] if k + 1 < len(s.blocs) else s.taille
            if k not in s.faits:
                if len(s.faits) > 200: s.faits.pop(next(iter(s.faits)))
                s.faits[k] = s.x.lire(p, l) if g == 2 else s.adc(s.x.lire(p, l)) if g == 0x83 else b''
            m = min(n, fin - o); b = s.faits[k][o - a:o - a + m]; r += b + bytes(m - len(b)); o += m; n -= m
        return bytes(r)
def image(p):
    """le disque qui dort dans une pièce (Disk Copy 6 ou 4.2, ou brut), ou None"""
    b = next((d for t, _, _, _, d in p.ressources() if t == b'bcem'), None); x = p.flux()
    return Ndif(b, x) if b else Fourche(x, [(84, x.taille - 84)], x.taille - 84) if p.tc == b'dImgdCpy' else x

MENAGE = []                                                      # les dossiers de passage, défaits à la fin
def ouvrir(chemin):
    """toutes les pièces d'une source, et celles des images de disque et des installeurs d'Apple qui s'y trouvent"""
    r = list(lire_source(chemin))
    for p in r:                                                  # (r s'allonge en route : une image dans une image)
        if p.tc[:4] in (b'rohd', b'dImg') or p.tc == b'APPLoneb':
            try: dedans = volumes(image(p))[0]
            except (Illisible, struct.error, IndexError): continue
            for q in dedans: q.chemin = p.chemin + q.chemin; r.append(q)
    return r + [q for p in r if p.tc == b'idcpkakc' for q in tome(p)]
def volumes(d):
    """(les pièces des volumes HFS et HFS+ d'un disque, ce qui a empêché d'en lire un)"""
    debuts, r, erreur = [0], [], None
    if d.lire(512, 2) == b'PM':
        debuts = [512 * u32(p, 8) for p in (d.lire(512 * (i + 1), 512) for i in range(min(u32(d.lire(512, 8), 4), 64))) if p[48:58] == b'Apple_HFS\0']
    for b in debuts:
        try: r += Volume(d, b).pieces()
        except Illisible as e: erreur = e
    return r, erreur
def lire_source(chemin):
    if os.path.isdir(chemin):
        if os.path.exists(chemin + '/Info.plist') and os.path.isdir(chemin + '/bands'): d = Bandes(chemin)
        else: return list(dossier(chemin))
    elif zipfile.is_zipfile(chemin):
        z = zipfile.ZipFile(chemin); m = max((x for x in z.infolist() if not x.filename.startswith('__MACOSX')), key=lambda x: x.file_size)
        f = tempfile.TemporaryFile()                             # (l'image, sortie à côté : on y va et vient)
        with z.open(m) as e: shutil.copyfileobj(e, f, 1 << 20)
        d = Fichier(f)
    else:
        d = Fichier(open(chemin, 'rb')); p = macbinaire(d); d = image(p) if p else d
    r, erreur = volumes(d)
    if r: return r
    if not isinstance(d, Bandes) and shutil.which('unar'):
        t = tempfile.mkdtemp(); MENAGE.append(t)
        if subprocess.run(['unar', '-q', '-f', '-k', 'hidden', '-o', t, chemin], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0: return list(dossier(t))
    sys.exit('ILLISIBLE  %s : %s (une archive StuffIt demande « unar »)' % (os.path.basename(chemin), erreur))

# ---------------------------------------------------------------- juger
REFS, INUTILE, PREUVES = liste()
def zone(nom):
    """0 Extensions, 1 Tableaux de bord, +2 si désactivés ; None : ailleurs"""
    n = nu(nom); f = 0 if n.startswith('extensions') else 1 if n.startswith(('control panels', 'tableaux de bord', 'tabl. de bord')) else None
    return f if f is None or n in ('extensions', 'control panels', 'tableaux de bord') else f + 2 if 'disabled' in n or 'desactiv' in n else None
def numero_de(p, f, colonne):
    """la ligne de reference.h, comme is_reference() dans le nettoyeur ; colonne None : n'importe lequel des trois systèmes"""
    for k, r in enumerate(REFS):
        if (colonne is None or r['v'][colonne]) and (f is None or ('PANEL' in r['mots']) == bool(f & 1)) and (not r['tc'] or p.tc.startswith(r['tc'])) and (not r['noms'] or commence(p.nom, r['noms'], True)): return k
def inutile(nom, tc, ou):
    for mots, pourquoi, t, noms in INUTILE:
        if (ou in mots or 'ALL' in mots) and ((tc[4:] == t[4:] and (t[:1] == b' ' or tc[:4] == t[:4])) if t else commence(nom, noms, 'EXACT' in mots)): return pourquoi + (' (au choix)' if 'CHOICE' in mots else '')
def systemes(pieces):
    """[(chemin du Dossier Système, sa version, ses pièces)] : un dossier où se trouve un fichier « zsys »"""
    r = []
    for p in pieces:
        if p.tc == b'zsysMACS' and p.long[1] > 1000000:          # (celui de Mac OS X, qui en porte le nom, n'a que 256 Ko)
            n = len(p.chemin) - 1; v = (0, '?')
            for q in pieces:                                     # 9.0.4 est un 9.0 mis à jour : son System dit 9.0, System Resources dit 9.0.4
                if q.chemin[:-1] == p.chemin[:-1] and q.tc in (b'zsysMACS', b'zsyrMACS'):
                    try: v = max(v, q.version()[:2])
                    except Illisible: pass
            r.append((p.chemin[:-1], v[1], [q for q in pieces if q.chemin[:n] == p.chemin[:n]]))
    return r
PERSONNEL = ('preferences', 'polices', 'fonts', 'apple menu items', 'dossier menu pomme', 'help', 'favorites', 'favoris', 'documents recents', 'recent ', 'applications recentes', 'serveurs recents', 'internet search', 'launcher', 'lanceur',
             'startup items', 'ouverture au demarrage', 'shutdown items', 'fermeture', 'claris', 'application support', 'users', 'servers', 'serveurs', 'appearance', 'apparence', 'printmonitor')
def lire_zone(p, racine):
    """(sous-dossier, zone) d'une pièce dans son Dossier Système"""
    c = p.chemin[len(racine):-1]; return ':'.join(x.decode('mac_roman') for x in c), zone(c[0]) if len(c) == 1 else None
# Les marques des vieux virus du Mac (ORCHESTRE 012, 5a) : une seule liste, nettoyeur/virus.h, lue telle quelle ; elle dit d'où elles viennent
# et ceux qui n'y sont pas. Pas un antivirus. Trouvé le 29 déc. 2026 : « nVIR » 1 seul, 428 octets, inerte, dans neuf fichiers de l'iso d'Alex.
def marques():
    t = open(os.path.join(ICI, '..', 'nettoyeur', 'virus.h'), encoding='utf-8').read(); c = lambda x: x.encode('ascii')
    m = [(c(n), c(g), None if i == 'ANY' else int(i), int(a), int(b), motif(x), c(f)) for n, g, i, a, b, x, f in re.findall(r'^\t\{ "([^"]+)", "(.{4})", (ANY|-?\d+), (\d+), (\d+), "([^"]*)", "([^"]*)" \},', t, re.M)]
    o = [(c(n), c(i), c(f), p == '1') for n, i, f, p in re.findall(r'^\t\{ "([^"]+)", "([^"]+)", "([^"]*)", ([01]) \},', t, re.M)]
    if len(m) != t[t.index('marks[] = {'):t.index('MARKS =')].count('\n\t{ ') or len(o) != 8: sys.exit('virus.h : je ne sais plus le lire (%d, %d)' % (len(m), len(o)))
    return m, o
def motif(x):
    """les octets d'une marque (virus.h) en expression régulière"""
    debut = b'\\A(?s:.{%d})' % int(x[1:3], 16) if x[:1] == '@' else b''; x = x[3:] if debut else x
    return re.compile(debut + b''.join(b'.*?' if t == '*' else b'.{%d}' % int(t[1], 16) if t[0] == '#' else re.escape(bytes.fromhex(t)) for t in re.findall(r'\*|#.|..', x)), re.S) if x else None
MARQUES, CHOSES = marques()
def virus(p):
    """le nom de ce dont cette pièce porte la marque, ou ''"""
    for n, nom, f, cache in CHOSES:
        if (not f or p.tc[:4] == f) and (p.nom[1:] == nom and p.nom[0] < 32 if cache else p.nom == nom): return 'virus ' + n.decode()
    l = p.ressources()
    for t, i, _, _, d in l:
        for n, g, k, bas, haut, x, f in MARQUES:
            if t == g and k in (None, i) and bas <= len(d) <= haut and (not f or p.tc[:4] == f) and (not x or x.search(d)):
                return 'virus ' + n.decode() + (', un reste inerte' if g == b'nVIR' and not any(r[:2] in ((b'CODE', 256), (b'INIT', 32)) for r in l) else '')
    return ''
def chercher_virus(source):
    """tous les fichiers de la source, pas le seul Dossier Système ; vrai : rien"""
    n, illisibles, trouves = 0, 0, []
    for p in ouvrir(source):
        n += 1
        try: v = virus(p)
        except Illisible: illisibles += 1; continue
        if v: trouves.append((v, ':'.join(affiche(x) for x in p.chemin)))
    nom = os.path.basename(source.rstrip('/'))
    for v, c in trouves: print('MARQUE  %s  %s' % (v[6:], c))
    print('%s : %s ; %d fichiers lus, %d illisibles ; %d marques connues (nettoyeur/virus.h dit lesquels manquent ; les archives rangées dans la source ne sont pas ouvertes)'
          % (nom, '%d marqués' % len(trouves) if trouves else 'aucune marque de virus', n, illisibles, len(MARQUES) + len(CHOSES)))
    return not trouves
def apple(p):
    try: return any(t == b'vers' and b'Apple Comp' in d for t, _, _, _, d in p.ressources())
    except Illisible: return False
def powerpc_seul(p):
    """du code PowerPC (« cfrg ») et rien pour un 68k : inutile sous un 8.1 de Basilisk II"""
    t = {r[0] for r in p.ressources()} if p.long[1] else set()
    return b'cfrg' in t and not t & {b'CODE', b'INIT', b'cdev', b'DRVR', b'PACK', b'proc'} and not any(x[0] == b'cfrg' and b'm68k' in x[4] for x in p.ressources())
def fiche(p, f, colonne):
    """tout ce qui se lit d'une pièce : sans jamais s'arrêter sur un fichier abîmé"""
    try: v, d, faute = p.version(), p.empreintes(), virus(p)
    except Illisible as e: v, d, faute = (0, '?', '-'), ((p.long[0], '?'), (p.long[1], '?')), str(e)
    return dict(p=p, v=v, e=d, faute=faute, ref=numero_de(p, f, colonne) if f is not None and colonne is not None else None)
def bcd(v): return '%x.%x' % (v >> 8, v >> 4 & 15) + ('.%x' % (v & 15) if v & 15 else '')
def affiche(b): return ''.join(c if c.isprintable() else '.' for c in b.decode('mac_roman'))
def nom_de(k, langue='FR'): return affiche(REFS[k]['nom'])
def lieu_de(k): return ('Control Panels:' if 'PANEL' in REFS[k]['mots'] else 'Extensions:') + nom_de(k)
def preuve(lieu, systeme, e):
    """« prouvée » : à l'octet une pièce de la liste ; « code » : son code seul (autre langue, ou réglages gardés dedans)"""
    l = PREUVES.get((systeme, nu(lieu.encode('mac_roman', 'replace'))), [])
    return 'prouvée' if any(x['d'] == e[0] and x['r'][1] == e[1][1] for x in l) else 'code' if e[0][0] and any(x['d'] == e[0] for x in l) else 'autre' if l else ''

def tableau(titre, racine, systeme, pieces, tout):
    colonne, ou, sans = SYSTEMES.get(systeme, (None, None, set())); vus, autres, lignes, compte, perso = set(), {nu(lieu_de(k).encode('mac_roman')) for k in range(len(REFS))}, [], {}, 0
    for p in pieces:
        lieu, f = lire_zone(p, racine)
        if p.drapeaux & 0x4000 and p.nom.startswith(b'Icon'): continue
        if not tout and lieu and commence(lieu.split(':')[0].encode('mac_roman'), '|'.join(PERSONNEL).encode(), False): perso += 1; continue
        x = fiche(p, f, colonne); note = ''; k = x['ref']; i = inutile(p.nom, p.tc, ou) if f in (0, 1) and ou else None
        if f in (0, 1) and colonne is not None: vus |= {j for j, r in enumerate(REFS) if ('PANEL' in r['mots']) == bool(f) and (j == k or nu(p.nom) in (nu(r['nom']), nu(r['francais'] or r['nom'])))}
        if x['faute']: etat, note = 'VIRUS' if 'virus' in x['faute'] else 'ABIME', x['faute']
        elif i: etat, note = 'inutile', i
        elif k is None:
            chemin = (lieu + ':' if lieu else '') + affiche(p.nom); la = nu(chemin.encode('mac_roman', 'replace')); autres.add(la); l = PREUVES.get((systeme, la), [])
            sur = preuve(chemin, systeme, x['e']); etat = 'bon' if sur in ('prouvée', 'code') else 'différent' if l else '' if f is None else 'hors liste'
            note = sur if etat == 'bon' else 'liste ' + ', '.join(sorted({y['version'] for y in l})) if l else 'Apple' if etat and apple(p) else ''
        else:
            v = REFS[k]['v'][colonne]; etat = 'bon' if x['v'][0] == v else 'plus vieux' if x['v'][0] < v else 'plus récent'
            note = ('référence ' + bcd(v) if etat != 'bon' else '') + ('  ' if etat != 'bon' else '') + preuve(lieu_de(k), systeme, x['e'])
        compte[etat] = compte.get(etat, 0) + 1
        lignes.append((lieu, nu(p.nom), '%-11s %-32s %-9s %-3s %-9s %9d %-16s %9d %-16s %s' % (etat, affiche(p.nom), x['v'][1], x['v'][2], affiche(p.tc), *x['e'][0], *x['e'][1], note)))
    print('\n%s\n%s, Mac OS %s, %d fichiers%s' % ('=' * 150, titre, systeme, len(lignes), ' (%d dans les zones personnelles, passés : --tout)' % perso if perso else ''))
    if colonne is None: print('Pas de référence pour ce Mac OS : 8.1, 9.0.4 et 9.2.2 en ont une.')
    avant = None
    for lieu, _, l in sorted(lignes):
        if lieu != avant: print('\n[%s]\n%-11s %-32s %-9s %-3s %-9s %9s %-16s %9s %-16s' % (lieu or 'Dossier Système', '', 'nom', 'version', 'lg.', 'type', 'données', 'D', 'ressources', 'R')); avant = lieu
        print(l.rstrip())
    if colonne is not None:
        m = absentes(vus, colonne, ou, sans); compte['absent'] = len(m); print('\n[absent, face à la référence]')
        for k in m: print('%-11s %-32s %s' % ('absent', nom_de(k), bcd(REFS[k]['v'][colonne])))
        reste = [l[0] for (q, n), l in PREUVES.items() if q == systeme and n not in autres]
        if reste: print('\n[absent, autres pièces d\'Apple de la liste, à ce nom et à cette place]\n' + '\n'.join('%-11s %-32s %s' % ('absent', x['nom'], x['version']) for x in reste))
    print('\nEn bref : ' + ', '.join('%s %d' % (k or 'sans avis', n) for k, n in sorted(compte.items())))
def absentes(vus, colonne, ou, sans):
    return [k for k, r in enumerate(REFS) if r['v'][colonne] and k not in vus and not r['mots'] & sans and not any(inutile(n, r['tc'] if r['tc'] and len(r['tc']) == 8 else b' ' * 8, ou) for n in (r['nom'], r['francais'] or r['nom']))]

# ---------------------------------------------------------------- d'un disque aux autres
def cible(chemin, voulu):
    """le Dossier Système à juger : celui de la version voulue ; s'il y en a plusieurs, le plus garni"""
    l = [x for x in systemes(ouvrir(chemin)) if x[1] in SYSTEMES and voulu in (None, x[1])]
    if len({x[1] for x in l}) != 1: sys.exit('%s : %d Dossiers Système à référence ; --systeme 8.1, 9.0.4 ou 9.2.2 ?' % (os.path.basename(chemin), len(l)))
    return max(l, key=lambda x: len(x[2]))
def cle(p): return p.tc, nu(p.nom), p.nom
def meilleures(k, c, reserve, m68k=False):
    """où trouver cette pièce : (version, source, chemin, empreintes), la plus récente d'abord, une ligne par contenu"""
    r, vues, noms = [], set(), {nu(x) for x in ((REFS[k]['nom'], REFS[k]['francais'] or b'') if k is not None else ()) + ((c[2],) if c else ()) if x}
    for source, ref, parcle in reserve:
        for x in ref.get(k, []) if k is not None else parcle.get(c, []):
            if x['faute'] or (x['e'], source) in vues or (k is not None and not REFS[k]['noms'] and nu(x['p'].nom) not in noms) or (m68k and x['e'][0][1] != '(tome)' and powerpc_seul(x['p'])): continue
            vues.add((x['e'], source)); r.append((x['v'], source, ':'.join(affiche(n) for n in x['p'].chemin), x['e']))
    donnees = {s for s, _, _ in reserve}                         # et la liste même : ses preuves disent quelle version est dans quel fichier
    for (sy, _), l in PREUVES.items():
        for x in l:
            lieu, _, n = x['nom'].rpartition(':'); d = SOURCES.get(x['source'], x['source']); v = re.match(r'(\d+)[.](\d)(?:[.](\d))?', x['version'])
            if not v or d in donnees or (x['d'], x['r'][1], d) in vues or nu(n.encode('mac_roman')) not in noms or (k is not None and lieu != ('Control Panels' if 'PANEL' in REFS[k]['mots'] else 'Extensions')): continue
            vues.add((x['d'], x['r'][1], d)); r.append(((int(v[1], 16) << 8 | int(v[2]) << 4 | int(v[3] or 0), x['version'], x['langue']), d, x['nom'] + (' (PowerPC seul ?)' if m68k and sy != '8.1' else ''), (x['d'], x['r'])))
    return sorted(r, key=lambda x: -x[0][0])
# Dans Tiger, Classic Startup.app garde ses pièces en deux : le code (UniversalForks), les textes de chaque langue (.lproj). Une moitié n'est pas une pièce.
def reserve(sources, voulues):
    """les pièces qui nous intéressent, partout dans chaque source, même hors d'un Dossier Système"""
    r = []
    for s in sources:
        ref, parcle = {}, {}
        for p in ouvrir(s):
            f = zone(p.chemin[-2]) if len(p.chemin) > 1 else None; k = numero_de(p, f if f is not None else 1 if p.tc[:4] in (b'cdev', b'APPC') else 0, None)
            if k is None and cle(p) not in voulues: continue
            x = fiche(p, None, None); parcle.setdefault(cle(p), []).append(x)
            if k is not None: ref.setdefault(k, []).append(x)
        r.append((os.path.basename(s.rstrip('/')), ref, parcle))
    return r
def listes(chemin, voulu, sources, recents=True):
    racine, systeme, pieces = cible(chemin, voulu); colonne, ou, sans = SYSTEMES[systeme]; la, vus = [], set()
    for p in pieces:
        _, f = lire_zone(p, racine)
        if f not in (0, 1) or inutile(p.nom, p.tc, ou): continue
        x = fiche(p, f, colonne)
        if x['ref'] is not None or x['faute'] or apple(p): la.append(x)      # (ce qui n'est pas d'Apple : l'affaire d'Alex)
        vus |= {j for j, r in enumerate(REFS) if ('PANEL' in r['mots']) == bool(f) and (j == x['ref'] or nu(p.nom) in (nu(r['nom']), nu(r['francais'] or r['nom'])))}
    res = reserve(sources, {cle(x['p']) for x in la})
    def ou_prendre(k, c, mini, strict=False):
        l = [m for m in meilleures(k, c, res, systeme == '8.1') if (m[0][0] > mini if strict else m[0][0] >= mini)]
        entieres = [m for m in l if not re.search(r'UniversalForks|[.]lproj:', m[2])]; hautes = [m for m in l if m[0][0] > max([e[0][0] for e in entieres], default=0)]
        for v, source, ch, e in entieres[:3]: print('      %-7s %-3s %s : %s   D %d %s   R %d %s' % (v[1], v[2], source, ch, *e[0], *e[1]))
        if hautes: print('      %-7s     %s : en deux moitiés dans Classic Startup.app ; Classic l\'assemble à son démarrage (« Update »)' % (hautes[0][0][1], hautes[0][1]))
        return bool(l)
    print('\nMac OS %s : les trois listes. Cible : %s : %s\n' % (systeme, os.path.basename(chemin.rstrip('/')), ':'.join(affiche(x) for x in racine)))
    print('1. CE QUI MANQUE'); m = absentes(vus, colonne, ou, sans)
    for k in m:
        v = REFS[k]['v'][colonne]; print('   %s, %s' % (nom_de(k), bcd(v)))
        if not ou_prendre(k, None, v): print('      INTROUVABLE' + ''.join(' (plus vieux : %s, %s)' % (x[0][1], x[1]) for x in meilleures(k, None, res)[:1]))
    if not m: print('   rien')
    print('\n2. CE QUI EST PLUS VIEUX QUE LA RÉFÉRENCE, OU ABÎMÉ'); n = 0
    for x in la:
        k = x['ref']
        if x['faute'] or (k is not None and x['v'][0] < REFS[k]['v'][colonne]):
            n += 1; v = REFS[k]['v'][colonne] if k is not None else 0; print('   %s : %s, référence %s %s' % (affiche(x['p'].nom), x['v'][1], bcd(v), x['faute']))
            if not ou_prendre(k, cle(x['p']), v): print('      INTROUVABLE')
    if not n: print('   rien')
    if not recents: return
    print('\n3. CE QUI EXISTE EN PLUS RÉCENT, À PROUVER SUR CE SYSTÈME AVANT DE LE PRENDRE'); n = 0
    for x in la:
        k = x['ref']; mini = max(x['v'][0], REFS[k]['v'][colonne] if k is not None else 0)
        if x['v'][0] and any(q[0][0] > mini for q in meilleures(k, cle(x['p']), res, systeme == '8.1')): n += 1; print('   %s : %s ici' % (affiche(x['p'].nom), x['v'][1])); ou_prendre(k, cle(x['p']), mini, True)
    if not n: print('   rien')

# ORCHESTRE 014, 5. La référence : un disque du dossier dont le nom commence par « Reference », au même Mac OS. Tant qu'il n'y en a pas, la liste
# (reference.h) en tient lieu, et c'est dit. Le disque de travail n'est jamais écrit : les pièces se remplacent dans Mac OS, par le nettoyeur.
def comparer(chemin, voulu, ou):
    if not os.path.isdir(ou): sys.exit('%s : pas de dossier de références ; le donner après le disque' % ou)
    racine, systeme, pieces = cible(chemin, voulu); colonne = SYSTEMES[systeme][0]; sources, modele = [], None
    for r, d, f in os.walk(ou):
        bandes = [x for x in d if x.endswith('.sparsebundle')]; d[:] = sorted(x for x in d if x not in bandes)
        for n in sorted(bandes + [x for x in f if re.search(r'[.](dsk|img|iso|hfv|toast|smi[.]bin)$', x, re.I) and not x.startswith('._')]):
            p = os.path.join(r, n)
            if os.path.realpath(p) == os.path.realpath(chemin): continue
            try: l = systemes(ouvrir(p))
            except (SystemExit, Illisible, OSError, struct.error, IndexError, ValueError) as e: print('PASSÉ  %s : %s' % (n, e)); continue
            sources.append(p)
            if n.lower().startswith('reference'):
                for c in l:
                    if c[1] == systeme and modele is None: modele = (n, c)
    print('Disque : %s, Mac OS %s. Lu seulement, rien n\'y est changé.' % (os.path.basename(chemin.rstrip('/')), systeme))
    print('Référence : ' + (modele[0] if modele else 'pas encore de disque « Reference » en %s dans %s ; la liste du nettoyeur en tient lieu' % (systeme, ou)))
    print('Pièces cherchées dans : ' + (', '.join(os.path.basename(x) for x in sources) or 'rien de lisible'))
    listes(chemin, systeme, sources, False)
    print('\n3. MÊME VERSION, MAIS UN AUTRE CODE QUE CELUI DE LA RÉFÉRENCE'); n = 0
    if modele:
        la = {}
        for p in modele[1][2]:
            k = numero_de(p, lire_zone(p, modele[1][0])[1], colonne)
            if k is not None and lire_zone(p, modele[1][0])[1] in (0, 1): la[k] = (p, fiche(p, None, None))
        for p in pieces:
            f = lire_zone(p, racine)[1]; k = numero_de(p, f, colonne) if f in (0, 1) else None
            if k not in la: continue
            x, (q, y) = fiche(p, None, None), la[k]
            if not x['faute'] and x['v'][0] == y['v'][0] and x['e'][0][0] and x['e'][0] != y['e'][0]: n += 1; print('   %s %s : à prendre dans %s : %s' % (affiche(p.nom), x['v'][1], modele[0], ':'.join(affiche(c) for c in q.chemin)))
    if not n: print('   rien' if modele else '   se saura avec le disque « Reference »')
    print('\n4. VIRUS'); chercher_virus(chemin)
    print('\nPour remplacer : System Folder Cleaner, « Repair », les deux disques montés dans Mac OS ; sur une copie.')

# (les zones où une pièce d'Apple fait marcher Mac OS ; l'aide, iTunes, les profils, les scripts d'exemple : non)
ZONES = ('', 'extensions', 'control panels', 'tableaux de bord', 'extensions:quicktime extensions', 'extensions:mrj libraries', 'extensions:multiprocessing', 'extensions:find', 'extensions:bibliotheques opendoc',
         'scripting additions', 'complements de pilotage', 'contextual menu items', 'control strip modules', 'text encodings', 'encodages texte')
def preuves(chemin, voulu, sources):
    """une ligne par pièce : celles de la liste, à la version de la référence, où qu'elles soient ; puis les autres pièces d'Apple de la cible"""
    racine, systeme, pieces = cible(chemin, voulu); colonne, ou, _ = SYSTEMES[systeme]; ici, autres, source, court = {}, [], os.path.basename(chemin.rstrip('/')), {}
    def ligne(lieu, v, e, d): print('PROOF %s  %s  %s %s  D %d %s  R %d %s  %s' % (systeme, lieu, v[1], v[2], *e[0], *e[1], court.get(d, d)))
    for s in dict.fromkeys([chemin] + sources):
        if os.path.isfile(s):
            h = hashlib.sha256()
            with open(s, 'rb') as f:
                for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
            court[os.path.basename(s)] = h.hexdigest()[:8]; print('SOURCE %s  %s' % (h.hexdigest(), os.path.basename(s)))
    for p in pieces:
        lieu, f = lire_zone(p, racine)
        if nu(lieu.encode('mac_roman')) not in ZONES: continue
        x = fiche(p, f, colonne)
        if x['faute']: continue
        if x['ref'] is not None: ici.setdefault(x['ref'], []).append((x['v'], source, '', x['e']))
        elif apple(p) and not inutile(p.nom, p.tc, ou) and p.tc[:4] not in (b'sbkt', b'CLIP'): autres.append(((lieu + ':' if lieu else '') + affiche(p.nom), x))
    res = reserve(sources, set())
    for k, r in enumerate(REFS):
        v = r['v'][colonne]; faites = set()
        for q, d, ch, e in ici.get(k, []) + meilleures(k, None, res):
            if v and q[0] == v and (e[0], e[1][1]) not in faites and e[0][1] != '(tome)' != e[1][1] and not re.search(r'UniversalForks|[.]lproj:', ch): faites.add((e[0], e[1][1])); ligne(lieu_de(k), q, e, d)
        if v and not faites: print('SANS PREUVE %s  %s  %s' % (systeme, lieu_de(k), bcd(v)), file=sys.stderr)
    for lieu, x in sorted(autres, key=lambda y: y[0]): ligne(lieu, x['v'], x['e'], source)

def macbinary(p):
    d, r = p.data(), p.lire(1); h = bytearray(128); h[1:2 + len(p.nom)] = bytes([len(p.nom)]) + p.nom; h[65:73] = p.tc; h[73], h[101] = p.drapeaux >> 8, p.drapeaux & 255
    struct.pack_into('>II', h, 83, len(d), len(r)); h[122] = h[123] = 129; c = 0
    for b in h[:124]:
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    struct.pack_into('>H', h, 124, c); return bytes(h) + d + bytes(-len(d) % 128) + r + bytes(-len(r) % 128)

def main(a):
    voulu, tout, quoi = None, False, None
    while a and a[0].startswith('--'):
        o = a.pop(0)
        if o == '--systeme': voulu = a.pop(0)
        elif o == '--tout': tout = True
        elif o in ('--listes', '--preuves', '--sortir', '--virus', '--comparer'): quoi = o
        else: sys.exit('option inconnue : ' + o)
    if not a or (quoi == '--sortir' and len(a) != 3): sys.exit(''.join(l[2:] for l in open(os.path.abspath(__file__), encoding='utf-8').readlines()[1:17]))
    try:
        if quoi == '--listes': listes(a[0], voulu, a[1:])
        elif quoi == '--preuves': preuves(a[0], voulu, a[1:])
        elif quoi == '--comparer': comparer(a[0], voulu, a[1] if len(a) > 1 else '/EMULATION/REFERENCES')
        elif quoi == '--virus': sys.exit(not all([chercher_virus(x) for x in a]))
        elif quoi == '--sortir':
            l = [p for p in ouvrir(a[1]) if ':'.join(affiche(n) for n in p.chemin) == a[0]]
            if len(l) != 1: sys.exit('%s : %d fois dans %s' % (a[0], len(l), a[1]))
            with open(a[2], 'xb') as f: f.write(macbinary(l[0]))
        else:
            for s in a:
                l = systemes(ouvrir(s)); nom = os.path.basename(s.rstrip('/'))
                if not l: print('\n%s : pas de Dossier Système (--listes y cherche quand même des pièces)' % nom)
                for racine, systeme, pieces in l:
                    if voulu in (None, systeme): tableau('%s : %s' % (nom, ':'.join(affiche(x) for x in racine) or '(en haut)'), racine, systeme, pieces, tout)
    finally:
        for t in MENAGE: shutil.rmtree(t, ignore_errors=True)

if __name__ == '__main__': main(sys.argv[1:])
