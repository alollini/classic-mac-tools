/* nav_x509.c - voir nav_x509.h */
#include <stdlib.h>
#include <string.h>
#include "nav_x509.h"

void nav_x509_vider(NavX509 *x)
{
    int k;
    if (x->ouvert) x->nb++;                                    /* un certificat commencé, jamais fini */
    for (k = 0; k < x->nb; k++) free(x->c[k]);
    x->nb = x->ouvert = x->defaut = 0;
}

/* Un élément DER en p : contenu en *c, longueur *n ; renvoie ce qui suit, ou NULL */
static const unsigned char *der(const unsigned char *p, const unsigned char *f, const unsigned char **c, size_t *n)
{
    size_t l; int k;
    if (f - p < 2) return NULL;
    l = p[1]; p += 2;
    if (l > 0x80) {
        k = (int)(l & 0x7F); l = 0;
        if (k > 3 || f - p < k) return NULL;
        while (k--) l = l << 8 | *p++;
    } else if (l == 0x80) return NULL;
    if ((size_t)(f - p) < l) return NULL;
    *c = p; *n = l;
    return p + l;
}

/* Émetteur et sujet d'un certificat : leurs octets, comparés tels quels */
static int noms(const unsigned char *p, size_t n, const unsigned char **em, size_t *en, const unsigned char **su, size_t *sn)
{
    const unsigned char *c, *f, *q; size_t l;
    if (!der(p, p + n, &c, &l)) return -1;                     /* Certificate */
    p = c; f = c + l;
    if (!der(p, f, &c, &l)) return -1;                         /* TBSCertificate */
    p = c; f = c + l;
    if (p < f && *p == 0xA0) { p = der(p, f, &c, &l); if (!p) return -1; }      /* version */
    if (!(p = der(p, f, &c, &l)) || !(p = der(p, f, &c, &l))) return -1;        /* numéro, algorithme */
    q = p;
    if (!(p = der(p, f, &c, &l))) return -1;                   /* émetteur */
    *em = q; *en = (size_t)(p - q);
    if (!(p = der(p, f, &c, &l))) return -1;                   /* validité */
    q = p;
    if (!(p = der(p, f, &c, &l))) return -1;                   /* sujet */
    *su = q; *sn = (size_t)(p - q);
    return 0;
}

static void debut_chaine(const br_x509_class **ctx, const char *nom)
{
    NavX509 *x = (NavX509 *)(void *)ctx;
    nav_x509_vider(x);
    x->avec_nom = nom && strlen(nom) < sizeof x->nom;
    if (x->avec_nom) strcpy(x->nom, nom);
}
static void debut_cert(const br_x509_class **ctx, uint32_t n)
{
    NavX509 *x = (NavX509 *)(void *)ctx;
    if (x->defaut || x->ouvert) return;
    if (x->nb == NAV_X509_MAX || n > 40000 || !(x->c[x->nb] = (unsigned char *)malloc(n ? n : 1))) { x->defaut = 1; return; }
    x->n[x->nb] = n; x->recu = 0; x->ouvert = 1;
}
static void morceau(const br_x509_class **ctx, const unsigned char *b, size_t n)
{
    NavX509 *x = (NavX509 *)(void *)ctx;
    if (x->defaut || !x->ouvert || n > x->n[x->nb] - x->recu) { x->defaut = 1; return; }
    memcpy(x->c[x->nb] + x->recu, b, n); x->recu += n;
}
static void fin_cert(const br_x509_class **ctx)
{
    NavX509 *x = (NavX509 *)(void *)ctx;
    if (!x->defaut && x->ouvert && x->recu == x->n[x->nb]) { x->nb++; x->ouvert = 0; }
    else x->defaut = 1;                                        /* en trop ou trop gros : la suite est ignorée, BearSSL jugera ce qui reste */
}
static unsigned fin_chaine(const br_x509_class **ctx)
{
    NavX509 *x = (NavX509 *)(void *)ctx;
    const br_x509_class **m = &x->min->vtable;
    int pris[NAV_X509_MAX] = { 0 }, k = 0, j;
    unsigned r;
    (*m)->start_chain(m, x->avec_nom ? x->nom : NULL);
    while (k < x->nb) {                                        /* le premier est celui du site ; puis son émetteur, et ainsi de suite */
        const unsigned char *em, *su, *e2, *s2; size_t en, sn, n1, n2;
        pris[k] = 1;
        (*m)->start_cert(m, (uint32_t)x->n[k]);
        (*m)->append(m, x->c[k], x->n[k]);
        (*m)->end_cert(m);
        if (noms(x->c[k], x->n[k], &em, &en, &su, &sn)) break;
        for (j = 0; j < x->nb; j++)
            if (!pris[j] && !noms(x->c[j], x->n[j], &e2, &n1, &s2, &n2) && n2 == en && !memcmp(s2, em, en)) break;
        k = j;
    }
    r = (*m)->end_chain(m);
    nav_x509_vider(x);
    return r;
}
static const br_x509_pkey *cle(const br_x509_class *const *ctx, unsigned *u)
{
    const NavX509 *x = (const NavX509 *)(const void *)ctx;
    return x->min->vtable->get_pkey(&x->min->vtable, u);
}

static const br_x509_class CLASSE = { sizeof(NavX509), debut_chaine, debut_cert, morceau, fin_cert, fin_chaine, cle };

void nav_x509_brancher(NavX509 *x, br_ssl_engine_context *eng, br_x509_minimal_context *min)
{
    nav_x509_vider(x);
    x->vtable = &CLASSE; x->min = min;
    br_ssl_engine_set_x509(eng, &x->vtable);
}
