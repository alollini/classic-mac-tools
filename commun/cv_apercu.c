/* cv_apercu.c - aperçus des EPS : PICT et TIFF lus sans la Toolbox (voir
 * cv_apercu.h). Lecture prudente : chaque octet lu est vérifié contre la
 * fin des données ; une forme inconnue fait un refus, jamais une supposition. */
#include <string.h>
#include "cv_apercu.h"

/* --- Lecteur gros-boutiste borné --------------------------------------- */

typedef struct { const unsigned char *p; size_t n, i; int mauvais; } Lect;

static unsigned l8(Lect *r)
{
    if (r->i >= r->n) { r->mauvais = 1; return 0; }
    return r->p[r->i++];
}
static unsigned l16(Lect *r) { unsigned a = l8(r); return (a << 8) | l8(r); }
static unsigned long l32(Lect *r) { unsigned long a = l16(r); return (a << 16) | l16(r); }
static int s16(Lect *r) { unsigned v = l16(r); return v >= 0x8000 ? (int)v - 0x10000 : (int)v; }
static void sauter(Lect *r, unsigned long k)
{
    if (k > r->n - r->i) { r->mauvais = 1; r->i = r->n; } else r->i += (size_t)k;
}

typedef struct { int t, l, b, r; } Rect4;

/* Composante de 16 bits -> 8 bits, arrondie (65535 -> 255, 32896 -> 128) */
static unsigned char c16(unsigned long v) { return (unsigned char)((v + 128) / 257); }
static void lire_rect(Lect *r, Rect4 *q) { q->t = s16(r); q->l = s16(r); q->b = s16(r); q->r = s16(r); }

/* PackBits : n >= 0, n+1 octets tels quels ; n < 0 (sauf -128), l'octet
 * suivant 1-n fois. mot : par mots de 2 octets (pixels de 16 bits). Le reste
 * de la sortie, s'il manque des données, est laissé à zéro. 0 si les données
 * débordent. */
static int depacker(const unsigned char *s, size_t ns, unsigned char *d, size_t nd, int mot)
{
    size_t i = 0, o = 0, u = mot ? 2 : 1;
    memset(d, 0, nd);
    while (i < ns && o < nd) {
        int c = (signed char)s[i++];
        if (c >= 0) {
            size_t k = (size_t)(c + 1) * u;
            if (k > ns - i) return 0;
            if (k > nd - o) k = nd - o;
            memcpy(d + o, s + i, k); o += k; i += (size_t)(c + 1) * u;
        } else if (c != -128) {
            size_t k = (size_t)(1 - c), j;
            if (u > ns - i) return 0;
            for (j = 0; j < k && o + u <= nd; j++) { memcpy(d + o, s + i, u); o += u; }
            i += u;
        }
    }
    return 1;
}

/* --- PICT --------------------------------------------------------------- */

typedef struct { int w, h; unsigned char *px; Rect4 dst; } Bande;
typedef struct {
    Rect4 cadre;                  /* picFrame */
    Bande prem;                   /* une seule bande : elle est l'image */
    int nb;
    unsigned char *toile;         /* plusieurs : recollées sur une toile */
    int tw, th;
    double ech;                   /* pixels de toile par unité du cadre */
} Compo;

static void coller(Compo *c, const Bande *b)
{
    long cx0 = (long)((b->dst.l - c->cadre.l) * c->ech), cy0 = (long)((b->dst.t - c->cadre.t) * c->ech);
    long cx1 = (long)((b->dst.r - c->cadre.l) * c->ech), cy1 = (long)((b->dst.b - c->cadre.t) * c->ech), x, y;
    if (cx1 <= cx0 || cy1 <= cy0) return;
    for (y = cy0 < 0 ? 0 : cy0; y < cy1 && y < c->th; y++) {
        long sy = (y - cy0) * b->h / (cy1 - cy0);
        for (x = cx0 < 0 ? 0 : cx0; x < cx1 && x < c->tw; x++) {
            long sx = (x - cx0) * b->w / (cx1 - cx0);
            memcpy(c->toile + ((size_t)y * c->tw + x) * 3, b->px + ((size_t)sy * b->w + sx) * 3, 3);
        }
    }
}

