/* cv_icone.c - icône personnalisée 32 x 32 (voir cv_icone.h).
 *
 * Le kit d'essais (outils/kit_icones.py) a été fabriqué par Pillow 12 ; la
 * variante choisie (C3) y est : resize(LANCZOS) puis UnsharpMask(0,6 ; 60 %).
 * On refait ici les mêmes calculs, en entiers comme Pillow (coefficients en
 * virgule fixe sur 22 bits, image intermédiaire arrondie à 8 bits), pour
 * obtenir les mêmes octets : tests/icone.sh compare les deux.
 *
 * Une seule différence voulue : une grande image est d'abord réduite par
 * moyenne de blocs k x k (k entier, image intermédiaire de 128 à 255 px).
 * Un passage unique et quelques centaines de Ko, au lieu d'un filtre de
 * plusieurs centaines de points par pixel sur un scan de 20 Mpx. Pillow
 * fait de même avec reduce() (option reducing_gap) ; l'écart est invisible.
 *
 * ICN# (noir et blanc) : tramage de Floyd-Steinberg de Pillow, à l'identique.
 *
 * Calculs repris de Pillow (Resample.c, BoxBlur.c, UnsharpMask.c, Convert.c),
 * licence MIT-CMU : voir commun/LICENCE-Pillow.txt. */
#include <math.h>
#include <string.h>
#include "cv_icone.h"
#include "cv_core.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define INTER 128                     /* image intermédiaire : 128 à 255 px de côté */
#define PREC  22                      /* virgule fixe de Pillow (32 - 8 - 2) */

static unsigned char borne8(long v) { return v <= 0 ? 0 : v >= 255 ? 255 : (unsigned char)v; }

/* --- Lanczos 3, comme Pillow (Resample.c) --------------------------------- */

static double sinc(double x)
{
    if (x == 0.0) return 1.0;
    x *= M_PI;
    return sin(x) / x;
}

static double lanczos(double x) { return (x >= -3.0 && x < 3.0) ? sinc(x) * sinc(x / 3) : 0.0; }

/* Coefficients ni -> no : pour chaque point de sortie, premier point lu,
 * nombre de points, poids en virgule fixe. NULL si la mémoire manque. */
static long *coefficients(int ni, int no, int *ks, int *bornes)
{
    double echelle = (double)ni / no, f = echelle < 1 ? 1 : echelle, sup = 3.0 * f, ss = 1.0 / f;
    int k = (int)ceil(sup) * 2 + 1, x, i;
    long *c = (long *)cv_mem_malloc((size_t)no * k * sizeof *c);
    double *w = (double *)cv_mem_malloc((size_t)k * sizeof *w);
    if (!c || !w) { cv_mem_free(c); cv_mem_free(w); return NULL; }
    for (x = 0; x < no; x++) {
        double centre = (x + 0.5) * echelle, somme = 0;
        int a = (int)(centre - sup + 0.5), b = (int)(centre + sup + 0.5);
        if (a < 0) a = 0;
        if (b > ni) b = ni;
        for (i = 0; i < b - a; i++) { w[i] = lanczos((i + a - centre + 0.5) * ss); somme += w[i]; }
        for (i = 0; i < b - a; i++) {
            double v = (somme != 0.0 ? w[i] / somme : w[i]) * (1L << PREC);
            c[(long)x * k + i] = (long)(v < 0 ? v - 0.5 : v + 0.5);
        }
        bornes[2 * x] = a;
        bornes[2 * x + 1] = b - a;
    }
    cv_mem_free(w);
    *ks = k;
    return c;
}

/* Une passe (lignes ou colonnes) : n lignes de ni points -> n lignes de no
 * points ; pas_p entre deux points, pas_l entre deux lignes, 3 couches. */
static int passe(const unsigned char *src, long ps, long ls, int ni,
                 unsigned char *dst, long pd, long ld, int no, int n)
{
    int bornes[2 * 256], ks, x, y, i, c;
    long *k = no <= 256 ? coefficients(ni, no, &ks, bornes) : NULL;
    if (!k) return -1;
    for (y = 0; y < n; y++)
        for (x = 0; x < no; x++) {
            const long *kx = k + (long)x * ks;
            const unsigned char *s = src + (long)y * ls + (long)bornes[2 * x] * ps;
            unsigned char *d = dst + (long)y * ld + (long)x * pd;
            for (c = 0; c < 3; c++) {
                long acc = 1L << (PREC - 1);
                for (i = 0; i < bornes[2 * x + 1]; i++) acc += s[(long)i * ps + c] * kx[i];
                d[c] = acc < 0 ? 0 : borne8(acc >> PREC);
            }
        }
    cv_mem_free(k);
    return 0;
}

