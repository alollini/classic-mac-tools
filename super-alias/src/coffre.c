/* coffre.c - voir coffre.h. Petit et sans table secrète : ChaCha20 et
 * Poly1305 n'utilisent que des additions, des rotations et des ou exclusifs
 * sur 32 bits (le G3/G4 les fait d'une instruction chacune), en temps
 * constant. */
#include <string.h>
#include "coffre.h"

static uint32_t le32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void le32_ecrire(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void be16_ecrire(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

void effacer(void *p, size_t n)
{
    volatile uint8_t *v = p;
    while (n--) *v++ = 0;
}

/* --- SHA-256 ---------------------------------------------------------------- */
static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha_bloc(Sha *s)
{
    uint32_t w[64], v[8], t1, t2;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = (uint32_t)s->b[4 * i] << 24 | (uint32_t)s->b[4 * i + 1] << 16
             | (uint32_t)s->b[4 * i + 2] << 8 | s->b[4 * i + 3];
    for (; i < 64; i++)
        w[i] = w[i - 16] + w[i - 7]
             + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3))
             + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10));
    memcpy(v, s->h, sizeof v);
    for (i = 0; i < 64; i++) {
        t1 = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25))
           + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        t2 = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22))
           + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]);        /* h=g, g=f ... b=a */
        v[4] += t1;                                 /* e = d + t1 */
        v[0] = t1 + t2;
    }
    for (i = 0; i < 8; i++) s->h[i] += v[i];
    effacer(w, sizeof w); effacer(v, sizeof v);
}

void sha_debut(Sha *s)
{
    static const uint32_t h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(s->h, h0, sizeof h0);
    s->n = 0;
}

void sha_ajout(Sha *s, const void *p, size_t n)
{
    const uint8_t *q = p;
    while (n--) {
        s->b[s->n++ & 63] = *q++;
        if (!(s->n & 63)) sha_bloc(s);
    }
}

void sha_fin(Sha *s, uint8_t out[32])
{
    uint64_t bits = s->n << 3;
    uint8_t z = 0x80;
    int i;
    sha_ajout(s, &z, 1);
    z = 0;
    while ((s->n & 63) != 56) sha_ajout(s, &z, 1);
    for (i = 56; i >= 0; i -= 8) { z = (uint8_t)(bits >> i); sha_ajout(s, &z, 1); }
    for (i = 0; i < 8; i++) {
        out[4 * i] = (uint8_t)(s->h[i] >> 24); out[4 * i + 1] = (uint8_t)(s->h[i] >> 16);
        out[4 * i + 2] = (uint8_t)(s->h[i] >> 8); out[4 * i + 3] = (uint8_t)s->h[i];
    }
    effacer(s, sizeof *s);
}

/* --- ChaCha20 --------------------------------------------------------------- */
#define ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define QR(a, b, c, d) (a += b, d = ROL(d ^ a, 16), c += d, b = ROL(b ^ c, 12), \
                        a += b, d = ROL(d ^ a, 8), c += d, b = ROL(b ^ c, 7))

static void chacha(const uint8_t cle[32], uint32_t compteur, const uint8_t nonce[12], uint8_t out[64])
{
    uint32_t e[16], x[16];
    int i;
    e[0] = 0x61707865; e[1] = 0x3320646e; e[2] = 0x79622d32; e[3] = 0x6b206574;   /* « expand 32-byte k » */
    for (i = 0; i < 8; i++) e[4 + i] = le32(cle + 4 * i);
    e[12] = compteur;
    for (i = 0; i < 3; i++) e[13 + i] = le32(nonce + 4 * i);
    memcpy(x, e, sizeof x);
    for (i = 0; i < 10; i++) {                       /* 20 tours : colonnes puis diagonales */
        QR(x[0], x[4], x[8], x[12]); QR(x[1], x[5], x[9], x[13]);
        QR(x[2], x[6], x[10], x[14]); QR(x[3], x[7], x[11], x[15]);
        QR(x[0], x[5], x[10], x[15]); QR(x[1], x[6], x[11], x[12]);
        QR(x[2], x[7], x[8], x[13]); QR(x[3], x[4], x[9], x[14]);
    }
    for (i = 0; i < 16; i++) le32_ecrire(out + 4 * i, x[i] + e[i]);
    effacer(x, sizeof x); effacer(e, sizeof e);
}