static int ajouter(Compo *c, Bande *b)
{
    if (c->nb == 0) { c->prem = *b; c->nb = 1; return 0; }
    if (c->nb == 1) {                             /* deuxième bande : la toile, au pas de la première */
        int dw = c->prem.dst.r - c->prem.dst.l, fw = c->cadre.r - c->cadre.l, fh = c->cadre.b - c->cadre.t;
        double tw, th;
        c->ech = dw > 0 ? (double)c->prem.w / dw : 1.0;
        tw = fw * c->ech; th = fh * c->ech;
        if (tw < 1 || th < 1 || tw > CV_APERCU_MAX || th > CV_APERCU_MAX) return CV_ERREUR;
        c->tw = (int)tw; c->th = (int)th;
        c->toile = (unsigned char *)cv_mem_malloc((size_t)c->tw * c->th * 3);
        if (!c->toile) return CV_MEMOIRE;
        memset(c->toile, 255, (size_t)c->tw * c->th * 3);
        coller(c, &c->prem);
        cv_mem_free(c->prem.px); c->prem.px = NULL;
    }
    coller(c, b);
    cv_mem_free(b->px); b->px = NULL;
    c->nb++;
    return 0;
}

/* Région des données d'une bande (srcRect dans bounds) -> Bande RVB. tout :
 * pixels RVB des bounds entiers (bw x bh). */
static int recadrer(const unsigned char *tout, int bw, int bh, const Rect4 *bounds, const Rect4 *src,
                    const Rect4 *dst, Bande *b)
{
    int x0 = src->l - bounds->l, y0 = src->t - bounds->t, x1 = src->r - bounds->l, y1 = src->b - bounds->t, y;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > bw) x1 = bw;
    if (y1 > bh) y1 = bh;
    if (x1 <= x0 || y1 <= y0) return CV_ERREUR;
    b->w = x1 - x0; b->h = y1 - y0; b->dst = *dst;
    b->px = (unsigned char *)cv_mem_malloc((size_t)b->w * b->h * 3);
    if (!b->px) return CV_MEMOIRE;
    for (y = 0; y < b->h; y++)
        memcpy(b->px + (size_t)y * b->w * 3, tout + (((size_t)(y0 + y) * bw) + x0) * 3, (size_t)b->w * 3);
    return 0;
}

/* Une rangée de données : brute (rowBytes < 8, ou jamais compactée) ou
 * PackBits précédée de sa longueur (octet si rowBytes <= 250, mot sinon). */
static int rangee(Lect *r, int compacte, unsigned rb, unsigned char *ligne, size_t nl, int mot)
{
    if (!compacte || rb < 8) {
        if (nl > r->n - r->i) return 0;
        memcpy(ligne, r->p + r->i, nl); r->i += nl;
        return 1;
    } else {
        unsigned long k = rb > 250 ? l16(r) : l8(r);
        if (r->mauvais || k > r->n - r->i) return 0;
        if (!depacker(r->p + r->i, (size_t)k, ligne, nl, mot)) return 0;
        r->i += (size_t)k;
        return 1;
    }
}

/* BitsRect, BitsRgn, PackBitsRect, PackBitsRgn : pixels indexés (table de
 * couleurs) ou carte de bits (1 : noir). */