/* --- Netteté : UnsharpMask de Pillow (flou gaussien par 3 + 3 passes de
 * flou de boîte à rayon fractionnaire, arrondies à 8 bits) ----------------- */

static float rayon_boite(float sigma, int passes)
{
    float s2 = sigma * sigma / passes, L, l, a;
    L = (float)sqrt(12.0 * s2 + 1.0);
    l = (float)floor((L - 1.0) / 2.0);
    a = (2 * l + 1) * (l * (l + 1) - 3 * s2);
    a /= 6 * (s2 - (l + 1) * (l + 1));
    return l + a;
}

static void flou_ligne(unsigned char *p, long pas, int n, int r, unsigned long ww, unsigned long fw,
                       unsigned char *t)
{
    int x, j;
    for (x = 0; x < n; x++) t[x] = p[(long)x * pas];
    for (x = 0; x < n; x++) {
        unsigned long acc = 0;
        int g = x - r - 1, d = x + r + 1;
        for (j = x - r; j <= x + r; j++) acc += t[j < 0 ? 0 : j >= n ? n - 1 : j];
        acc = acc * ww + (unsigned long)(t[g < 0 ? 0 : g] + t[d >= n ? n - 1 : d]) * fw;
        p[(long)x * pas] = (unsigned char)((acc + (1UL << 23)) >> 24);
    }
}

static void nettete(unsigned char *im, int w, int h, float sigma, int pourcent)
{
    unsigned char flou[32 * 32 * 3], t[32];
    float rf = rayon_boite(sigma, 3);
    int r = (int)rf, x, y, c, k;
    unsigned long ww = (unsigned long)((float)(1L << 24) / (rf * 2 + 1));
    unsigned long fw = ((1UL << 24) - (unsigned long)(r * 2 + 1) * ww) / 2;
    memcpy(flou, im, (size_t)w * h * 3);
    for (c = 0; c < 3; c++) {
        for (y = 0; y < h; y++) for (k = 0; k < 3; k++) flou_ligne(flou + (long)y * w * 3 + c, 3, w, r, ww, fw, t);
        for (x = 0; x < w; x++) for (k = 0; k < 3; k++) flou_ligne(flou + (long)x * 3 + c, (long)w * 3, h, r, ww, fw, t);
    }
    for (k = 0; k < w * h * 3; k++) {
        int d = im[k] - flou[k];
        im[k] = borne8(im[k] + d * pourcent / 100);
    }
}

/* --- Réduction -------------------------------------------------------------- */

