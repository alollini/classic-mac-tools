/* essai_coffre.c - essais de coffre.c sous Linux (PC) et sous qemu-ppc
 * (gros-boutiste, comme le Mac).
 *   essai_coffre            contrôles internes (RFC 8439, TN1111, fiches)
 *   essai_coffre vecteurs   cas tirés au hasard, vérifiés par verifier_coffre.py
 *                           (hashlib et la bibliothèque cryptography) */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include "coffre.h"

static int fautes;
#define VERIFIER(c) do { if (!(c)) { printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); fautes++; } } while (0)

static uint32_t graine = 2463534242u;
static uint8_t hasard(void) { graine ^= graine << 13; graine ^= graine >> 17; graine ^= graine << 5; return (uint8_t)graine; }

static void hex(const uint8_t *p, size_t n) { size_t i; putchar(' '); if (!n) putchar('-'); for (i = 0; i < n; i++) printf("%02x", p[i]); }

static int hexa(const char *h, uint8_t *o) { int n = 0; unsigned v; while (sscanf(h + 2 * n, "%2x", &v) == 1) o[n++] = (uint8_t)v; return n; }

static void pascal(unsigned char *d, const char *s) { d[0] = (unsigned char)strlen(s); memcpy(d + 1, s, d[0]); }

static void vecteurs(void)
{
    uint8_t m[400], k[32], n[12], ad[64], tag[16], d[32];
    size_t i, l, la, j;
    Sha s;
    for (l = 0; l < 300; l += (l < 140 ? 1 : 37)) {
        for (i = 0; i < l; i++) m[i] = hasard();
        sha_debut(&s);
        for (i = 0; i < l; i += 7) sha_ajout(&s, m + i, l - i < 7 ? l - i : 7);   /* par morceaux */
        sha_fin(&s, d);
        printf("sha"); hex(m, l); hex(d, 32); putchar('\n');
    }
    for (j = 0; j < 300; j++) {
        l = j < 150 ? j : hasard() + hasard() / 2;
        la = j % 3 ? hasard() % 41 : 0;
        for (i = 0; i < 32; i++) k[i] = hasard();
        for (i = 0; i < 12; i++) n[i] = hasard();
        for (i = 0; i < la; i++) ad[i] = hasard();
        for (i = 0; i < l; i++) m[i] = hasard();
        printf("aead"); hex(k, 32); hex(n, 12); hex(ad, la); hex(m, l);
        aead_sceller(k, n, ad, la, m, l, tag);
        hex(m, l); hex(tag, 16); putchar('\n');
    }
}