static int bande_indexee(Lect *r, int compacte, int rgn, Bande *b)
{
    unsigned rb = l16(r), bits = 1, k;
    int pixmap = (rb & 0x8000) != 0, bw, bh, x, y, e;
    unsigned char pal[256][3], *ligne, *tout;
    Rect4 bounds, src, dst;
    rb &= 0x3FFF;
    lire_rect(r, &bounds);
    memset(pal, 0, sizeof pal);
    pal[0][0] = pal[0][1] = pal[0][2] = 255;      /* carte de bits : 0 blanc, 1 noir */
    if (pixmap) {
        unsigned long seed;
        unsigned flags, nc;
        l16(r); l16(r); l32(r); l32(r); l32(r); l16(r);   /* version, packType, packSize, hRes, vRes, pixelType */
        bits = l16(r); l16(r); l16(r); l32(r); l32(r); l32(r);   /* pixelSize, cmpCount, cmpSize, planeBytes, table, réservé */
        seed = l32(r); (void)seed;
        flags = l16(r); nc = l16(r) + 1;
        if (nc > 256) return CV_ERREUR;
        for (k = 0; k < nc; k++) {
            unsigned v = l16(r), rr = l16(r), gg = l16(r), bb = l16(r), idx = (flags & 0x8000) ? k : v;
            if (idx < 256) { pal[idx][0] = c16(rr); pal[idx][1] = c16(gg); pal[idx][2] = c16(bb); }
        }
        if (bits != 1 && bits != 2 && bits != 4 && bits != 8) return CV_ERREUR;
    }
    lire_rect(r, &src); lire_rect(r, &dst); l16(r);   /* mode */
    if (rgn) { unsigned t = l16(r); if (t < 2) return CV_ERREUR; sauter(r, t - 2); }
    if (r->mauvais) return CV_ERREUR;
    bw = bounds.r - bounds.l; bh = bounds.b - bounds.t;
    if (bw < 1 || bh < 1 || bw > CV_APERCU_MAX || bh > CV_APERCU_MAX || rb < ((unsigned)bw * bits + 7) / 8) return CV_ERREUR;
    ligne = (unsigned char *)cv_mem_malloc(rb);
    tout = (unsigned char *)cv_mem_malloc((size_t)bw * bh * 3);
    if (!ligne || !tout) { cv_mem_free(ligne); cv_mem_free(tout); return CV_MEMOIRE; }
    for (y = 0; y < bh; y++) {
        unsigned char *o = tout + (size_t)y * bw * 3;
        if (!rangee(r, compacte, rb, ligne, rb, 0)) { cv_mem_free(ligne); cv_mem_free(tout); return CV_ERREUR; }
        for (x = 0; x < bw; x++) {
            unsigned bit = (unsigned)x * bits, v = (ligne[bit >> 3] >> (8 - bits - (bit & 7))) & ((1u << bits) - 1);
            if (!pixmap) v = v ? 1 : 0;
            o[x * 3] = pal[v][0]; o[x * 3 + 1] = pal[v][1]; o[x * 3 + 2] = pal[v][2];
        }
    }
    cv_mem_free(ligne);
    e = recadrer(tout, bw, bh, &bounds, &src, &dst, b);
    cv_mem_free(tout);
    return e;
}