static void chacha_xor(const uint8_t cle[32], const uint8_t nonce[12], uint8_t *m, size_t n)
{
    uint8_t k[64];
    uint32_t c = 1;                                  /* le bloc 0 donne la clé de Poly1305 */
    size_t i, t;
    while (n) {
        t = n < 64 ? n : 64;
        chacha(cle, c++, nonce, k);
        for (i = 0; i < t; i++) m[i] ^= k[i];
        m += t; n -= t;
    }
    effacer(k, sizeof k);
}

/* --- Poly1305 (limbes de 26 bits, comme poly1305-donna 32 bits) ------------- */
typedef struct { uint32_t r[5], h[5], s[4]; } Poly;

static void poly_debut(Poly *p, const uint8_t k[32])
{
    int i;
    p->r[0] = le32(k) & 0x3ffffff;
    p->r[1] = (le32(k + 3) >> 2) & 0x3ffff03;
    p->r[2] = (le32(k + 6) >> 4) & 0x3ffc0ff;
    p->r[3] = (le32(k + 9) >> 6) & 0x3f03fff;
    p->r[4] = (le32(k + 12) >> 8) & 0x00fffff;
    for (i = 0; i < 5; i++) p->h[i] = 0;
    for (i = 0; i < 4; i++) p->s[i] = le32(k + 16 + 4 * i);
}

/* n octets complétés de zéros jusqu'à 16 : c'est le « pad16 » de la RFC 8439,
 * donc tous les blocs sont pleins (bit 2^128 toujours mis). */
static void poly_ajout(Poly *p, const uint8_t *m, size_t n)
{
    uint32_t r0 = p->r[0], r1 = p->r[1], r2 = p->r[2], r3 = p->r[3], r4 = p->r[4];
    uint32_t s1 = r1 * 5, s2 = r2 * 5, s3 = r3 * 5, s4 = r4 * 5;
    uint32_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], h3 = p->h[3], h4 = p->h[4], c;
    uint64_t d0, d1, d2, d3, d4;
    uint8_t b[16];
    size_t t;
    while (n) {
        t = n < 16 ? n : 16;
        memset(b, 0, sizeof b); memcpy(b, m, t);
        m += t; n -= t;
        h0 += le32(b) & 0x3ffffff;
        h1 += (le32(b + 3) >> 2) & 0x3ffffff;
        h2 += (le32(b + 6) >> 4) & 0x3ffffff;
        h3 += (le32(b + 9) >> 6) & 0x3ffffff;
        h4 += (le32(b + 12) >> 8) | (1UL << 24);
        d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3 + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
        d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4 + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
        d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0 + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
        d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1 + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
        d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;
        c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & 0x3ffffff;
        d1 += c; c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & 0x3ffffff;
        d2 += c; c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & 0x3ffffff;
        d3 += c; c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & 0x3ffffff;
        d4 += c; c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & 0x3ffffff;
        h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffff;
        h1 += c;
    }
    p->h[0] = h0; p->h[1] = h1; p->h[2] = h2; p->h[3] = h3; p->h[4] = h4;
    effacer(b, sizeof b);
}

static void poly_fin(Poly *p, uint8_t tag[16])
{
    uint32_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], h3 = p->h[3], h4 = p->h[4];
    uint32_t g0, g1, g2, g3, g4, c, masque;
    uint64_t f;
    c = h1 >> 26; h1 &= 0x3ffffff;                   /* retenues complètes */
    h2 += c; c = h2 >> 26; h2 &= 0x3ffffff;
    h3 += c; c = h3 >> 26; h3 &= 0x3ffffff;
    h4 += c; c = h4 >> 26; h4 &= 0x3ffffff;
    h0 += c * 5; c = h0 >> 26; h0 &= 0x3ffffff;
    h1 += c;
    g0 = h0 + 5; c = g0 >> 26; g0 &= 0x3ffffff;      /* g = h - (2^130 - 5) */
    g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffff;
    g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffff;
    g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffff;
    g4 = h4 + c - (1UL << 26);
    masque = (g4 >> 31) - 1;                         /* tout à 1 si h >= p : on prend g */
    h0 = (h0 & ~masque) | (g0 & masque);
    h1 = (h1 & ~masque) | (g1 & masque);
    h2 = (h2 & ~masque) | (g2 & masque);
    h3 = (h3 & ~masque) | (g3 & masque);
    h4 = (h4 & ~masque) | (g4 & masque);
    h0 = h0 | (h1 << 26);                            /* 130 bits -> 128 */
    h1 = (h1 >> 6) | (h2 << 20);
    h2 = (h2 >> 12) | (h3 << 14);
    h3 = (h3 >> 18) | (h4 << 8);
    f = (uint64_t)h0 + p->s[0];             le32_ecrire(tag, (uint32_t)f);
    f = (uint64_t)h1 + p->s[1] + (f >> 32); le32_ecrire(tag + 4, (uint32_t)f);
    f = (uint64_t)h2 + p->s[2] + (f >> 32); le32_ecrire(tag + 8, (uint32_t)f);
    f = (uint64_t)h3 + p->s[3] + (f >> 32); le32_ecrire(tag + 12, (uint32_t)f);
    effacer(p, sizeof *p);
}

