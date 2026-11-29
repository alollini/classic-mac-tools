/* cv_jpeg.c - voir cv_jpeg.h. Algorithme, tables et ordre des calculs repris
 * de stb_image_write 1.19 (domaine public, Sean Barrett) : la sortie est
 * identique octet pour octet (vérifié par tests/lancer.sh). */
#include <stddef.h>
#include <string.h>
#include "cv_jpeg.h"

int cv_altivec = 0;
int cv_jpeg_faux = 0;

const unsigned char cv_jpeg_zigzag[64] = {
    0,1,5,6,14,15,27,28,2,4,7,13,16,26,29,42,3,8,12,17,25,30,41,43,9,11,18,
    24,31,40,44,53,10,19,23,32,39,45,52,54,20,22,33,38,46,51,55,60,21,34,37,47,50,56,59,61,35,36,48,49,57,58,62,63 };

/* --- Tables de Huffman standard (annexe K de la norme), comme stb -------- */
static const unsigned char dc_lum_n[] = {0,0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static const unsigned char dc_lum_v[] = {0,1,2,3,4,5,6,7,8,9,10,11};
static const unsigned char ac_lum_n[] = {0,0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d};
static const unsigned char ac_lum_v[] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,
    0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
    0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,
    0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,
    0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
    0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };
static const unsigned char dc_chr_n[] = {0,0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static const unsigned char dc_chr_v[] = {0,1,2,3,4,5,6,7,8,9,10,11};
static const unsigned char ac_chr_n[] = {0,0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static const unsigned char ac_chr_v[] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,
    0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
    0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,
    0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,
    0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
    0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };

/* code et longueur de chaque symbole, calculés une fois (annexe C) */
static unsigned short HT_ydc[256][2], HT_yac[256][2], HT_uvdc[256][2], HT_uvac[256][2];

static void construire(unsigned short ht[256][2], const unsigned char *n, const unsigned char *v)
{
    int lg, i, k = 0;
    unsigned int code = 0;
    for (lg = 1; lg <= 16; lg++) {
        for (i = 0; i < n[lg]; i++, k++) {
            ht[v[k]][0] = (unsigned short)code++;
            ht[v[k]][1] = (unsigned short)lg;
        }
        code <<= 1;
    }
}

/* --- Sortie par paquets ---------------------------------------------------- */
typedef struct {
    cv_jpeg_sortie *f; void *ctx;
    unsigned char t[4096]; int n;
    unsigned int bits; int nbits;
} Ecrivain;

static void vider(Ecrivain *e) { if (e->n) { e->f(e->ctx, e->t, e->n); e->n = 0; } }
static void octet(Ecrivain *e, unsigned char c) { if (e->n == (int)sizeof e->t) vider(e); e->t[e->n++] = c; }
static void octets(Ecrivain *e, const unsigned char *p, int n) { while (n--) octet(e, *p++); }

static void ecrire_bits(Ecrivain *e, const unsigned short *bs)
{
    unsigned int buf = e->bits;
    int cnt = e->nbits + bs[1];
    buf |= (unsigned int)bs[0] << (24 - cnt);
    while (cnt >= 8) {
        unsigned char c = (unsigned char)((buf >> 16) & 255);
        octet(e, c);
        if (c == 255) octet(e, 0);
        buf <<= 8;
        cnt -= 8;
    }
    e->bits = buf; e->nbits = cnt;
}

static void calc_bits(int val, unsigned short bits[2])
{
    int t = val < 0 ? -val : val;
    val = val < 0 ? val - 1 : val;
    bits[1] = 1;
    while (t >>= 1) ++bits[1];
    bits[0] = (unsigned short)(val & ((1 << bits[1]) - 1));
}

/* Codage d'un bloc quantifié (DU dans l'ordre zigzag), comme stbiw__jpg_processDU */
static int coder(Ecrivain *e, const int *DU, int DC, unsigned short HTDC[256][2], unsigned short HTAC[256][2])
{
    const unsigned short EOB[2] = { HTAC[0x00][0], HTAC[0x00][1] };
    const unsigned short M16[2] = { HTAC[0xF0][0], HTAC[0xF0][1] };
    int diff = DU[0] - DC, i, fin;
    if (diff == 0) ecrire_bits(e, HTDC[0]);
    else {
        unsigned short bits[2];
        calc_bits(diff, bits);
        ecrire_bits(e, HTDC[bits[1]]);
        ecrire_bits(e, bits);
    }
    for (fin = 63; fin > 0 && DU[fin] == 0; --fin) ;
    if (fin == 0) { ecrire_bits(e, EOB); return DU[0]; }
    for (i = 1; i <= fin; ++i) {
        int debut = i, zeros;
        unsigned short bits[2];
        for (; DU[i] == 0 && i <= fin; ++i) ;
        zeros = i - debut;
        if (zeros >= 16) {
            int k, lng = zeros >> 4;
            for (k = 1; k <= lng; ++k) ecrire_bits(e, M16);
            zeros &= 15;
        }
        calc_bits(DU[i], bits);
        ecrire_bits(e, HTAC[(zeros << 4) + bits[1]]);
        ecrire_bits(e, bits);
    }
    if (fin != 63) ecrire_bits(e, EOB);
    return DU[0];
}

/* --- Bloc 8x8, version C (référence) ---------------------------------------- */
static void dct(float *d0p, float *d1p, float *d2p, float *d3p, float *d4p, float *d5p, float *d6p, float *d7p)
{
    float d0 = *d0p, d1 = *d1p, d2 = *d2p, d3 = *d3p, d4 = *d4p, d5 = *d5p, d6 = *d6p, d7 = *d7p;
    float z1, z2, z3, z4, z5, z11, z13;
    float tmp0 = d0 + d7, tmp7 = d0 - d7, tmp1 = d1 + d6, tmp6 = d1 - d6;
    float tmp2 = d2 + d5, tmp5 = d2 - d5, tmp3 = d3 + d4, tmp4 = d3 - d4;
    float tmp10 = tmp0 + tmp3, tmp13 = tmp0 - tmp3, tmp11 = tmp1 + tmp2, tmp12 = tmp1 - tmp2;
    d0 = tmp10 + tmp11;
    d4 = tmp10 - tmp11;
    z1 = (tmp12 + tmp13) * 0.707106781f;
    d2 = tmp13 + z1;
    d6 = tmp13 - z1;
    tmp10 = tmp4 + tmp5;
    tmp11 = tmp5 + tmp6;
    tmp12 = tmp6 + tmp7;
    z5 = (tmp10 - tmp12) * 0.382683433f;
    z2 = tmp10 * 0.541196100f + z5;
    z4 = tmp12 * 1.306562965f + z5;
    z3 = tmp11 * 0.707106781f;
    z11 = tmp7 + z3;
    z13 = tmp7 - z3;
    *d5p = z13 + z2;
    *d3p = z13 - z2;
    *d1p = z11 + z4;
    *d7p = z11 - z4;
    *d0p = d0; *d2p = d2; *d4p = d4; *d6p = d6;
}

static void plan(float *C, const float *fdtbl, int *DU)
{
    int o, j;
    for (o = 0; o < 64; o += 8) dct(&C[o], &C[o+1], &C[o+2], &C[o+3], &C[o+4], &C[o+5], &C[o+6], &C[o+7]);
    for (o = 0; o < 8; ++o) dct(&C[o], &C[o+8], &C[o+16], &C[o+24], &C[o+32], &C[o+40], &C[o+48], &C[o+56]);
    for (j = 0; j < 64; ++j) {
        float v = C[j] * fdtbl[j];
        DU[cv_jpeg_zigzag[j]] = (int)(v < 0 ? v - 0.5f : v + 0.5f);
    }
}

void cv_jpeg_bloc_c(const unsigned char *rr, const unsigned char *gg, const unsigned char *bb,
                    const float *fd_y, const float *fd_uv, int *du_y, int *du_u, int *du_v)
{
    float Y[64], U[64], V[64];
    int pos;
    for (pos = 0; pos < 64; ++pos) {
        float r = rr[pos], g = gg[pos], b = bb[pos];
        Y[pos] = +0.29900f*r + 0.58700f*g + 0.11400f*b - 128;
        U[pos] = -0.16874f*r - 0.33126f*g + 0.50000f*b;
        V[pos] = +0.50000f*r - 0.41869f*g - 0.08131f*b;
    }
    plan(Y, fd_y, du_y);
    plan(U, fd_uv, du_u);
    plan(V, fd_uv, du_v);
}

/* --- Image entière --------------------------------------------------------- */

/* tampons de bloc, alignés sur 16 octets pour AltiVec */
static unsigned char bR[64] __attribute__((aligned(16)));
static unsigned char bG[64] __attribute__((aligned(16)));
static unsigned char bB[64] __attribute__((aligned(16)));
static float fdY[64] __attribute__((aligned(16)));
static float fdUV[64] __attribute__((aligned(16)));

int cv_jpeg_ecrire(cv_jpeg_sortie *f, void *ctx, int w, int h, int comp,
                   const unsigned char *px, int qualite)
{
    static const int YQT[] = {16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,18,22,
                              37,56,68,109,103,77,24,35,55,64,81,104,113,92,49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99};
    static const int UVQT[] = {17,18,24,47,99,99,99,99,18,21,26,66,99,99,99,99,24,26,56,99,99,99,99,99,47,66,99,99,99,99,99,99,
                               99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99};
    static const float aasf[] = { 1.0f * 2.828427125f, 1.387039845f * 2.828427125f, 1.306562965f * 2.828427125f, 1.175875602f * 2.828427125f,
                                  1.0f * 2.828427125f, 0.785694958f * 2.828427125f, 0.541196100f * 2.828427125f, 0.275899379f * 2.828427125f };
    static const unsigned char head0[] = { 0xFF,0xD8,0xFF,0xE0,0,0x10,'J','F','I','F',0,1,1,0,0,1,0,1,0,0,0xFF,0xDB,0,0x84,0 };
    static const unsigned char head2[] = { 0xFF,0xDA,0,0xC,3,1,0,2,0x11,3,0x11,0,0x3F,0 };
    static const unsigned short remplissage[] = { 0x7F, 7 };
    static Ecrivain e;                    /* 4 Ko : hors de la pile */
    unsigned char YTable[64], UVTable[64], head1[24];
    int DUY[64], DUU[64], DUV[64];
    int i, k, row, col, x, y, DCY = 0, DCU = 0, DCV = 0, ofsG, ofsB;
    long stride;
    cv_jpeg_bloc_fn *bloc = cv_jpeg_bloc_c;
#ifdef CV_AVEC_ALTIVEC
    int av = 0;
#endif

    if (cv_jpeg_faux) return 0;           /* contrôle au démarrage raté : jamais de JPEG faux */
    if (!px || comp < 1 || comp > 4 || w <= 0 || h <= 0 || w > 65535 || h > 65535) return 0;
    if (qualite <= 90) return 0;          /* sous-échantillonnage : laissé à stb */
    if (qualite > 100) qualite = 100;
    qualite = 200 - qualite * 2;

    if (!HT_ydc[0][1]) {
        construire(HT_ydc, dc_lum_n, dc_lum_v); construire(HT_yac, ac_lum_n, ac_lum_v);
        construire(HT_uvdc, dc_chr_n, dc_chr_v); construire(HT_uvac, ac_chr_n, ac_chr_v);
    }
    for (i = 0; i < 64; ++i) {
        int uvti, yti = (YQT[i] * qualite + 50) / 100;
        YTable[cv_jpeg_zigzag[i]] = (unsigned char)(yti < 1 ? 1 : yti > 255 ? 255 : yti);
        uvti = (UVQT[i] * qualite + 50) / 100;
        UVTable[cv_jpeg_zigzag[i]] = (unsigned char)(uvti < 1 ? 1 : uvti > 255 ? 255 : uvti);
    }
    for (row = 0, k = 0; row < 8; ++row)
        for (col = 0; col < 8; ++col, ++k) {
            fdY[k]  = 1 / (YTable [cv_jpeg_zigzag[k]] * aasf[row] * aasf[col]);
            fdUV[k] = 1 / (UVTable[cv_jpeg_zigzag[k]] * aasf[row] * aasf[col]);
        }

    e.f = f; e.ctx = ctx; e.n = 0; e.bits = 0; e.nbits = 0;
    octets(&e, head0, sizeof head0);
    octets(&e, YTable, 64);
    octet(&e, 1);
    octets(&e, UVTable, 64);
    {
        const unsigned char t[24] = { 0xFF,0xC0,0,0x11,8,(unsigned char)(h>>8),(unsigned char)h,(unsigned char)(w>>8),(unsigned char)w,
                                      3,1,0x11,0,2,0x11,1,3,0x11,1,0xFF,0xC4,0x01,0xA2,0 };
        memcpy(head1, t, sizeof head1);
    }
    octets(&e, head1, sizeof head1);
    octets(&e, dc_lum_n + 1, sizeof dc_lum_n - 1); octets(&e, dc_lum_v, sizeof dc_lum_v);
    octet(&e, 0x10);
    octets(&e, ac_lum_n + 1, sizeof ac_lum_n - 1); octets(&e, ac_lum_v, sizeof ac_lum_v);
    octet(&e, 1);
    octets(&e, dc_chr_n + 1, sizeof dc_chr_n - 1); octets(&e, dc_chr_v, sizeof dc_chr_v);
    octet(&e, 0x11);
    octets(&e, ac_chr_n + 1, sizeof ac_chr_n - 1); octets(&e, ac_chr_v, sizeof ac_chr_v);
    octets(&e, head2, sizeof head2);

#ifdef CV_AVEC_ALTIVEC
    /* AltiVec seulement si tous les tampons sont bien alignés (sinon : C) */
    if (cv_altivec && !(((unsigned long)bR | (unsigned long)bG | (unsigned long)bB |
                         (unsigned long)fdY | (unsigned long)fdUV) & 15) && cv_av_debut()) {
        bloc = cv_jpeg_bloc_av;
        av = 1;
    }
#endif

    ofsG = comp > 2 ? 1 : 0;
    ofsB = comp > 2 ? 2 : 0;
    stride = (long)w * comp;
    for (y = 0; y < h; y += 8) {
        for (x = 0; x < w; x += 8) {
            int pos = 0;
            if (x + 8 <= w && y + 8 <= h) {           /* bloc entier : sans bornes */
                for (row = 0; row < 8; ++row) {
                    const unsigned char *p = px + (y + row) * stride + (long)x * comp;
                    for (col = 0; col < 8; ++col, ++pos, p += comp) {
                        bR[pos] = p[0]; bG[pos] = p[ofsG]; bB[pos] = p[ofsB];
                    }
                }
            } else {                                  /* bord : dernière ligne/colonne répétée */
                for (row = y; row < y + 8; ++row) {
                    long base = (long)(row < h ? row : h - 1) * stride;
                    for (col = x; col < x + 8; ++col, ++pos) {
                        const unsigned char *p = px + base + (long)(col < w ? col : w - 1) * comp;
                        bR[pos] = p[0]; bG[pos] = p[ofsG]; bB[pos] = p[ofsB];
                    }
                }
            }
            bloc(bR, bG, bB, fdY, fdUV, DUY, DUU, DUV);
            DCY = coder(&e, DUY, DCY, HT_ydc, HT_yac);
            DCU = coder(&e, DUU, DCU, HT_uvdc, HT_uvac);
            DCV = coder(&e, DUV, DCV, HT_uvdc, HT_uvac);
        }
    }
#ifdef CV_AVEC_ALTIVEC
    if (av) cv_av_fin();
#endif
    ecrire_bits(&e, remplissage);
    octet(&e, 0xFF);
    octet(&e, 0xD9);
    vider(&e);
    return 1;
}

/* --- Contrôle au démarrage ------------------------------------------------- */
/* Image d'essai de 24 x 16 (6 blocs, valeurs de 0 à 255, transitions
 * franches), codée en qualité 99 comme les conversions ; empreinte FNV-1a
 * de tout le fichier produit. La valeur attendue vient du calcul C sur PC ;
 * le même nombre sort sous qemu en PowerPC, avec et sans AltiVec
 * (iconizer/tests/encodeur.sh). Sous SheepShaver, avant la correction des
 * fusions de cv_altivec.c, le calcul AltiVec donnait un autre nombre. */
#define ESSAI_W 24
#define ESSAI_H 16
#define ESSAI_EMPREINTE 0x23927FA5UL

static void essai_sortie(void *ctx, void *data, int n)
{
    unsigned long *h = (unsigned long *)ctx;
    const unsigned char *p = (const unsigned char *)data;
    while (n-- > 0) { *h ^= *p++; *h = (*h * 16777619UL) & 0xFFFFFFFFUL; }
}

unsigned long cv_jpeg_empreinte_essai(void)
{
    static unsigned char px[ESSAI_W * ESSAI_H * 3];
    unsigned long h = 2166136261UL;
    int i;
    for (i = 0; i < ESSAI_W * ESSAI_H * 3; i++) {
        int x = (i / 3) % ESSAI_W, y = (i / 3) / ESSAI_W, c = i % 3;
        px[i] = (unsigned char)(((x * 37 + y * 91 + c * 53) ^ (x * y * 13)) + ((((x >> 2) + (y >> 2) + c) & 1) ? 128 : 0));
    }
    if (!cv_jpeg_ecrire(essai_sortie, &h, ESSAI_W, ESSAI_H, 3, px, 99)) return 0;
    return h;
}

int cv_jpeg_controler(void)
{
    int r = 0, av = cv_altivec;
    cv_jpeg_faux = 0;
    cv_altivec = 0;                                       /* calcul C d'abord */
    if (cv_jpeg_empreinte_essai() != ESSAI_EMPREINTE) { cv_jpeg_faux = 1; r |= 2; }
    cv_altivec = av;
    if (av && (cv_jpeg_faux || cv_jpeg_empreinte_essai() != ESSAI_EMPREINTE)) { cv_altivec = 0; r |= 1; }
    return r;
}