/* DirectBitsRect, DirectBitsRgn : 16 ou 32 bits par pixel. */
static int bande_directe(Lect *r, int rgn, Bande *b)
{
    unsigned rb, pack, bits, ncomp;
    int bw, bh, x, y, e;
    size_t nl;
    unsigned char *ligne, *tout;
    Rect4 bounds, src, dst;
    l32(r);                                       /* baseAddr */
    rb = l16(r) & 0x3FFF;
    lire_rect(r, &bounds);
    l16(r); pack = l16(r); l32(r); l32(r); l32(r); l16(r);
    bits = l16(r); ncomp = l16(r); l16(r); l32(r); l32(r); l32(r);
    lire_rect(r, &src); lire_rect(r, &dst); l16(r);
    if (rgn) { unsigned t = l16(r); if (t < 2) return CV_ERREUR; sauter(r, t - 2); }
    if (r->mauvais) return CV_ERREUR;
    bw = bounds.r - bounds.l; bh = bounds.b - bounds.t;
    if (bw < 1 || bh < 1 || bw > CV_APERCU_MAX || bh > CV_APERCU_MAX) return CV_ERREUR;
    if (bits == 32) {
        if (pack == 0) pack = 4;                  /* par défaut : composantes compactées à part */
        if (ncomp != 3 && ncomp != 4) ncomp = 3;
        nl = pack == 4 && rb >= 8 ? (size_t)bw * ncomp : pack == 2 ? (size_t)bw * 3 : rb;
        if (rb < (unsigned)bw * 4 && pack != 2) return CV_ERREUR;
    } else if (bits == 16) {
        if (pack == 0) pack = 3;
        nl = rb;
        if (rb < (unsigned)bw * 2) return CV_ERREUR;
    } else return CV_ERREUR;
    ligne = (unsigned char *)cv_mem_malloc(nl);
    tout = (unsigned char *)cv_mem_malloc((size_t)bw * bh * 3);
    if (!ligne || !tout) { cv_mem_free(ligne); cv_mem_free(tout); return CV_MEMOIRE; }
    for (y = 0; y < bh; y++) {
        unsigned char *o = tout + (size_t)y * bw * 3;
        int ok = bits == 32 ? rangee(r, pack == 4 || pack == 3, rb, ligne, nl, 0)
                            : rangee(r, pack == 3, rb, ligne, nl, 1);
        if (!ok) { cv_mem_free(ligne); cv_mem_free(tout); return CV_ERREUR; }
        for (x = 0; x < bw; x++) {
            if (bits == 16) {
                unsigned v = ((unsigned)ligne[x * 2] << 8) | ligne[x * 2 + 1], c5;
                c5 = (v >> 10) & 31; o[x * 3] = (unsigned char)((c5 << 3) | (c5 >> 2));
                c5 = (v >> 5) & 31;  o[x * 3 + 1] = (unsigned char)((c5 << 3) | (c5 >> 2));
                c5 = v & 31;         o[x * 3 + 2] = (unsigned char)((c5 << 3) | (c5 >> 2));
            } else if (pack == 4 && rb >= 8) {    /* plans : (A) R V B */
                size_t d = ncomp == 4 ? (size_t)bw : 0;
                o[x * 3] = ligne[d + x]; o[x * 3 + 1] = ligne[d + bw + x]; o[x * 3 + 2] = ligne[d + 2 * (size_t)bw + x];
            } else if (pack == 2) {
                memcpy(o + x * 3, ligne + x * 3, 3);
            } else memcpy(o + x * 3, ligne + x * 4 + 1, 3);   /* x R V B */
        }
    }
    cv_mem_free(ligne);
    e = recadrer(tout, bw, bh, &bounds, &src, &dst, b);
    cv_mem_free(tout);
    return e;
}

/* CompressedQuickTime : image JPEG (Photoshop, aperçu « Macintosh (JPEG) »). */
static int bande_quicktime(Lect *r, Bande *b, int *ignoree)
{
    unsigned long lg = l32(r), m[9], matte, masque, id, type, taille, k;
    size_t debut = r->i, img;
    Lect q;
    Rect4 src;
    cv_image j;
    int e;
    *ignoree = 0;
    if (r->mauvais || lg > r->n - r->i) return CV_ERREUR;
    q.p = r->p + debut; q.n = (size_t)lg; q.i = 0; q.mauvais = 0;
    l16(&q);                                      /* version */
    for (k = 0; k < 9; k++) m[k] = l32(&q);
    matte = l32(&q); sauter(&q, 8); l16(&q);      /* matteSize, matteRect, mode */
    lire_rect(&q, &src); l32(&q); masque = l32(&q);   /* srcRect, accuracy, maskSize */
    sauter(&q, matte); sauter(&q, masque);
    img = q.i; id = l32(&q); type = l32(&q);
    sauter(&q, 36); taille = l32(&q);             /* jusqu'à dataSize (44 octets après idSize) */
    r->i = debut + (size_t)lg;
    if (q.mauvais || id < 48 || id > q.n - img) return CV_ERREUR;
    if (type != 0x6A706567UL) { *ignoree = 1; return 0; }   /* autre codec que 'jpeg' : laissé */
    img += (size_t)id;
    if (!taille || taille > q.n - img) taille = (unsigned long)(q.n - img);
    if ((e = cv_decode(q.p + img, (size_t)taille, CV_JPEG, &j)) != 0) return e;
    if (j.w > CV_APERCU_MAX || j.h > CV_APERCU_MAX) { cv_free(&j); return CV_ERREUR; }
    b->w = j.w; b->h = j.h; b->px = j.px; j.px = NULL;
    cv_free(&j);
    {   /* place : matrice (Fixed 16.16) appliquée au srcRect */
        long a = (long)m[0], d = (long)m[4], tx = (long)m[6], ty = (long)m[7];
        double sx = a ? a / 65536.0 : 1.0, sy = d ? d / 65536.0 : 1.0;
        int sw = src.r - src.l > 0 ? src.r - src.l : b->w, sh = src.b - src.t > 0 ? src.b - src.t : b->h;
        b->dst.l = (int)(tx / 65536); b->dst.t = (int)(ty / 65536);
        b->dst.r = b->dst.l + (int)(sw * sx + 0.5); b->dst.b = b->dst.t + (int)(sh * sy + 0.5);
    }
    return 0;
}

