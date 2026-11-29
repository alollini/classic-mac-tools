#!/usr/bin/env python3
"""Racines de confiance de Plume (BearSSL) : celles de Certainly, plus celles
qui couvrent l'essentiel du Web en 2026 (onglet Web : sites quelconques).

    python3 -I outils/gen_racines.py
lit third_party/certainly/src/ca_roots.c (10 racines, gardées telles quelles)
et les certificats PEM du magasin de Debian, écrit plume/src/ca_racines.c.
Format identique à celui de « brssl ta » : nom distinctif (DER), clé RSA
(n, e) ou EC (courbe, point non compressé)."""
import os, re, sys, datetime, warnings
warnings.simplefilter("ignore")              # numéro de série négatif (Certum) : sans effet ici
from cryptography import x509
from cryptography.hazmat.primitives.asymmetric import rsa, ec
from cryptography.hazmat.primitives import serialization

ICI = os.path.dirname(os.path.abspath(__file__))
ATELIER = os.path.dirname(ICI)
SOURCE = os.path.join(ATELIER, "third_party/certainly/src/ca_roots.c")
SORTIE = os.path.join(ATELIER, "plume/src/ca_racines.c")
MAGASIN = "/usr/share/ca-certificates/mozilla"
AJOUTS = [            # ordre : les plus courantes d'abord
    "USERTrust_RSA_Certification_Authority",        # Sectigo, très répandue
    "USERTrust_ECC_Certification_Authority",
    "GlobalSign_Root_CA_-_R3",
    "GlobalSign_Root_CA_-_R6",
    "GlobalSign_Root_R46",
    "GlobalSign_Root_E46",
    "GlobalSign_ECC_Root_CA_-_R4",
    "Go_Daddy_Root_Certificate_Authority_-_G2",     # hébergements GoDaddy (WordPress...)
    "Starfield_Root_Certificate_Authority_-_G2",
    "SSL.com_Root_Certification_Authority_RSA",     # Cloudflare, entre autres
    "SSL.com_Root_Certification_Authority_ECC",
    "SSL.com_TLS_RSA_Root_CA_2022",
    "SSL.com_TLS_ECC_Root_CA_2022",
    "Microsoft_RSA_Root_Certificate_Authority_2017",
    "Microsoft_ECC_Root_Certificate_Authority_2017",
    "Amazon_Root_CA_3",
    "Certainly_Root_R1",                            # Fastly
    "Certainly_Root_E1",
    "Certum_Trusted_Network_CA",
]
COURBES = {"secp256r1": "BR_EC_secp256r1", "secp384r1": "BR_EC_secp384r1", "secp521r1": "BR_EC_secp521r1"}


def tableau(nom, octets):
    lignes = []
    for i in range(0, len(octets), 12):
        lignes.append("\t" + ", ".join("0x%02X" % b for b in octets[i:i + 12]))
    return "static const unsigned char %s[] = {\n%s\n};\n" % (nom, ",\n".join(lignes))


def entree_rsa(k):
    return ("\t{\n\t\t{ (unsigned char *)TA%d_DN, sizeof TA%d_DN },\n\t\tBR_X509_TA_CA,\n\t\t{\n"
            "\t\t\tBR_KEYTYPE_RSA,\n\t\t\t{ .rsa = {\n"
            "\t\t\t\t(unsigned char *)TA%d_RSA_N, sizeof TA%d_RSA_N,\n"
            "\t\t\t\t(unsigned char *)TA%d_RSA_E, sizeof TA%d_RSA_E,\n"
            "\t\t\t} }\n\t\t}\n\t}" % ((k,) * 6))


def entree_ec(k, courbe):
    return ("\t{\n\t\t{ (unsigned char *)TA%d_DN, sizeof TA%d_DN },\n\t\tBR_X509_TA_CA,\n\t\t{\n"
            "\t\t\tBR_KEYTYPE_EC,\n\t\t\t{ .ec = {\n\t\t\t\t%s,\n"
            "\t\t\t\t(unsigned char *)TA%d_EC_Q, sizeof TA%d_EC_Q,\n"
            "\t\t\t} }\n\t\t}\n\t}" % (k, k, courbe, k, k))


