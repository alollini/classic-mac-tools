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
    return cv_icone_reduire_forme(px, w, h, comp, w, h, carre);
}

/* tw x th : la place de l'image dans le carré, d'après sa vraie forme fw x fh */
static void place(int fw, int fh, int *tw, int *th)
{
    int fg = fw > fh ? fw : fh;
    *tw = (int)(((long)fw * 64 + fg) / (2L * fg));
    *th = (int)(((long)fh * 64 + fg) / (2L * fg));
    if (*tw < 1) *tw = 1;
    if (*th < 1) *th = 1;
}

int cv_icone_reduire_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh, unsigned char carre[32 * 32 * 3])
{
    int k, iw, ih, tw, th, x, y, bx, by, r = -1, grand = w > h ? w : h;
    unsigned char *inter = NULL, *tmp = NULL, fin[32 * 32 * 3];
    unsigned long *acc = NULL;

    if (w < 1 || h < 1 || fw < 1 || fh < 1) return -1;
    k = grand / INTER;
    if (k < 1) k = 1;
    iw = (w + k - 1) / k;
    ih = (h + k - 1) / k;
    place(fw, fh, &tw, &th);                          /* image entière dans 32 x 32 */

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
    return cv_icone_forme(px, w, h, comp, w, h, out);
}

size_t cv_icone_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh, unsigned char *out)
{
    unsigned char carre[32 * 32 * 3];
    if (cv_icone_reduire_forme(px, w, h, comp, fw, fh, carre)) return 0;
    return cv_icone_fourche(carre, out);
}

size_t cv_icone_incomplete(const unsigned char *px, int w, int h, int comp, long rouge_y, unsigned char *out)
{
    return cv_icone_incomplete_forme(px, w, h, comp, w, h, rouge_y, out);
}

size_t cv_icone_incomplete_forme(const unsigned char *px, int w, int h, int comp, int fw, int fh,
                                 long rouge_y, unsigned char *out)
{
    unsigned char carre[32 * 32 * 3];
    int tw, th, x0, y0, x, y, debut;
    if (w < 1 || h < 1 || cv_icone_reduire_forme(px, w, h, comp, fw, fh, carre)) return 0;
    place(fw, fh, &tw, &th);                          /* même place que cv_icone_reduire_forme */
    x0 = (32 - tw) / 2; y0 = (32 - th) / 2;
    if (rouge_y < 0) rouge_y = h;
    debut = (int)(rouge_y * th / h);
    if (debut > th - 2) debut = th - 2;
    if (debut < 0) debut = 0;
    for (y = debut; y < th; y++)
        for (x = 0; x < tw; x++) {
            unsigned char *p = carre + ((y0 + y) * 32 + x0 + x) * 3;
            p[0] = 255; p[1] = 0; p[2] = 0;
        }
    return cv_icone_fourche(carre, out);
}