/* Taille des données d'un code sans image : -1 longueur en mot, -2 en long
 * mot, -3 refusé (motifs en couleurs, textes : pas dans un aperçu bitmap). */
static long taille_code(unsigned op, int v2)
{
    if (op >= 0x8100) return -2;
    if (op >= 0x8000) return 0;
    if (op >= 0x0100) return (long)(op >> 8) * 2;
    if (op >= 0xD0) return -2;
    if (op >= 0xB0) return 0;
    if (op >= 0xA2) return -1;
    if (op >= 0x9C && op <= 0x9F) return -1;
    if (op >= 0x92 && op <= 0x97) return -1;
    if (op >= 0x88 && op <= 0x8F) return 0;
    if (op >= 0x80) return -1;                    /* régions */
    if (op >= 0x78) return 0;
    if (op >= 0x70) return -1;                    /* polygones */
    if (op >= 0x68) return 4;
    if (op >= 0x60) return 12;
    if ((op >= 0x58 && op < 0x60) || (op >= 0x48 && op < 0x50) || (op >= 0x38 && op < 0x40)) return 0;
    if (op >= 0x30) return 8;
    switch (op) {
    case 0x00: case 0x17: case 0x18: case 0x19: case 0x1C: case 0x1E: return 0;
    case 0x02: case 0x09: case 0x0A: case 0x10: case 0x20: return 8;
    case 0x03: case 0x05: case 0x08: case 0x0D: case 0x15: case 0x16: case 0x23: return 2;
    case 0x04: return 1;
    case 0x06: case 0x07: case 0x0B: case 0x0C: case 0x0E: case 0x0F: case 0x21: return 4;
    case 0x11: return v2 ? 2 : 1;
    case 0x1A: case 0x1B: case 0x1D: case 0x1F: case 0x22: return 6;
    case 0x24: case 0x25: case 0x26: case 0x27: case 0x2C: case 0x2D: case 0x2E: case 0x2F: return -1;
    }
    return -3;
}