int cv_icone_reduire(const unsigned char *px, int w, int h, int comp, unsigned char carre[32 * 32 * 3])
{
    int k, iw, ih, tw, th, x, y, bx, by, r = -1, grand = w > h ? w : h;
    unsigned char *inter = NULL, *tmp = NULL, fin[32 * 32 * 3];
    unsigned long *acc = NULL;

    if (w < 1 || h < 1) return -1;
    k = grand / INTER;
    if (k < 1) k = 1;
    iw = (w + k - 1) / k;
    ih = (h + k - 1) / k;
    tw = (int)(((long)w * 64 + grand) / (2L * grand));     /* image entière dans 32 x 32 */
    th = (int)(((long)h * 64 + grand) / (2L * grand));
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;

    /* 1. moyenne de blocs k x k, transparence posée sur du blanc */
    inter = (unsigned char *)cv_mem_malloc((size_t)iw * ih * 3);
    acc = (unsigned long *)cv_mem_malloc((size_t)iw * 4 * sizeof *acc);
    tmp = (unsigned char *)cv_mem_malloc((size_t)tw * ih * 3);
    if (!inter || !acc || !tmp) goto fin;
    for (by = 0; by < ih; by++) {
        memset(acc, 0, (size_t)iw * 4 * sizeof *acc);
        for (y = by * k; y < h && y < by * k + k; y++) {
            const unsigned char *p = px + (long)y * w * comp;
            for (x = 0; x < w; x++, p += comp) {
                unsigned long *a = acc + (x / k) * 4;
                if (comp == 4 && p[3] != 255) {
                    unsigned v = p[3], f = 255 * (255 - v);
                    a[0] += (p[0] * v + f) / 255; a[1] += (p[1] * v + f) / 255; a[2] += (p[2] * v + f) / 255;
                } else { a[0] += p[0]; a[1] += p[1]; a[2] += p[2]; }
                a[3]++;
            }
        }
        for (bx = 0; bx < iw; bx++) {
            unsigned long *a = acc + bx * 4, n = a[3];
            unsigned char *d = inter + ((long)by * iw + bx) * 3;
            d[0] = (unsigned char)((a[0] + n / 2) / n);
            d[1] = (unsigned char)((a[1] + n / 2) / n);
            d[2] = (unsigned char)((a[2] + n / 2) / n);
        }
    }

    /* 2. Lanczos 3 : lignes puis colonnes ; 3. netteté légère */
    if (passe(inter, 3, (long)iw * 3, iw, tmp, 3, (long)tw * 3, tw, ih)) goto fin;
    if (passe(tmp, (long)tw * 3, 3, ih, fin, (long)tw * 3, 3, th, tw)) goto fin;
    nettete(fin, tw, th, 0.6f, 60);

    /* 4. au centre du carré blanc */
    memset(carre, 255, 32 * 32 * 3);
    for (y = 0; y < th; y++)
        memcpy(carre + ((y + (32 - th) / 2) * 32 + (32 - tw) / 2) * 3, fin + (long)y * tw * 3, (size_t)tw * 3);
    r = 0;
fin:
    cv_mem_free(inter); cv_mem_free(acc); cv_mem_free(tmp);
    return r;
}

/* --- Éléments de l'icns ---------------------------------------------------- */

/* RLE des icns : n < 0x80 -> n+1 octets tels quels ; n >= 0x80 -> l'octet
 * suivant répété n - 125 fois (3 à 130). Même découpage que kit_icones.py. */
static size_t rle(const unsigned char *p, int n, unsigned char *o)
{
    size_t m = 0;
    int i = 0;
    while (i < n) {
        int j = i, k;
        while (j < n && j - i < 130 && p[j] == p[i]) j++;
        if (j - i >= 3) { o[m++] = (unsigned char)(0x80 + (j - i) - 3); o[m++] = p[i]; i = j; continue; }
        k = i;
        while (k < n && k - i < 128) {
            if (k + 2 < n && p[k] == p[k + 1] && p[k] == p[k + 2]) break;
            k++;
        }
        o[m++] = (unsigned char)(k - i - 1);
        memcpy(o + m, p + i, (size_t)(k - i));
        m += (size_t)(k - i);
        i = k;
    }
    return m;
}

/* ICN# : luminance (rgb2l de Pillow), Floyd-Steinberg (tobilevel de Pillow,
 * noir si <= 128), puis masque plein ; 128 + 128 octets, 1 = noir / dedans. */
static void icn(const unsigned char *carre, unsigned char *o)
{
    int err[33], x, y;
    memset(err, 0, sizeof err);
    memset(o, 0, 128);
    for (y = 0; y < 32; y++) {
        int l = 0, l0 = 0, l1 = 0, l2, d2;
        for (x = 0; x < 32; x++) {
            const unsigned char *p = carre + (y * 32 + x) * 3;
            int lum = (int)((p[0] * 19595L + p[1] * 38470L + p[2] * 7471L + 0x8000L) >> 16);
            l = lum + (l + err[x + 1]) / 16;
            l = l <= 0 ? 0 : l > 255 ? 255 : l;
            if (l <= 128) o[y * 4 + x / 8] |= (unsigned char)(0x80 >> (x & 7));
            else l -= 255;
            l2 = l; d2 = l + l;
            l += d2; err[x] = l + l0;
            l += d2; l0 = l + l1; l1 = l2;
            l += d2;
        }
        err[32] = l0;
    }
    memset(o + 128, 0xFF, 128);
}