static void controles(void)
{
    /* RFC 8439, 2.8.2 */
    static const char *texte = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    uint8_t k[32], n[12], ad[12], m[200], tag[16], att[16], debut[16], o[AFPX_MAX], s[SCEAU], s2[SCEAU];
    uint8_t ip[4];
    uint16_t port;
    size_t i, l = strlen(texte), lo;
    Fiche f, g;
    Sha h;
    int r;

    for (i = 0; i < 32; i++) k[i] = (uint8_t)(0x80 + i);
    hexa("070000004041424344454647", n);
    hexa("50515253c0c1c2c3c4c5c6c7", ad);
    memcpy(m, texte, l);
    aead_sceller(k, n, ad, 12, m, l, tag);
    hexa("1ae10b594f09e26a7e902ecbd0600691", att);
    hexa("d31a8d34648e60db7b86afbc53ef7ec2", debut);
    VERIFIER(!memcmp(tag, att, 16));
    VERIFIER(!memcmp(m, debut, 16));
    VERIFIER(aead_ouvrir(k, n, ad, 12, m, l, tag) == 0 && !memcmp(m, texte, l));
    m[5] ^= 1;
    VERIFIER(aead_ouvrir(k, n, ad, 12, m, l, tag) == -1 && m[5] == ((uint8_t)texte[5] ^ 1));   /* refusé : rien déchiffré */

    sha_debut(&h); sha_ajout(&h, "abc", 3); sha_fin(&h, k);
    hexa("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", m);
    VERIFIER(!memcmp(k, m, 32));

    /* fiche scellée */
    memset(&f, 0, sizeof f);
    f.ip[0] = 192; f.ip[1] = 168; f.ip[2] = 1; f.ip[3] = 20; f.port = 548;
    pascal(f.volume, "Partage");
    pascal(f.nom, "alex");
    pascal(f.mdp, "un mot de passe de plus de huit caract\x8Fres");
    for (i = 0; i < 32; i++) k[i] = hasard();
    for (i = 0; i < 12; i++) n[i] = hasard();
    fiche_sceller(&f, k, n, s);
    VERIFIER(s[0] == 'S' && s[1] == 'A' && s[2] == 1 && !memcmp(s + 8, n, 12));
    VERIFIER(fiche_ouvrir(s, k, &g) == OUVERT && !memcmp(&f, &g, sizeof f));
    VERIFIER(!memmem(s, SCEAU, "alex", 4) && !memmem(s, SCEAU, "Partage", 7));
    for (i = 0; i < SCEAU; i++) {                    /* un bit changé n'importe où : refusé */
        memcpy(s2, s, SCEAU); s2[i] ^= 0x10;
        r = fiche_ouvrir(s2, k, &g);
        VERIFIER(r != OUVERT);
        VERIFIER(r == ((i >= 4 && i < 8) ? AUTRE_CLE : ABIME));
    }
    k[3] ^= 1;
    VERIFIER(fiche_ouvrir(s, k, &g) == AUTRE_CLE);
    k[3] ^= 1;
    memset(f.mdp, 'x', sizeof f.mdp); f.mdp[0] = 200;  /* trop longs : coupés */
    memset(f.volume, 'v', sizeof f.volume); f.volume[0] = 90;
    fiche_sceller(&f, k, n, s);
    VERIFIER(fiche_ouvrir(s, k, &g) == OUVERT && g.mdp[0] == 64 && g.volume[0] == 31 && g.nom[0] == 4);

    /* fiche de montage : l'exemple du Technote 1111 (128.0.10.1, port 548) */
    memset(&f, 0, sizeof f);
    f.ip[0] = 128; f.ip[2] = 10; f.ip[3] = 1; f.port = 548;
    pascal(f.volume, "Partage"); pascal(f.nom, "alex"); pascal(f.mdp, "secret");
    lo = afpx(&f, 0, o);
    hexa("0001080280000a010224", m);
    VERIFIER((size_t)(o[0] << 8 | o[1]) == lo);
    VERIFIER(!memcmp(o + 2, "afpm", 4));
    VERIFIER(o[6] == 0x00 && o[7] == 0x81);
    VERIFIER(o[10] == 0 && o[11] == 3);
    VERIFIER(o[24] == 0 && o[25] == 1);
    i = o[28] << 8 | o[29];
    VERIFIER(i + 10 == lo && !memcmp(o + i, m, 10) && !(i & 1));
    for (i = 12; i <= 26; i += 2) {                   /* zone, serveur, volume, nom, mdp, mdp de volume, -, UAM */
        size_t a = (size_t)(o[i] << 8 | o[i + 1]);
        if (i == 24) continue;
        VERIFIER(a >= 30 && a < lo && !(a & 1) && a + 1 + o[a] <= lo);
    }
#define CHAINE(off, txt) (o[(o[off] << 8 | o[off + 1])] == strlen(txt) && !memcmp(o + (o[off] << 8 | o[off + 1]) + 1, txt, strlen(txt)))
    VERIFIER(CHAINE(12, "") && CHAINE(14, "128.0.10.1") && CHAINE(16, "Partage") && CHAINE(18, "alex")
             && CHAINE(20, "secret") && CHAINE(22, "") && CHAINE(26, ""));
    pascal(f.nom, ""); pascal(f.volume, "");
    lo = afpx(&f, 1, o);
    VERIFIER(o[6] == 0x80 && o[7] == 0x81 && o[11] == 1 && CHAINE(16, ""));

    /* adresses */
    { unsigned char t[64]; uint8_t a[4];
      pascal(t, "192.168.1.20"); VERIFIER(ip_lire(t, ip, &port) == 0 && ip[0] == 192 && ip[3] == 20 && port == 548);
      pascal(t, " 10.0.2.2:5480 "); VERIFIER(ip_lire(t, ip, &port) == 0 && ip[0] == 10 && ip[3] == 2 && port == 5480);
      pascal(t, "256.1.1.1"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1.2.3"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1.2.3.4.5"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1.2.3.4:"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1.2.3.4:0"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1.2.3.4:65536"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "1..3.4"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, "serveur.local"); VERIFIER(ip_lire(t, ip, &port) != 0);
      pascal(t, ""); VERIFIER(ip_lire(t, ip, &port) != 0);
      a[0] = 255; a[1] = 0; a[2] = 9; a[3] = 100; ip_ecrire(a, t);
      VERIFIER(t[0] == 11 && !memcmp(t + 1, "255.0.9.100", 11)); }
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "vecteurs")) { vecteurs(); return 0; }
    controles();
    printf(fautes ? "coffre : %d échec(s)\n" : "coffre : contrôles internes bons\n", fautes);
    return fautes != 0;
}