size_t cv_icone_rouge(int w, int h, unsigned char *out)
{
    unsigned char px[32 * 32 * 3];
    int grand = w > h ? w : h, rw, rh;
    if (w < 1 || h < 1) w = h = grand = 1;
    rw = (int)((long)w * 32 / grand); rh = (int)((long)h * 32 / grand);
    if (rw < 1) rw = 1;
    if (rh < 1) rh = 1;
    memset(px, 128, sizeof px);
    return cv_icone_incomplete(px, rw, rh, 3, 0, out);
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

/* d6 : icône marquée « incomplète » (cv_icone_incomplete, cv_icone_rouge) ?
 * Ses deux lignes les plus basses qui ne sont pas toutes blanches sont rouge
 * pur partout où elles ne sont pas blanches. */
int cv_icone_bas_rouge(const unsigned char *f, size_t n)
{
    unsigned char px[3][1024];
    const unsigned char *p = NULL, *fin = f + n;
    size_t i, o, m;
    int c, y, x, vues = 0;
    if (!cv_icone_presente(f, n)) return 0;
    for (i = 0; i + 8 < n; i++) if (!memcmp(f + i, "il32", 4)) { p = f + i + 8; break; }
    if (!p) return 0;
    for (c = 0; c < 3; c++)                              /* RLE des icns, plan par plan */
        for (o = 0; o < 1024; ) {
            if (p >= fin) return 0;
            m = *p++;
            if (m < 0x80) {                              /* m + 1 octets tels quels */
                if (m + 1 > 1024 - o || m + 1 > (size_t)(fin - p)) return 0;
                memcpy(px[c] + o, p, m + 1); o += m + 1; p += m + 1;
            } else {                                     /* l'octet suivant, m - 125 fois */
                if (m - 125 > 1024 - o || p >= fin) return 0;
                memset(px[c] + o, *p++, m - 125); o += m - 125;
            }
        }
    for (y = 31; y >= 0 && vues < 2; y--) {
        int blanche = 1;
        for (x = 0; x < 32; x++) {
            int k = y * 32 + x;
            if (px[0][k] == 255 && px[1][k] == 255 && px[2][k] == 255) continue;
            blanche = 0;
            if (px[0][k] != 255 || px[1][k] || px[2][k]) return 0;
        }
        if (!blanche) vues++;
    }
    return vues == 2;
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

static const char NOTE[] = "Plume: incomplete download";

static unsigned char *chiffres(unsigned char *d, unsigned long v)
{
    unsigned char c[12];
    int t = 0;
    do { c[t++] = (unsigned char)('0' + v % 10); v /= 10; } while (v && t < 11);
    while (t) *d++ = c[--t];
    return d;
}

size_t cv_note_incomplet(unsigned long recus, unsigned long attendus, unsigned char *out)
{
    unsigned char *d = out + 4;
    size_t lg;
    memcpy(d, NOTE, sizeof NOTE - 1); d += sizeof NOTE - 1;
    if (attendus) {                                  /* « , 1612345 of 2512345 bytes » */
        memcpy(d, ", ", 2); d = chiffres(d + 2, recus);
        memcpy(d, " of ", 4); d = chiffres(d + 4, attendus);
        memcpy(d, " bytes", 6); d += 6;
    }
    lg = (size_t)(d - out) - 2;                      /* longueur du segment : elle-même + texte */
    out[0] = 0xFF; out[1] = 0xFE; out[2] = (unsigned char)(lg >> 8); out[3] = (unsigned char)lg;
    *d++ = 0xFF; *d++ = 0xD9;
    return (size_t)(d - out);
}

int cv_queue_incomplete(const unsigned char *q, size_t n, int type)
{
    static const unsigned char iend[12] = { 0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82 };
    size_t k;
    if (type == CV_PNG) return n < 12 || memcmp(q + n - 12, iend, 12) != 0;
    if (type != CV_JPEG && type != CV_GIF) return 0;
    while (n && q[n - 1] == 0) n--;                  /* zéros de remplissage après la fin */
    if (type == CV_GIF) return !n || q[n - 1] != 0x3B;
    if (n < 2 || q[n - 2] != 0xFF || q[n - 1] != 0xD9) return 1;
    for (k = 0; k + sizeof NOTE - 1 <= n; k++)        /* note de Plume */
        if (q[k] == 'P' && !memcmp(q + k, NOTE, sizeof NOTE - 1)) return 1;
    return 0;
}

/* --- d5 : lecture d'une fourche quelconque, fusion --------------------------
 * Format : Inside Macintosh, More Macintosh Toolbox, 1-121 (en-tête de 16
 * octets, données « longueur + octets », carte : en-tête recopié, attributs,
 * liste des types (nombre - 1), listes de références de 12 octets, noms). */
static unsigned long u16(const unsigned char *p) { return ((unsigned long)p[0] << 8) | p[1]; }

typedef struct {
    unsigned char type[4];
    int id, attr;
    const unsigned char *nom;               /* chaîne Pascal, ou NULL */
    const unsigned char *data;
    unsigned long n;
} CvRes;

/* Chaque ressource de f passée à cb (qui renvoie 0 pour continuer) ;
 * 0 si la carte est cohérente de bout en bout, -1 sinon. Fourche vide : 0. */
static int parcourir_fourche(const unsigned char *f, size_t n, int (*cb)(void *, const CvRes *), void *ctx)
{
    unsigned long od, oc, ld, lc, ot, on, nt, k;
    const unsigned char *carte, *tl;
    if (n == 0) return 0;
    if (n < 16) return -1;
    od = lire_mot(f); oc = lire_mot(f + 4); ld = lire_mot(f + 8); lc = lire_mot(f + 12);
    if (od > n || ld > n - od || oc > n || lc > n - oc || lc < 28) return -1;
    carte = f + oc;
    ot = u16(carte + 24); on = u16(carte + 26);
    if (ot + 2 > lc || on > lc) return -1;
    tl = carte + ot;
    nt = (u16(tl) + 1) & 0xFFFF;                           /* 0xFFFF : aucun type */
    if (ot + 2 + nt * 8 > lc) return -1;
    for (k = 0; k < nt; k++) {
        const unsigned char *t = tl + 2 + k * 8;
        unsigned long nr = u16(t + 4) + 1, orl = u16(t + 6), j;
        if (ot + orl + nr * 12 > lc) return -1;
        for (j = 0; j < nr; j++) {
            const unsigned char *r = tl + orl + j * 12;
            unsigned long no = u16(r + 2), d = ((unsigned long)r[5] << 16) | ((unsigned long)r[6] << 8) | r[7];
            CvRes x;
            if (d + 4 > ld) return -1;
            memcpy(x.type, t, 4);
            x.id = (int)(short)u16(r);
            x.attr = r[4];
            x.n = lire_mot(f + od + d);
            if (x.n > ld - d - 4) return -1;
            x.data = f + od + d + 4;
            x.nom = NULL;
            if (no != 0xFFFF) {
                if (on + no >= lc || on + no + 1 + carte[on + no] > lc) return -1;
                x.nom = carte + on + no;
            }
            if (cb(ctx, &x)) return -1;
        }
    }
    return 0;
}

/* Ressource de l'icône personnalisée d'un fichier (toutes ses formes) ? */
static int icone_perso(const CvRes *r)
{
    static const char *const t[] = { "icns", "ICN#", "icl4", "icl8", "ics#", "ics4", "ics8", "icm#", "icm4", "icm8" };
    int k;
    if (r->id != CV_ICONE_ID) return 0;
    for (k = 0; k < 10; k++) if (!memcmp(r->type, t[k], 4)) return 1;
    return 0;
}

static int compter_res(void *c, const CvRes *r) { (void)r; ++*(long *)c; return 0; }

int cv_icone_seule(const unsigned char *f, size_t n)
{
    long nb = 0;
    if (!cv_icone_presente(f, n) || parcourir_fourche(f, n, compter_res, &nb)) return 0;
    return nb == 1;                                       /* rien d'autre que l'icns de l'icône */
}

/* d9 : autre forme d'icône personnalisée que notre icns (ICN#, icl8... -16455) */
static int autre_icone(void *c, const CvRes *r)
{
    if (icone_perso(r) && memcmp(r->type, "icns", 4)) ++*(long *)c;
    return 0;
}

/* d9 : éléments de notre icns : ICN#, il32, l8mk, et rien d'autre */
static int icns_nue(void *c, const CvRes *r)
{
    unsigned long p, lg;
    int *ok = (int *)c, vus = 0;
    if (memcmp(r->type, "icns", 4) || r->id != CV_ICONE_ID) return 0;
    if (r->n < 8 || memcmp(r->data, "icns", 4) || (lg = lire_mot(r->data + 4)) > r->n) { *ok = 0; return 0; }
    for (p = 8; p + 8 <= lg; p += lire_mot(r->data + p + 4)) {
        unsigned long le = lire_mot(r->data + p + 4);
        if (le < 8 || le > lg - p) { *ok = 0; return 0; }
        if (!memcmp(r->data + p, "ICN#", 4)) vus |= 1;
        else if (!memcmp(r->data + p, "il32", 4)) vus |= 2;
        else if (!memcmp(r->data + p, "l8mk", 4)) vus |= 4;
        else { *ok = 0; return 0; }
    }
    if (vus != 7) *ok = 0;
    return 0;
}

int cv_icone_exacte(const unsigned char *f, size_t n)
{
    long autres = 0;
    int ok = 1;
    if (!cv_icone_presente(f, n) || parcourir_fourche(f, n, autre_icone, &autres) || autres) return 0;
    if (parcourir_fourche(f, n, icns_nue, &ok)) return 0;
    return ok;
}

typedef struct { const unsigned char *type; int id; const unsigned char *d; unsigned long n; } CvCherche;

static int chercher_res(void *c, const CvRes *r)
{
    CvCherche *q = (CvCherche *)c;
    if (!q->d && !memcmp(r->type, q->type, 4) && (q->id == CV_RES_PREMIERE || r->id == q->id)) { q->d = r->data; q->n = r->n; }
    return 0;
}

const unsigned char *cv_fourche_ressource(const unsigned char *f, size_t n, const char *type, int id, unsigned long *lg)
{
    CvCherche q;
    q.type = (const unsigned char *)type; q.id = id; q.d = NULL; q.n = 0;
    if (parcourir_fourche(f, n, chercher_res, &q) || !q.d) return NULL;
    *lg = q.n;
    return q.d;
}

typedef struct { CvRes *r; long n, cap; } CvListe;

static int garder_res(void *c, const CvRes *r)
{
    CvListe *l = (CvListe *)c;
    if (icone_perso(r)) return 0;                         /* l'ancienne icône s'en va */
    if (l->n >= l->cap) return 1;
    l->r[l->n++] = *r;
    return 0;
}

static int notre_icns(void *c, const CvRes *r)
{
    CvListe *l = (CvListe *)c;
    if (!memcmp(r->type, "icns", 4) && r->id == CV_ICONE_ID && l->n < l->cap) l->r[l->n++] = *r;
    return 0;
}

size_t cv_fourche_fusion(const unsigned char *a, size_t na, const unsigned char *ic, size_t ni, unsigned char **out)
{
    long total = 0, i, j, nt = 0;
    CvListe l;
    CvRes nous;
    CvListe ln;
    unsigned char *o;
    unsigned long data = 0, noms = 0, carte, ofs, tl, refs, nm;
    *out = NULL;
    if (parcourir_fourche(a, na, compter_res, &total)) return 0;          /* incohérente : rien */
    ln.r = &nous; ln.n = 0; ln.cap = 1;
    if (parcourir_fourche(ic, ni, notre_icns, &ln) || ln.n != 1) return 0;
    l.cap = total + 1; l.n = 0;
    l.r = (CvRes *)cv_mem_malloc((size_t)l.cap * sizeof(CvRes));
    if (!l.r) return 0;
    parcourir_fourche(a, na, garder_res, &l);
    l.r[l.n++] = nous;
    /* types dans l'ordre de leur première apparition ; ressources groupées par type */
    for (i = 0; i < l.n; i++) {
        for (j = 0; j < i && memcmp(l.r[j].type, l.r[i].type, 4); j++) ;
        if (j == i) nt++;
        data += 4 + l.r[i].n;
        if (l.r[i].nom) noms += 1 + l.r[i].nom[0];
    }
    carte = 256 + data;
    tl = 28;                                              /* liste des types : à 28 dans la carte */
    refs = tl + 2 + (unsigned long)nt * 8;
    nm = refs + (unsigned long)l.n * 12;
    if (data > 0xFFFFFFUL || refs + (unsigned long)l.n * 12 - tl > 0xFFFF || noms > 0xFFFF || nm + noms > 0xFFFF) {
        cv_mem_free(l.r); return 0;                       /* hors des limites du format */
    }
    o = (unsigned char *)cv_mem_malloc((size_t)(carte + nm + noms));
    if (!o) { cv_mem_free(l.r); return 0; }
    memset(o, 0, 256);
    if (na >= 256 && lire_mot(a) >= 256) memcpy(o + 16, a + 16, 240);   /* zone libre de l'en-tête : gardée */
    mot(o, 256); mot(o + 4, carte); mot(o + 8, data); mot(o + 12, nm + noms);
    memcpy(o + carte, o, 16);
    memset(o + carte + 16, 0, 12);
    o[carte + 24] = 0; o[carte + 25] = (unsigned char)tl;
    o[carte + 26] = (unsigned char)(nm >> 8); o[carte + 27] = (unsigned char)nm;
    o[carte + tl] = (unsigned char)((nt - 1) >> 8); o[carte + tl + 1] = (unsigned char)(nt - 1);
    {
        unsigned long d = 0, nn = 0, r = refs;
        long t = 0;
        for (i = 0; i < l.n; i++) {                       /* un type à la fois, dans l'ordre */
            long nr = 0;
            unsigned char *te;
            for (j = 0; j < i && memcmp(l.r[j].type, l.r[i].type, 4); j++) ;
            if (j < i) continue;                          /* type déjà écrit */
            te = o + carte + tl + 2 + t * 8;
            memcpy(te, l.r[i].type, 4);
            te[6] = (unsigned char)((r - tl) >> 8); te[7] = (unsigned char)(r - tl);
            for (j = i; j < l.n; j++) {
                unsigned char *re;
                if (memcmp(l.r[j].type, l.r[i].type, 4)) continue;
                re = o + carte + r;
                re[0] = (unsigned char)((unsigned)l.r[j].id >> 8); re[1] = (unsigned char)l.r[j].id;
                if (l.r[j].nom) {
                    re[2] = (unsigned char)(nn >> 8); re[3] = (unsigned char)nn;
                    memcpy(o + carte + nm + nn, l.r[j].nom, (size_t)l.r[j].nom[0] + 1);
                    nn += 1 + l.r[j].nom[0];
                } else re[2] = re[3] = 0xFF;
                re[4] = (unsigned char)l.r[j].attr;
                re[5] = (unsigned char)(d >> 16); re[6] = (unsigned char)(d >> 8); re[7] = (unsigned char)d;
                memset(re + 8, 0, 4);
                mot(o + 256 + d, l.r[j].n);
                memcpy(o + 256 + d + 4, l.r[j].data, (size_t)l.r[j].n);
                d += 4 + l.r[j].n;
                r += 12;
                nr++;
            }
            te[4] = (unsigned char)((nr - 1) >> 8); te[5] = (unsigned char)(nr - 1);
            t++;
        }
        ofs = carte + nm + noms;
    }
    cv_mem_free(l.r);
    if (!cv_icone_presente(o, (size_t)ofs)) { cv_mem_free(o); return 0; }   /* relue avant d'être rendue */
    *out = o;
    return (size_t)ofs;
}