int cv_pict_decode(const unsigned char *p, size_t n, cv_image *img)
{
    Lect r;
    Compo c;
    int v2, e = 0, fin = 0, apres_qt = 0;         /* QuickTime dessine le JPEG et saute l'image de secours qui suit */
    memset(img, 0, sizeof *img);
    memset(&c, 0, sizeof c);
    r.p = p; r.n = n; r.i = 2; r.mauvais = 0;     /* picSize : ignoré (faux au-delà de 32 Ko) */
    lire_rect(&r, &c.cadre);
    if (n < 12) return CV_ERREUR;
    if (p[10] == 0x11 && p[11] == 0x01) { v2 = 0; r.i = 12; }
    else if (n >= 14 && p[10] == 0x00 && p[11] == 0x11 && p[12] == 0x02 && p[13] == 0xFF) { v2 = 1; r.i = 14; }
    else return CV_ERREUR;
    while (!e && !fin && !r.mauvais) {
        unsigned op;
        Bande b;
        if (v2 && (r.i & 1)) r.i++;               /* version 2 : codes alignés sur un mot */
        if (r.i >= r.n) break;
        op = v2 ? l16(&r) : l8(&r);
        memset(&b, 0, sizeof b);
        switch (op) {
        case 0x00FF: fin = 1; break;
        case 0x0C00: sauter(&r, 24); break;
        case 0x0001: { unsigned t = l16(&r); if (t < 2) e = CV_ERREUR; else sauter(&r, t - 2); break; }
        case 0x00A0: sauter(&r, 2); break;
        case 0x00A1: l16(&r); sauter(&r, l16(&r)); break;
        case 0x0090: case 0x0091: case 0x0098: case 0x0099:
            if ((e = bande_indexee(&r, op >= 0x0098, op & 1, &b)) == 0) {
                if (apres_qt) { cv_mem_free(b.px); b.px = NULL; apres_qt = 0; } else e = ajouter(&c, &b);
            }
            break;
        case 0x009A: case 0x009B:
            if ((e = bande_directe(&r, op & 1, &b)) == 0) {
                if (apres_qt) { cv_mem_free(b.px); b.px = NULL; apres_qt = 0; } else e = ajouter(&c, &b);
            }
            break;
        case 0x8200: {
            int ignoree;
            if ((e = bande_quicktime(&r, &b, &ignoree)) == 0 && !ignoree) { e = ajouter(&c, &b); apres_qt = 1; }
            break;
        }
        default: {
            long t = taille_code(op, v2);
            if (t == -3) e = CV_ERREUR;
            else if (t == -1) { unsigned k = l16(&r); if (op >= 0x70 && op < 0x88) { if (k < 2) e = CV_ERREUR; else sauter(&r, k - 2); } else sauter(&r, k); }
            else if (t == -2) sauter(&r, l32(&r));
            else sauter(&r, (unsigned long)t);
        }
        }
        if (e) cv_mem_free(b.px);
    }
    if (!e && r.mauvais && !c.nb) e = CV_ERREUR;  /* coupée avant toute image */
    if (!e && !c.nb) e = CV_ERREUR;               /* pas d'image (dessin vectoriel seul) */
    if (e) { cv_mem_free(c.prem.px); cv_mem_free(c.toile); return e; }
    if (c.nb == 1) { img->w = c.prem.w; img->h = c.prem.h; img->px = c.prem.px; }
    else { img->w = c.tw; img->h = c.th; img->px = c.toile; }
    img->comp = 3;
    return 0;
}

/* --- TIFF --------------------------------------------------------------- */

typedef struct { const unsigned char *t; size_t n; int mm, mauvais; } Tif;

static unsigned long tval(Tif *f, size_t off, int taille)
{
    unsigned long v = 0;
    int k;
    if (off > f->n || (size_t)taille > f->n - off) { f->mauvais = 1; return 0; }
    for (k = 0; k < taille; k++) v = f->mm ? (v << 8) | f->t[off + k] : v | ((unsigned long)f->t[off + k] << (8 * k));
    return v;
}

/* k-ième valeur d'une entrée de répertoire (SHORT ou LONG ; BYTE accepté) */
static unsigned long entree(Tif *f, size_t e, unsigned long k)
{
    unsigned type = (unsigned)tval(f, e + 2, 2);
    unsigned long nb = tval(f, e + 4, 4);
    int t = type == 3 ? 2 : type == 4 ? 4 : type == 1 ? 1 : 0;
    size_t base;
    if (!t || k >= nb) { f->mauvais = 1; return 0; }
    base = nb * (unsigned long)t <= 4 ? e + 8 : (size_t)tval(f, e + 8, 4);
    return tval(f, base + (size_t)k * t, t);
}

/* LZW des TIFF : codes de 9 à 12 bits, poids fort d'abord, 256 effacement,
 * 257 fin, largeur augmentée un code plus tôt. Renvoie les octets produits. */
