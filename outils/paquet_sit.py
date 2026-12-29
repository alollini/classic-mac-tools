# Fabrique une archive StuffIt classique (.sit, format « SIT! » 1.5, sans
# compression) : un dossier qui contient l'application et ses Lisez-moi.
# Une seule pièce jointe à envoyer ; StuffIt Expander (Mac OS 9, Classic,
# Tiger) rend le dossier avec les fourches de ressources, les types et les
# créateurs. Pourquoi pas un .bin : MacBinary ne contient qu'un seul fichier.
#
#   python3 -I tools/paquet_sit.py <sortie.sit> <nom du dossier> \
#       app:<Retro68.bin>:<nom de l'app>:<créateur> \
#       ascii:<fichier UTF-8>:<nom dans le dossier> \   (accents ôtés : la règle)
#       texte:<fichier UTF-8>:<nom dans le dossier> \   (MacRoman, avec ses accents)
#       conv:<fichier>:<nom>     (conversation Plume : gardée en UTF-8, TEXT/Plum)
#
# Vérification : lsar -t <sortie.sit> (The Unarchiver) contrôle chaque CRC.
import os, struct, sys, time, unicodedata

HAS_BUNDLE, ICONE_PERSO = 0x2000, 0x0400
DEBUT_DOSSIER, FIN_DOSSIER = 32, 33

def crc16_arc(data, crc=0):
    """CRC-16 de StuffIt (polynôme 0xA001 réfléchi, départ 0)."""
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc

def lire_macbinary(path):
    d = open(path, "rb").read()
    lg_data, lg_rsrc = struct.unpack(">II", d[83:91])
    sec = struct.unpack(">H", d[120:122])[0]
    pos = 128 + ((sec + 127) // 128) * 128
    data = d[pos:pos + lg_data]
    pos += ((lg_data + 127) // 128) * 128
    return data, d[pos:pos + lg_rsrc]

def texte_mac(path):
    """UTF-8, fins LF -> MacRoman, fins CR (SimpleText)."""
    t = open(path, encoding="utf-8").read().replace("\r\n", "\n").replace("\n", "\r")
    return t.encode("mac_roman")

def texte_ascii(path):
    """UTF-8 -> ASCII pur, fins CR : lisible quel que soit l'encodage supposé par le lecteur."""
    t = open(path, encoding="utf-8").read().replace("\u00a0", " ")
    for a, b in (("« ", '"'), (" »", '"'), ("«", '"'), ("»", '"'), ("“", '"'), ("”", '"'), ("’", "'"), ("‘", "'"), ("‹", "<"), ("›", ">"),
                 ("œ", "oe"), ("Œ", "OE"), ("…", "..."), ("—", "-"), ("–", "-"), ("·", "-"), ("•", "-"), ("≈", "~"), ("×", "x"), ("©", "(c)"), ("°", " deg")):
        t = t.replace(a, b)
    t = "".join(c for c in unicodedata.normalize("NFD", t) if not unicodedata.combining(c))
    return t.replace("\n", "\r").encode("ascii")      # erreur ici : un signe de plus à mettre dans la liste

def entete(nom, m_rsrc, m_data, typ=b"\0\0\0\0", cre=b"\0\0\0\0", drapeaux=0,
           rsrc=b"", data=b"", date=0, taille_dossier=0, modifie=0):
    n = nom.encode("mac_roman")
    assert len(n) <= 31, nom
    h = bytearray(112)
    h[0], h[1], h[2] = m_rsrc, m_data, len(n)
    h[3:3 + len(n)] = n
    h[66:70], h[70:74] = typ, cre
    struct.pack_into(">HII", h, 74, drapeaux, date, modifie or date)
    lg = taille_dossier or len(data)
    struct.pack_into(">IIII", h, 84, len(rsrc), lg, len(rsrc), lg)
    struct.pack_into(">HH", h, 100, crc16_arc(rsrc), crc16_arc(data))
    struct.pack_into(">H", h, 110, crc16_arc(bytes(h[:110])))
    return bytes(h)

def dossier(nom, contenu, date=0, drapeaux=0):
    """Un dossier : en-tête de début, contenu, en-tête de fin. Les deux en-têtes
    portent, comme longueur de données, 112 + taille du contenu (de l'en-tête
    de début à celui de fin) : StuffIt Expander s'en sert pour sauter le
    dossier une fois traité. À zéro (versions d'avant le 28 nov. 2026), il
    relisait le contenu du premier sous-dossier à la racine, puis s'arrêtait.
    Même règle que « sit » de Tom Bereiter (1988, comp.sources.mac)."""
    t = 112 + len(contenu)
    return (entete(nom, DEBUT_DOSSIER, DEBUT_DOSSIER, drapeaux=drapeaux, date=date, taille_dossier=t)
            + contenu + entete(nom, FIN_DOSSIER, FIN_DOSSIER, date=date, taille_dossier=t))

def verifier_sauts(d):
    """Lit l'archive comme StuffIt Expander : après un dossier, saut à
    début + 112 + longueur ; ce saut doit tomber juste après la fin du
    dossier, et tout doit être lu sans reste. Renvoie le nombre d'entrées."""
    def lire(pos, fin_attendue):
        n = 0
        while pos < len(d):
            h = d[pos:pos + 112]
            assert crc16_arc(h[:110]) == struct.unpack(">H", h[110:112])[0], "CRC d'en-tête"
            if h[1] == FIN_DOSSIER:
                assert fin_attendue, "fin de dossier inattendue"
                return pos + 112, n
            if h[1] == DEBUT_DOSSIER:
                saut = pos + 112 + struct.unpack(">I", h[96:100])[0]
                apres, k = lire(pos + 112, True)
                assert apres == saut, "taille de dossier fausse"
                pos, n = saut, n + k + 1
                continue
            lr, ld = struct.unpack(">II", h[92:100])
            pos, n = pos + 112 + lr + ld, n + 1
        assert not fin_attendue, "dossier non fermé"
        return pos, n
    assert d[:4] == b"SIT!" and struct.unpack(">I", d[6:10])[0] == len(d)
    return lire(22, False)[1]

def archive(sortie, dossier_nom, elements, date=0):
    date = date or int(time.time()) + 2082844800         # époque Mac : 1904 ; date donnée : mêmes octets à chaque fois
    def ranger(liste):                                   # un élément : un fichier (type, créateur, drapeaux, nom, ressources, données[, créé, modifié]), ou un dossier (nom, [éléments][, drapeaux du Finder])
        c = b""
        for x in liste:
            if len(x) <= 3: c += dossier(x[0], ranger(x[1]), date, x[2] if len(x) == 3 else 0); continue
            typ, cre, drap, nom, rsrc, data, cree, modifie = (*x, date, date)[:8]
            c += entete(nom, 0, 0, typ, cre, drap, rsrc, data, cree, modifie=modifie) + rsrc + data
        return c
    corps = dossier(dossier_nom, ranger(elements), date)
    tout = b"SIT!" + struct.pack(">HI", 1, 22 + len(corps)) + b"rLau" + bytes([1]) + bytes(7) + corps
    verifier_sauts(tout)
    open(sortie, "wb").write(tout)
    return len(tout)

if __name__ == "__main__":
    sortie, nom_dossier, elements = sys.argv[1], sys.argv[2], []
    for arg in sys.argv[3:]:
        genre, reste = arg.split(":", 1)
        if genre == "app":
            chemin, nom, cre = reste.rsplit(":", 2)
            data, rsrc = lire_macbinary(chemin)
            sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
            import porte68k                                  # une icône à elle (outils/icones_plateforme.py) : le Finder veut aussi le drapeau
            perso = ICONE_PERSO if any(r[1] == -16455 for r in porte68k.lire(rsrc)) else 0
            elements.append((b"APPL", cre.encode("mac_roman"), HAS_BUNDLE | perso, nom, rsrc, data))
        elif genre == "conv":
            chemin, nom = reste.rsplit(":", 1)
            elements.append((b"TEXT", b"Plum", 0, nom, b"", open(chemin, "rb").read()))
        else:
            chemin, nom = reste.rsplit(":", 1)
            t = (texte_ascii if genre == "ascii" else texte_mac)(chemin)
            if len(t) > 32000: raise SystemExit("%s : %d octets, SimpleText n'ouvre pas plus de 32 Ko : à raccourcir" % (nom, len(t)))
            elements.append((b"TEXT", b"ttxt", 0, nom, b"", t))
    print("%s : %d octets" % (sortie, archive(sortie, nom_dossier, elements)))