def main():
    src = open(SOURCE).read()
    # 1. les 10 racines de Certainly : tableaux et entrées repris tels quels
    tableaux = re.findall(r"static const unsigned char TA\d+_\w+\[\] = \{.*?\};\n", src, re.S)
    corps = src[src.index("const br_x509_trust_anchor TAs["):]
    entrees = []
    for k in sorted(set(int(m) for m in re.findall(r"TA(\d+)_DN\b", corps))):
        if "TA%d_RSA_N" % k in corps:
            entrees.append(entree_rsa(k))
        else:                                   # courbe : la constante juste avant le point
            courbe = re.search(r"(BR_EC_\w+),\s*\(unsigned char \*\)TA%d_EC_Q" % k, corps).group(1)
            entrees.append(entree_ec(k, courbe))
    n0 = len(entrees)
    noms = re.search(r"\* CAs: (.*?)\n \* DO NOT", src, re.S).group(1)
    noms = " ".join(l.strip(" *") for l in noms.splitlines())
    assert n0 == 10, n0
    # 2. les ajouts, depuis le magasin de Debian
    maintenant = datetime.datetime.now(datetime.timezone.utc)
    resume = []
    for k, nom in enumerate(AJOUTS, start=n0):
        c = x509.load_pem_x509_certificate(open(os.path.join(MAGASIN, nom + ".crt"), "rb").read())
        assert c.not_valid_after_utc > maintenant, nom + " expiré"
        tableaux.append(tableau("TA%d_DN" % k, c.subject.public_bytes()))
        cle = c.public_key()
        if isinstance(cle, rsa.RSAPublicKey):
            p = cle.public_numbers()
            tableaux.append(tableau("TA%d_RSA_N" % k, p.n.to_bytes((p.n.bit_length() + 7) // 8, "big")))
            tableaux.append(tableau("TA%d_RSA_E" % k, p.e.to_bytes((p.e.bit_length() + 7) // 8, "big")))
            entrees.append(entree_rsa(k))
            resume.append("%s (RSA %d, %d)" % (nom.replace("_", " "), cle.key_size, c.not_valid_after_utc.year))
        else:
            q = cle.public_bytes(serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)
            tableaux.append(tableau("TA%d_EC_Q" % k, q))
            entrees.append(entree_ec(k, COURBES[cle.curve.name]))
            resume.append("%s (%s, %d)" % (nom.replace("_", " "), cle.curve.name, c.not_valid_after_utc.year))
    n = len(entrees)
    sortie = ["/*\n * ca_racines.c - racines de confiance de Plume (BearSSL), %d en tout.\n"
              " * Fabriqué par outils/gen_racines.py le %s : ne pas modifier à la main.\n"
              " * Remplace ca_roots.c de Certainly (même tableau TAs, même TAs_NUM).\n"
              " * Reprises de Certainly : %s\n * Ajoutées (magasin Mozilla de Debian) :\n"
              % (n, maintenant.strftime("%Y-%m-%d"), noms)]
    sortie += [" *   %s\n" % r for r in resume]
    sortie.append(" */\n\n#include \"ca_roots.h\"\n\n")
    sortie += [t + "\n" for t in tableaux]
    sortie.append("const br_x509_trust_anchor TAs[%d] = {\n%s\n};\n\n" % (n, ",\n".join(entrees)))
    sortie.append("const size_t TAs_NUM = (sizeof TAs) / (sizeof TAs[0]);\n")
    open(SORTIE, "w").write("".join(sortie))
    print("%s : %d racines (%d reprises, %d ajoutées)" % (SORTIE, n, n0, n - n0))


if __name__ == "__main__":
    main()