/* --- ChaCha20-Poly1305 -------------------------------------------------------- */
static void etiquette(const uint8_t cle[32], const uint8_t nonce[12],
                      const uint8_t *ad, size_t nad, const uint8_t *c, size_t n, uint8_t tag[16])
{
    uint8_t k[64], l[16];
    Poly p;
    int i;
    chacha(cle, 0, nonce, k);
    poly_debut(&p, k);
    poly_ajout(&p, ad, nad);
    poly_ajout(&p, c, n);
    for (i = 0; i < 8; i++) {                        /* longueurs, petit-boutiste sur 64 bits */
        l[i] = (uint8_t)((uint64_t)nad >> (8 * i));
        l[8 + i] = (uint8_t)((uint64_t)n >> (8 * i));
    }
    poly_ajout(&p, l, 16);
    poly_fin(&p, tag);
    effacer(k, sizeof k);
}

void aead_sceller(const uint8_t cle[32], const uint8_t nonce[12],
                  const uint8_t *ad, size_t nad, uint8_t *m, size_t n, uint8_t tag[16])
{
    chacha_xor(cle, nonce, m, n);
    etiquette(cle, nonce, ad, nad, m, n, tag);
}

int aead_ouvrir(const uint8_t cle[32], const uint8_t nonce[12],
                const uint8_t *ad, size_t nad, uint8_t *m, size_t n, const uint8_t tag[16])
{
    uint8_t t[16], d = 0;
    int i;
    etiquette(cle, nonce, ad, nad, m, n, t);
    for (i = 0; i < 16; i++) d |= t[i] ^ tag[i];     /* comparaison en temps constant */
    effacer(t, sizeof t);
    if (d) return -1;
    chacha_xor(cle, nonce, m, n);
    return 0;
}

/* --- fiche scellée -------------------------------------------------------------- */
enum { CLAIR = 192 };       /* ip 4, port 2, volume 32, nom 64, mot de passe 65, zéros */

static void cle_empreinte(const uint8_t cle[32], uint8_t id[4])
{
    Sha s;
    uint8_t h[32];
    sha_debut(&s);
    sha_ajout(&s, "Super alias id", 14);
    sha_ajout(&s, cle, 32);
    sha_fin(&s, h);
    memcpy(id, h, 4);
    effacer(h, sizeof h);
}

static void poser(uint8_t *d, const unsigned char *s, unsigned max)
{
    unsigned n = s[0] < max ? s[0] : max;
    d[0] = (uint8_t)n;
    memcpy(d + 1, s + 1, n);
}

void fiche_sceller(const Fiche *f, const uint8_t cle[32], const uint8_t nonce[12], uint8_t s[SCEAU])
{
    uint8_t *c = s + 20;
    memset(s, 0, SCEAU);
    s[0] = 'S'; s[1] = 'A'; s[2] = 1;                /* version 1 */
    cle_empreinte(cle, s + 4);
    memcpy(s + 8, nonce, 12);
    memcpy(c, f->ip, 4);
    be16_ecrire(c + 4, f->port);
    poser(c + 6, f->volume, 31);
    poser(c + 38, f->nom, 63);
    poser(c + 102, f->mdp, 64);
    aead_sceller(cle, nonce, s, 8, c, CLAIR, s + 20 + CLAIR);   /* les 8 premiers octets sont signés aussi */
}

int fiche_ouvrir(const uint8_t s[SCEAU], const uint8_t cle[32], Fiche *f)
{
    uint8_t c[CLAIR], id[4];
    int r = ABIME;
    if (s[0] != 'S' || s[1] != 'A' || s[2] != 1) return ABIME;
    cle_empreinte(cle, id);
    if (memcmp(id, s + 4, 4)) return AUTRE_CLE;
    memcpy(c, s + 20, CLAIR);
    if (aead_ouvrir(cle, s + 8, s, 8, c, CLAIR, s + 20 + CLAIR) == 0
        && c[6] <= 31 && c[38] <= 63 && c[102] <= 64) {
        memset(f, 0, sizeof *f);
        memcpy(f->ip, c, 4);
        f->port = (uint16_t)(c[4] << 8 | c[5]);
        memcpy(f->volume, c + 6, 32);
        memcpy(f->nom, c + 38, 64);
        memcpy(f->mdp, c + 102, 65);
        r = OUVERT;
    }
    effacer(c, sizeof c);
    return r;
}