static void mot(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}

static unsigned long lire_mot(const unsigned char *p)
{
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3];
}

size_t cv_icone_fourche(const unsigned char carre[32 * 32 * 3], unsigned char *out)
{
    unsigned char plan[1024], *ic = out + 260, *e, *carte;
    size_t n_icns, n_data, m = 0;
    int c, i;

    memset(out, 0, 256);
    memcpy(ic, "icns", 4);                               /* icns : ICN#, il32, l8mk */
    e = ic + 8;
    memcpy(e, "ICN#", 4); mot(e + 4, 8 + 256); icn(carre, e + 8); e += 8 + 256;
    memcpy(e, "il32", 4);
    for (c = 0; c < 3; c++) {
        for (i = 0; i < 1024; i++) plan[i] = carre[i * 3 + c];
        m += rle(plan, 1024, e + 8 + m);
    }
    mot(e + 4, (unsigned long)(8 + m)); e += 8 + m;
    memcpy(e, "l8mk", 4); mot(e + 4, 8 + 1024); memset(e + 8, 255, 1024); e += 8 + 1024;
    n_icns = (size_t)(e - ic);
    mot(ic + 4, (unsigned long)n_icns);
    mot(out + 256, (unsigned long)n_icns);               /* données : longueur, ressource */
    n_data = 4 + n_icns;

    mot(out, 256);                                       /* en-tête */
    mot(out + 4, (unsigned long)(256 + n_data));
    mot(out + 8, (unsigned long)n_data);
    mot(out + 12, 50);

    carte = out + 256 + n_data;                          /* carte de 50 octets */
    memset(carte, 0, 50);
    memcpy(carte, out, 16);
    carte[25] = 28;                                      /* liste des types */
    carte[27] = 50;                                      /* liste des noms : vide */
    memcpy(carte + 30, "icns", 4);                       /* 1 type, 1 ressource */
    carte[37] = 10;                                      /* ses références */
    carte[38] = (unsigned char)((CV_ICONE_ID >> 8) & 0xFF);
    carte[39] = (unsigned char)(CV_ICONE_ID & 0xFF);
    carte[40] = carte[41] = 0xFF;                        /* sans nom */
    carte[42] = 0x20;                                    /* purgeable, données en 0 */
    return 256 + n_data + 50;
}

size_t cv_icone(const unsigned char *px, int w, int h, int comp, unsigned char *out)
{
    unsigned char carre[32 * 32 * 3];
    if (cv_icone_reduire(px, w, h, comp, carre)) return 0;
    return cv_icone_fourche(carre, out);
}

int cv_icone_ecart(const unsigned char a[32 * 32 * 3], const unsigned char b[32 * 32 * 3], int *max)
{
    long somme = 0;
    int i, m = 0;
    for (i = 0; i < 32 * 32 * 3; i++) {
        int d = a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
        somme += d;
        if (d > m) m = d;
    }
    if (max) *max = m;
    return (int)((somme * 100 + 1536) / 3072);
}

/* Relit la carte avec méfiance : tout décalage hors de la fourche -> 0 */
int cv_icone_presente(const unsigned char *f, size_t n)
{
    unsigned long od, oc, ld, lc, ot, nt, k;
    const unsigned char *carte, *tl;
    if (n < 16) return 0;
    od = lire_mot(f); oc = lire_mot(f + 4); ld = lire_mot(f + 8); lc = lire_mot(f + 12);
    if (od > n || ld > n - od || oc > n || lc > n - oc || lc < 30) return 0;
    carte = f + oc;
    ot = ((unsigned long)carte[24] << 8) | carte[25];
    if (ot + 2 > lc) return 0;
    tl = carte + ot;
    nt = (((unsigned long)tl[0] << 8) | tl[1]) + 1;
    if (nt > 0x8000 || ot + 2 + nt * 8 > lc) return 0;
    for (k = 0; k < nt; k++) {
        const unsigned char *t = tl + 2 + k * 8;
        unsigned long nr = (((unsigned long)t[4] << 8) | t[5]) + 1, orl = ((unsigned long)t[6] << 8) | t[7], j;
        if (memcmp(t, "icns", 4)) continue;
        if (ot + orl + nr * 12 > lc) return 0;
        for (j = 0; j < nr; j++) {
            const unsigned char *r = tl + orl + j * 12;
            unsigned long o = ((unsigned long)r[5] << 16) | ((unsigned long)r[6] << 8) | r[7], lg, p;
            int vus = 0;
            if (((r[0] << 8) | r[1]) != (CV_ICONE_ID & 0xFFFF) || o + 4 > ld) continue;
            lg = lire_mot(f + od + o);
            if (lg < 8 || lg > ld - o - 4 || memcmp(f + od + o + 4, "icns", 4)) return 0;
            for (p = 8; p + 8 <= lg; p += lire_mot(f + od + o + 4 + p + 4)) {
                const unsigned char *el = f + od + o + 4 + p;
                unsigned long le = lire_mot(el + 4);
                if (le < 8 || le > lg - p) return 0;
                if (!memcmp(el, "ICN#", 4) && le == 8 + 256) vus |= 1;
                if (!memcmp(el, "il32", 4)) vus |= 2;
                if (!memcmp(el, "l8mk", 4) && le == 8 + 1024) vus |= 4;
            }
            return vus == 7;
        }
    }
    return 0;
}