static size_t lzw(const unsigned char *in, size_t n, unsigned char *out, size_t cap)
{
    static unsigned short pre[4096];
    static unsigned char suf[4096], pile[4096];
    size_t o = 0, pos = 0;
    int bits = 9, suivant = 258, ancien = -1;
    unsigned char premier = 0;
    while (o < cap) {
        int code, k, c;
        if (pos + (size_t)bits > n * 8) break;
        for (code = 0, k = 0; k < bits; k++, pos++) code = (code << 1) | ((in[pos >> 3] >> (7 - (pos & 7))) & 1);
        if (code == 257) break;
        if (code == 256) { bits = 9; suivant = 258; ancien = -1; continue; }
        if (ancien < 0) {
            if (code > 255) break;
            out[o++] = premier = (unsigned char)code; ancien = code;
            continue;
        }
        if (code > suivant) break;
        k = 0; c = code;
        if (code == suivant) { pile[k++] = premier; c = ancien; }   /* chaîne de l'ancien + son premier octet */
        while (c > 255 && k < 4095) { pile[k++] = suf[c]; c = pre[c]; }
        pile[k++] = (unsigned char)c;
        premier = (unsigned char)c;
        while (k && o < cap) out[o++] = pile[--k];
        if (suivant < 4096) { pre[suivant] = (unsigned short)ancien; suf[suivant] = premier; suivant++; }
        if (suivant + 1 >= (1 << bits) && bits < 12) bits++;
        ancien = code;
    }
    return o;
}

static unsigned char inverse_bits(unsigned char v)
{
    v = (unsigned char)(((v & 0xF0) >> 4) | ((v & 0x0F) << 4));
    v = (unsigned char)(((v & 0xCC) >> 2) | ((v & 0x33) << 2));
    return (unsigned char)(((v & 0xAA) >> 1) | ((v & 0x55) << 1));
}