/* --- fiche de montage (TN1111) ------------------------------------------------------ */
static size_t pair(size_t k) { return (k + 1) & ~(size_t)1; }   /* tout à une adresse paire */

static uint16_t mettre(uint8_t *o, size_t *k, const unsigned char *s, unsigned max)
{
    size_t a = pair(*k);
    poser(o + a, s, max);
    *k = a + 1 + o[a];
    return (uint16_t)a;
}

size_t afpx(const Fiche *f, int dialogue, uint8_t o[AFPX_MAX])
{
    static const unsigned char vide[1] = { 0 };
    unsigned char serveur[16];
    uint8_t adr[10] = { 0, 1, 8, 2 };                /* version 0, une adresse : IP + port */
    size_t k = 30, a;
    uint16_t rien;
    memset(o, 0, AFPX_MAX);
    memcpy(adr + 4, f->ip, 4);
    be16_ecrire(adr + 8, f->port);
    ip_ecrire(f->ip, serveur);                       /* nom « nécessaire, mais pas utilisé » (TN1111) */
    memcpy(o + 2, "afpm", 4);
    be16_ecrire(o + 6, 0x0080 | 0x0001 | (dialogue ? 0x8000 : 0));  /* AFPX, sans message d'accueil */
    o[8] = 7; o[9] = 5;                              /* NBP : sans objet ici (pas de zone) */
    be16_ecrire(o + 10, f->nom[0] ? 3 : 1);          /* au moins Randnum (AppleShare 3.8 monte jusqu'à DHX), ou invité */
    rien = mettre(o, &k, vide, 0);
    be16_ecrire(o + 12, rien);                       /* zone vide : pas de repli sur AppleTalk */
    be16_ecrire(o + 14, mettre(o, &k, serveur, 15));
    be16_ecrire(o + 16, mettre(o, &k, f->volume, 31));
    be16_ecrire(o + 18, mettre(o, &k, f->nom, 63));
    be16_ecrire(o + 20, mettre(o, &k, f->mdp, 64));
    be16_ecrire(o + 22, rien);                       /* pas de mot de passe de volume */
    be16_ecrire(o + 24, 1);                          /* kAFPExtendedFlagsAlternateAddressMask */
    be16_ecrire(o + 26, rien);                       /* pas de nom d'UAM */
    a = pair(k);
    memcpy(o + a, adr, sizeof adr);
    k = a + sizeof adr;
    be16_ecrire(o + 28, (uint16_t)a);
    be16_ecrire(o, (uint16_t)k);
    return k;
}

/* --- adresses ------------------------------------------------------------------------ */
int ip_lire(const unsigned char *s, uint8_t ip[4], uint16_t *port)
{
    unsigned debut = 1, fin = s[0], i, n = 0, chiffres = 0;
    unsigned long v = 0;
    while (debut <= fin && s[debut] == ' ') debut++;
    while (fin >= debut && s[fin] == ' ') fin--;
    *port = 548;
    for (i = debut; i <= fin; i++) {
        unsigned char c = s[i];
        if (c >= '0' && c <= '9') {
            v = v * 10 + (c - '0');
            if (++chiffres > 5 || v > 65535) return -1;
        } else if ((c == '.' && n < 3) || (c == ':' && n == 3)) {
            if (!chiffres || v > 255) return -1;
            ip[n++] = (uint8_t)v; v = 0; chiffres = 0;
        } else return -1;
    }
    if (!chiffres) return -1;
    if (n == 3 && v <= 255) { ip[3] = (uint8_t)v; return 0; }
    if (n == 4 && v >= 1) { *port = (uint16_t)v; return 0; }
    return -1;
}

void ip_ecrire(const uint8_t ip[4], unsigned char s[16])
{
    int i, k = 0, n, v;
    char t[3];
    for (i = 0; i < 4; i++) {
        v = ip[i]; n = 0;
        do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (n) s[++k] = (unsigned char)t[--n];
        if (i < 3) s[++k] = '.';
    }
    s[0] = (unsigned char)k;
}