/* --- Fichier complet ? Parcours de la structure, pas une simple recherche
 * de la marque de fin (une vignette EXIF en contient une au début). ------ */

static int jpeg_complet(const unsigned char *b, size_t n)
{
    size_t i = 2;
    if (n < 4 || b[0] != 0xFF || b[1] != 0xD8) return 0;
    while (i + 1 < n) {
        unsigned m;
        size_t lg;
        if (b[i] != 0xFF) { i++; continue; }             /* octets parasites : tolérés */
        m = b[i + 1];
        if (m == 0xFF) { i++; continue; }                /* bourrage */
        if (m == 0xD9) return 1;                         /* fin d'image */
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD7)) { i += 2; continue; }
        if (i + 4 > n) return 0;
        lg = ((size_t)b[i + 2] << 8) | b[i + 3];
        if (lg < 2 || lg > n - i - 2) return 0;
        i += 2 + lg;
        if (m != 0xDA) continue;
        while (i + 1 < n) {                              /* données compressées */
            const unsigned char *q = (const unsigned char *)memchr(b + i, 0xFF, n - i - 1);
            if (!q) return 0;
            i = (size_t)(q - b);
            m = b[i + 1];
            if (m == 0x00 || (m >= 0xD0 && m <= 0xD7)) i += 2;
            else if (m == 0xFF) i++;
            else break;                                  /* marque suivante */
        }
    }
    return 0;
}

static int png_complet(const unsigned char *b, size_t n)
{
    size_t i = 8;
    while (i + 12 <= n) {
        unsigned long lg = lire_mot(b + i);
        if (!memcmp(b + i + 4, "IEND", 4)) return 1;
        if (lg > n - i - 12) return 0;
        i += 12 + lg;
    }
    return 0;
}

static size_t gif_blocs(const unsigned char *b, size_t n, size_t i)   /* sous-blocs, 0 si coupé */
{
    while (i < n && b[i]) i += 1 + b[i];
    return i < n ? i + 1 : 0;
}

static int gif_complet(const unsigned char *b, size_t n)
{
    size_t i = 13;
    if (n < 13) return 0;
    if (b[10] & 0x80) i += 3u << ((b[10] & 7) + 1);      /* palette globale */
    while (i < n) {
        if (b[i] == 0x3B) return 1;
        if (b[i] == 0x21) {                              /* extension */
            if (i + 2 >= n || !(i = gif_blocs(b, n, i + 2))) return 0;
        } else if (b[i] == 0x2C) {                       /* image */
            if (i + 10 >= n) return 0;
            if (b[i + 9] & 0x80) i += 3u << ((b[i + 9] & 7) + 1);
            if (i + 11 >= n || !(i = gif_blocs(b, n, i + 11))) return 0;
        } else return 0;
    }
    return 0;
}

int cv_complet(const unsigned char *b, size_t n, int type)
{
    if (type == CV_JPEG) return jpeg_complet(b, n);
    if (type == CV_PNG) return png_complet(b, n);
    if (type == CV_GIF) return gif_complet(b, n);
    return 1;
}
