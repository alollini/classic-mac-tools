#!/usr/bin/env python3
# porte68k.py : donne à une application PowerPC de quoi répondre à un 68k (outils/pas68k/pas68k.c dit pourquoi).
#   python3 -I outils/porte68k.py <entrée.bin> <sortie.bin> "<la phrase, en anglais>"        MacBinary -> MacBinary
#   python3 -I outils/porte68k.py --sit <vieux.sit> <nouveau.sit> <ancien numéro> <nouveau numéro> "<la phrase>" [Lisez-moi=fichier ...]
# La seconde forme refait une archive de downloads/ sans recompiler (Plume, PlumeWeb : il faudrait les en-têtes d'Apple) : la même
# application à l'octet près, sauf son numéro (de même longueur) et les quatre ressources ajoutées ; les Lisez-moi donnés sont relus de doc/.
# Un Power Mac ne regarde pas ces ressources : il suit 'cfrg'. L'essai : outils/essai_porte68k.py, dans Executor.
import importlib.util, os, re, struct, sys
ici = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ici)
import paquet_sit as sit
ID = 6868
FIN = " This Mac has a 68k processor."

def lire(rf):
    """[(type, numéro, nom ou None, attributs, données)] dans l'ordre de la fourche"""
    do, mo = struct.unpack('>II', rf[:8]); c = rf[mo:]; tl, nl = struct.unpack('>HH', c[24:28]); r = []
    for k in range(struct.unpack('>H', c[tl:tl + 2])[0] + 1):
        t, n1, ro = struct.unpack('>4sHH', c[tl + 2 + 8 * k:tl + 10 + 8 * k])
        for j in range(n1 + 1):
            p = tl + ro + 12 * j; i, no, ad = struct.unpack('>hHI', c[p:p + 8]); o = do + (ad & 0xFFFFFF)
            nom = None if no == 0xFFFF else c[nl + no + 1:nl + no + 1 + c[nl + no]]
            r.append((t, i, nom, ad >> 24, rf[o + 4:o + 4 + struct.unpack('>I', rf[o:o + 4])[0]]))
    return r

def ecrire(res):
    donnees, noms, types = bytearray(), bytearray(), []
    for r in res:
        if r[0] not in types: types.append(r[0])
    refs = {t: b'' for t in types}; nb = {t: 0 for t in types}
    for t, i, nom, a, d in res:
        off = 0xFFFF
        if nom is not None: off = len(noms); noms += bytes([len(nom)]) + nom
        refs[t] += struct.pack('>hHII', i, off, (a << 24) | len(donnees), 0); nb[t] += 1
        donnees += struct.pack('>I', len(d)) + d
    lt, off, listes = struct.pack('>H', len(types) - 1), 2 + 8 * len(types), b''
    for t in types: lt += t + struct.pack('>HH', nb[t] - 1, off + len(listes)); listes += refs[t]
    carte = struct.pack('>HHHH', 0, 0, 28, 28 + len(lt) + len(listes)) + lt + listes + bytes(noms)
    tete = struct.pack('>IIII', 256, 256 + len(donnees), len(donnees), 20 + len(carte))
    return tete + bytes(240) + bytes(donnees) + tete + bytes(4) + carte

def porter(rf, phrase):
    res = [r for r in lire(rf) if r[0] not in (b'CODE',) and not (r[0] in (b'ALRT', b'DITL') and r[1] == ID)]
    assert any(r[0] == b'cfrg' for r in res), 'pas une application PowerPC'
    t = (phrase + FIN).encode('mac_roman'); assert len(t) < 240, phrase
    code = open(os.path.join(ici, 'pas68k', 'pas68k.bin'), 'rb').read()
    # CODE 0 : 40 octets au-dessus d'A5 (32 et une entrée de 8), 1 Ko dessous ; l'entrée : le segment 1, au début. CODE 1 : son en-tête, le code.
    jt = struct.pack('>IIII', 40, 1024, 8, 32) + struct.pack('>HHHH', 0, 0x3F3C, 1, 0xA9F0)
    def element(r, genre, d): return struct.pack('>I4hBB', 0, *r, genre, len(d)) + d + bytes(len(d) & 1)
    ditl = struct.pack('>h', 1) + element((82, 292, 102, 350), 4, b'OK') + element((10, 74, 74, 350), 0x88, t)
    return ecrire(res + [(b'CODE', 0, None, 0, jt), (b'CODE', 1, None, 0x20, struct.pack('>hh', 0, 1) + code),
                         (b'ALRT', ID, None, 0, struct.pack('>4hhHH', 0, 0, 114, 364, ID, 0x5555, 0x300A)), (b'DITL', ID, None, 0, ditl)])

def macbinary(source, rf):
    """le même MacBinary, avec une autre fourche de ressources"""
    d = open(source, 'rb').read(); h = bytearray(d[:128]); data, _ = sit.lire_macbinary(source); c = 0
    struct.pack_into('>I', h, 87, len(rf)); h[120:122] = b'\0\0'
    for b in h[:124]:
        c ^= b << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    struct.pack_into('>H', h, 124, c)
    return b''.join(x + bytes(-len(x) % 128) for x in (bytes(h), data, rf))

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[0] != '--sit':
        open(a[1], 'wb').write(macbinary(a[0], porter(sit.lire_macbinary(a[0])[1], a[2]))); sys.exit()
    s = importlib.util.spec_from_file_location('faire', os.path.join(ici, 'faire_installeur.py')); faire = importlib.util.module_from_spec(s); s.loader.exec_module(faire)
    vieux, neuf, avant, apres, phrase = a[1:6]; relus = dict(x.split('=', 1) for x in a[6:]); assert len(avant) == len(apres)
    el, date, n = [], 0, 0
    def numero(b, t=None):
        global n
        if t == b'vers' and b[3] == int(avant[1:]): b = b[:3] + bytes([int(apres[1:])]) + b[4:]
        x, k = re.subn(rb'(?<=1\.0)' + avant.encode() + rb'(?![0-9])', apres.encode(), b); n += k; return x
    for nom, (typ, cre, drap, r, d, cree, modifie) in faire.lire_sit(vieux).items():
        if typ == b'APPL': nom, d = nom.replace(avant, apres), numero(d); r = porter(ecrire([(t, i, m, at, numero(x, t)) for t, i, m, at, x in lire(r)]), phrase)
        elif nom in relus: d = sit.texte_ascii(relus.pop(nom)); assert len(d) <= 32000, nom
        el.append((typ, cre, drap, nom, r, d, faire.DATE + 86400, faire.DATE + 86400))
    assert n and not relus, (n, relus)
    print('%s : %d octets, numéro changé %d fois' % (neuf, sit.archive(neuf, os.path.basename(neuf)[:-4], el, faire.DATE + 86400), n))