int cv_tiff_decode(const unsigned char *t, size_t n, cv_image *img)
{
    Tif f;
    size_t ifd, e, rb, zone_n;
    unsigned long w = 0, h = 0, bps = 1, spp = 1, comp = 1, photo = 1, planaire = 1, pred = 1, rps = 0, ordre = 1;
    unsigned long n_bandes = 0, k, y;
    size_t e_off = 0, e_lg = 0, e_cmap = 0;
    unsigned nb, i;
    unsigned char *zone, *src = NULL;
    memset(img, 0, sizeof *img);
    if (n < 8) return CV_ERREUR;
    if (t[0] == 'M' && t[1] == 'M') f.mm = 1; else if (t[0] == 'I' && t[1] == 'I') f.mm = 0; else return CV_ERREUR;
    f.t = t; f.n = n; f.mauvais = 0;
    if (tval(&f, 2, 2) != 42) return CV_ERREUR;
    ifd = (size_t)tval(&f, 4, 4);
    nb = (unsigned)tval(&f, ifd, 2);
    if (f.mauvais || nb > 1000) return CV_ERREUR;
    for (i = 0; i < nb; i++) {
        unsigned tag;
        e = ifd + 2 + (size_t)i * 12;
        tag = (unsigned)tval(&f, e, 2);
        switch (tag) {
        case 256: w = entree(&f, e, 0); break;
        case 257: h = entree(&f, e, 0); break;
        case 258: bps = entree(&f, e, 0); break;
        case 259: comp = entree(&f, e, 0); break;
        case 262: photo = entree(&f, e, 0); break;
        case 266: ordre = entree(&f, e, 0); break;
        case 273: e_off = e; n_bandes = tval(&f, e + 4, 4); break;
        case 277: spp = entree(&f, e, 0); break;
        case 278: rps = entree(&f, e, 0); break;
        case 279: e_lg = e; break;
        case 284: planaire = entree(&f, e, 0); break;
        case 317: pred = entree(&f, e, 0); break;
        case 320: e_cmap = e; break;
        }
    }
    if (f.mauvais || !w || !h || w > CV_APERCU_MAX || h > CV_APERCU_MAX || !e_off || !e_lg || !n_bandes || n_bandes > 100000) return CV_ERREUR;
    if (planaire != 1 || (comp != 1 && comp != 5 && comp != 32773) || (pred != 1 && pred != 2)) return CV_ERREUR;
    if (photo == 2) { if (bps != 8 || spp < 3) return CV_ERREUR; }
    else if (photo <= 1 || photo == 3) { if (spp < 1 || (bps != 1 && bps != 2 && bps != 4 && bps != 8) || (photo == 3 && !e_cmap)) return CV_ERREUR; }
    else return CV_ERREUR;
    if (pred == 2 && bps != 8) return CV_ERREUR;
    if (!rps || rps > h) rps = h;
    rb = ((size_t)w * spp * bps + 7) / 8;
    zone_n = rb * rps;
    zone = (unsigned char *)cv_mem_malloc(zone_n);
    img->px = (unsigned char *)cv_mem_malloc((size_t)w * h * 3);
    if (!zone || !img->px) { cv_mem_free(zone); cv_mem_free(img->px); img->px = NULL; return CV_MEMOIRE; }
    for (k = 0, y = 0; k < n_bandes && y < h; k++) {
        unsigned long off = entree(&f, e_off, k), lg = entree(&f, e_lg, k), lignes = h - y < rps ? h - y : rps, l;
        size_t attendu = rb * lignes;
        if (f.mauvais || off > n || lg > n - off) break;
        memset(zone, 0, attendu);
        if (ordre == 2) {                         /* bits dans l'autre sens : retournés avant tout */
            unsigned long j;
            src = (unsigned char *)cv_mem_malloc(lg ? lg : 1);
            if (!src) break;
            for (j = 0; j < lg; j++) src[j] = inverse_bits(t[off + j]);
        }
        {
            const unsigned char *s = src ? src : t + off;
            if (comp == 1) memcpy(zone, s, lg < attendu ? lg : attendu);
            else if (comp == 32773) { if (!depacker(s, lg, zone, attendu, 0)) { cv_mem_free(src); src = NULL; break; } }
            else lzw(s, lg, zone, attendu);
        }
        cv_mem_free(src); src = NULL;
        for (l = 0; l < lignes; l++, y++) {
            unsigned char *z = zone + l * rb, *o = img->px + (size_t)y * w * 3;
            unsigned long x;
            if (pred == 2) for (x = spp; x < w * spp; x++) z[x] = (unsigned char)(z[x] + z[x - spp]);
            for (x = 0; x < w; x++) {
                if (photo == 2) { o[x * 3] = z[x * spp]; o[x * 3 + 1] = z[x * spp + 1]; o[x * 3 + 2] = z[x * spp + 2]; }
                else {
                    unsigned long bit = x * spp * bps;
                    unsigned v = (z[bit >> 3] >> (8 - bps - (bit & 7))) & ((1u << bps) - 1);
                    if (photo == 3) {
                        unsigned long nc = 1UL << bps;
                        o[x * 3] = c16(entree(&f, e_cmap, v));
                        o[x * 3 + 1] = c16(entree(&f, e_cmap, nc + v));
                        o[x * 3 + 2] = c16(entree(&f, e_cmap, 2 * nc + v));
                    } else {
                        unsigned g = v * 255 / ((1u << bps) - 1);
                        if (photo == 0) g = 255 - g;
                        o[x * 3] = o[x * 3 + 1] = o[x * 3 + 2] = (unsigned char)g;
                    }
                }
            }
        }
    }
    cv_mem_free(zone);
    if (y < h || f.mauvais) { cv_mem_free(img->px); memset(img, 0, sizeof *img); return CV_ERREUR; }
    img->w = (int)w; img->h = (int)h; img->comp = 3;
    return 0;
}

/* --- EPS DOS : en-tête binaire ---------------------------------------- */

int cv_eps_tiff(const unsigned char *h, size_t n, unsigned long *off, unsigned long *len)
{
    if (n < 30 || h[0] != 0xC5 || h[1] != 0xD0 || h[2] != 0xD3 || h[3] != 0xC6) return 0;
    *off = (unsigned long)h[20] | ((unsigned long)h[21] << 8) | ((unsigned long)h[22] << 16) | ((unsigned long)h[23] << 24);
    *len = (unsigned long)h[24] | ((unsigned long)h[25] << 8) | ((unsigned long)h[26] << 16) | ((unsigned long)h[27] << 24);
    return *off >= 30 && *len >= 8;
}
