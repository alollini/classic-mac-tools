# Fabrique les fichiers à livrer du droplet Mac OS 9 à partir de la sortie Retro68.
#   python3 -I tools/paquet_mac9.py <ConvertirWebP.bin de Retro68> <dossier de sortie>
# Produit :
#   Convertir WebP.bin   MacBinary II (à décoder avec StuffIt Expander, OS 9 ou Tiger)
#   sheepshaver/         « Convertir WebP » + .rsrc/ + .finf/ (dossier partagé
#                        SheepShaver sur hôte Linux : prêt à lancer)
# Dans les deux cas, le drapeau « hasBundle » est mis : le Finder sait alors
# qu'on peut déposer des fichiers sur l'icône.
import os, struct, sys, time

NOM = "Convertir WebP"
TYPE, CREATEUR = b"APPL", b"WbCv"
HAS_BUNDLE = 0x2000

def crc16_xmodem(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc

def lire_macbinary(path):
    d = open(path, "rb").read()
    lg_data, lg_rsrc = struct.unpack(">II", d[83:91])
    sec = struct.unpack(">H", d[120:122])[0]
    pos = 128 + ((sec + 127) // 128) * 128
    data = d[pos:pos + lg_data]
    pos += ((lg_data + 127) // 128) * 128
    rsrc = d[pos:pos + lg_rsrc]
    return data, rsrc

def ecrire_macbinary(path, nom, data, rsrc):
    n = nom.encode("mac_roman")
    maintenant = int(time.time()) + 2082844800          # époque Mac : 1904
    h = bytearray(128)
    h[1] = len(n); h[2:2 + len(n)] = n
    h[65:69] = TYPE; h[69:73] = CREATEUR
    h[73] = (HAS_BUNDLE >> 8) & 0xFF                     # drapeaux Finder, octet haut
    h[83:87] = struct.pack(">I", len(data))
    h[87:91] = struct.pack(">I", len(rsrc))
    h[91:95] = struct.pack(">I", maintenant)
    h[95:99] = struct.pack(">I", maintenant)
    h[101] = HAS_BUNDLE & 0xFF                           # octet bas
    h[122] = 129; h[123] = 129                           # MacBinary II
    h[124:126] = struct.pack(">H", crc16_xmodem(bytes(h[:124])))
    pad = lambda b: b + b"\0" * ((128 - len(b) % 128) % 128)
    open(path, "wb").write(bytes(h) + pad(data) + pad(rsrc))

def ecrire_sheepshaver(dossier, nom, data, rsrc):
    for sous in ("", ".rsrc", ".finf"):
        os.makedirs(os.path.join(dossier, sous), exist_ok=True)
    open(os.path.join(dossier, nom), "wb").write(data)
    open(os.path.join(dossier, ".rsrc", nom), "wb").write(rsrc)
    finf = TYPE + CREATEUR + struct.pack(">H", HAS_BUNDLE) + b"\0" * 22   # FInfo + FXInfo
    open(os.path.join(dossier, ".finf", nom), "wb").write(finf)

if __name__ == "__main__":
    src, sortie = sys.argv[1], sys.argv[2]
    data, rsrc = lire_macbinary(src)
    os.makedirs(sortie, exist_ok=True)
    ecrire_macbinary(os.path.join(sortie, NOM + ".bin"), NOM, data, rsrc)
    ecrire_sheepshaver(os.path.join(sortie, "sheepshaver"), NOM, data, rsrc)
    print("fourche de données %d octets, fourche de ressources %d octets" % (len(data), len(rsrc)))
