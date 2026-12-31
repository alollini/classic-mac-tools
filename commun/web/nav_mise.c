/* nav_mise.c - voir nav_mise.h */
#include <string.h>
#include <stdlib.h>
#include "nav_mise.h"
#include "nav_html.h"
#include "cv_core.h"

/* --- Polices -------------------------------------------------------------------- */

/* Corps : 0 courant, 1 petit, 2 titre moyen, 3 grand titre */
static const short CORPS[4][4] = { {9, 9, 12, 14}, {10, 9, 12, 14}, {12, 10, 14, 18}, {14, 12, 18, 24} };   /* pour 9, 10, 12, 14 */
static const short CORPS_MONO[4] = { 9, 9, 10, 12 };

static int rang_taille(int t) { return t <= 9 ? 0 : t <= 10 ? 1 : t <= 12 ? 2 : 3; }

int nav_police(int style, int niv)
{
    int c = niv == 1 ? 3 : niv == 2 ? 2 : (style & S_PETIT) ? 1 : 0;
    return ((style & S_MONO) ? 16 : 0) | (c << 2) | ((style & S_GRAS) ? 2 : 0) | ((style & S_ITAL) ? 1 : 0);
}
void nav_police_details(int k, int taille, int *mono, int *corps, int *gras, int *ital)
{
    int r = rang_taille(taille), c = (k >> 2) & 3;
    *mono = (k & 16) != 0;
    *corps = *mono && c < 2 ? CORPS_MONO[r] : CORPS[r][c];
    *gras = (k & 2) != 0; *ital = k & 1;
}
long nav_largeur(const NavPolice *p, const unsigned char *t, long n)
{
    long w = 0;
    while (n-- > 0) w += p->l[*t++];
    return w;
}

/* --- Images ------------------------------------------------------------------------ */

/* La logique des tailles :
 *   - jamais agrandie ; aux corps 9 et 10, réduite comme le texte (9/12, 10/12) ;
 *   - seule entre deux paragraphes : 800 pixels au plus, la colonne au plus, et
 *     pas plus haute que la fenêtre, pour la voir en entier ;
 *   - à gauche ou à droite du texte : 400 au plus et la moitié de la colonne,
 *     pour qu'il reste assez de place au texte ;
 *   - vignette d'article (image dans un lien) : 200 au plus, un tiers de la colonne ;
 *   - plusieurs images à la suite : côte à côte, 200 x 150 au plus chacune. */
void nav_taille_image(const NavImg *im, int place, int larg, int hvue, int taille, int *pw, int *ph)
{
    long w = im->w, h = im->h, mw, mh, f = taille < 12 ? taille : 12;
    *pw = *ph = 0;
    if (im->etat == IE_INUTILE) return;
    if (im->nw && im->nh) {
        if (!w) w = h && !im->w ? (long)h * im->nw / im->nh : im->nw;
        h = w * im->nh / im->nw;                            /* les vraies proportions */
    } else {
        if (w && !h) h = w * 2 / 3;                         /* en attendant l'image */
        if (!w && im->lcss > 0) { w = im->lcss; h = w * 2 / 3; }
        if (!w || !h) return;                               /* rien de connu : pas de place réservée */
    }
    if (im->lcss > 0 && im->lcss < w) { h = h * im->lcss / w; w = im->lcss; }
    else if (im->lcss < 0 && im->lcss > -95) { long l = -(long)im->lcss * larg / 100; if (l > 0 && l < w) { h = h * l / w; w = l; } }
    if (h > 40) { w = w * f / 12; h = h * f / 12; }         /* à l'échelle du texte ; un petit bouton reste net */
    if (hvue < 200) hvue = 200;
    switch (place) {
    case IM_GAUCHE: case IM_DROITE: mw = 400 * f / 12; if (mw > larg / 2) mw = larg / 2; mh = hvue; break;
    case IM_VIGNETTE: mw = 200 * f / 12; if (mw > larg / 3) mw = larg / 3; mh = 160 * f / 12; break;
    case IM_GRILLE: mw = 200 * f / 12; mh = 150 * f / 12; break;
    case IM_LOGO: mw = 200; mh = 40; break;
    default: mw = 800; mh = hvue - 16; break;
    }
    if (mw > larg) mw = larg;
    if (mw < 8) mw = 8;
    if (w > mw) { h = h * mw / w; w = mw; }
    if (h > mh) { w = w * mh / h; h = mh; }
    *pw = (int)(w < 1 ? 1 : w); *ph = (int)(h < 1 ? 1 : h);
}

/* --- Mise en page --------------------------------------------------------------------- */

#define FLOTS 12
#define GOUTTIERE 10
#define PAD 3                         /* marge dans une case de tableau */
#define PROF_MAX 12
#define BOITES 16                    /* boîtes de couleur l'une dans l'autre, dans une colonne */
#define ETROIT 220                   /* une boîte n'est pas plus étroite, si la place existe */
typedef struct { char cote; int g, d; long bas, vrai; } Flottant;   /* bas : jusqu'où le texte s'écarte ; vrai : bas de l'image */

typedef struct {
    NavMise *m;
    const NavDoc *doc;
    const NavPolices *pol;
    int hvue;
    short retrait;                    /* pixels par niveau de liste */
} Mise;

static NavSeg *seg(Mise *z, int genre)
{
    NavMise *m = z->m;
    static NavSeg perdu;
    NavSeg *s;
    if (m->ns >= m->cap) {
        long n = m->cap ? m->cap + m->cap / 2 : 256;
        void *q = cv_mem_realloc(m->s, (size_t)n * sizeof(NavSeg));
        if (!q) { m->memoire = 1; return &perdu; }
        m->s = (NavSeg *)q; m->cap = n;
    }
    s = &m->s[m->ns++];
    memset(s, 0, sizeof *s);
    s->genre = (unsigned char)genre;
    return s;
}

/* Taille d'un contrôle de formulaire : celle du système, jamais étirée */
static void taille_champ(const Mise *z, const NavChamp *c, int larg, int *w, int *h, int *asc)
{
    const NavPolice *sys = &z->pol->p[POL_SYSTEME], *txt = &z->pol->p[0];
    unsigned char t[128];
    size_t n;
    int k;
    long l = 0;
    *h = 20; *asc = 14;
    switch (c->genre) {
    case CH_CASE: case CH_RADIO: *w = 18; *h = 16; *asc = 13; break;
    case CH_BOUTON: case CH_EFFACE:
        if (c->indice > 0) { const char *u = z->doc->pool + c->indice; n = nav_mr(u, strlen(u), t, 60); l = nav_largeur(sys, t, (long)n); }
        else l = nav_largeur(sys, (const unsigned char *)"Envoyer", 7);
        *w = (int)l + 24; if (*w < 58) *w = 58;
        break;
    case CH_LISTE: {
        const char *p = z->doc->pool + c->options;
        for (k = 0; k < c->nopt && k < 60; k++) {
            long o;
            n = nav_mr(p, strlen(p), t, 50);
            o = nav_largeur(sys, t, (long)n);
            if (o > l) l = o;
            p += strlen(p) + 1; p += strlen(p) + 1;
        }
        *w = (int)l + 46; if (*w < 60) *w = 60; if (*w > 300) *w = 300;
        break;
    }
    case CH_ZONE:
        *w = c->taille * txt->l['n'] + 20; *h = c->rangs * (txt->asc + txt->desc + txt->inter) + 8; *asc = *h - 6;
        break;
    default:
        *w = c->taille * txt->l['n'] + 12; if (*w > 420) *w = 420;
        *h = txt->asc + txt->desc + txt->inter + 8; if (*h < 20) *h = 20;
        *asc = (*h - (txt->asc + txt->desc)) / 2 + txt->asc;
    }
    if (*w > larg) *w = larg;
}

typedef struct {                      /* une colonne en cours de remplissage */
    int x0, larg;                     /* colonne */
    long y, y_haut;                   /* y : haut de la ligne en cours */
    Flottant f[FLOTS]; int nf;
    /* paragraphe */
    int align, marge, pre, cit; short puce; unsigned char puce_coul;
    /* ligne */
    long s0;                          /* premier segment */
    int x, g, d;                      /* position, bornes */
    int asc, desc, inter;
    int ouverte;                      /* bornes calculées */
    int blancs;                       /* blancs de la ligne (justification) */
    /* dernier endroit où couper */
    int coupe; long c_ns, c_n, c_i, c_o; int c_x, c_asc, c_desc, c_inter, c_blancs;
    long cit_y;                       /* haut de la citation en cours */
} Col;

static void bornes(const Col *c, long y, int h, int *g, int *d)
{
    int k;
    *g = c->x0; *d = c->x0 + c->larg;
    for (k = 0; k < c->nf; k++) if (c->f[k].bas > y && y + h > 0) {
        if (c->f[k].cote == 1) { if (c->f[k].d > *g) *g = c->f[k].d; }
        else if (c->f[k].g < *d) *d = c->f[k].g;
    }
}
static long sous_flottants(const Col *c, long y)          /* prochain bas de flottant sous y */
{
    long b = 0; int k;
    for (k = 0; k < c->nf; k++) if (c->f[k].bas > y && (!b || c->f[k].bas < b)) b = c->f[k].bas;
    return b ? b : y;
}
static void oublier(Col *c)                               /* flottants dépassés */
{
    int k, n = 0;
    for (k = 0; k < c->nf; k++) if (c->f[k].bas > c->y) c->f[n++] = c->f[k];
    c->nf = n;
}

static void ouvrir_ligne(Mise *z, Col *c)
{
    int mini;
    if (c->ouverte) return;
    oublier(c);
    mini = z->pol->p[0].l['n'] * 12 + c->marge;
    if (mini > c->larg / 2) mini = c->larg / 2;
    for (;;) {                                            /* trop étroit à côté d'une image : on descend dessous */
        bornes(c, c->y, 1, &c->g, &c->d);
        if (c->d - c->g >= mini || !c->nf) break;
        { long y = sous_flottants(c, c->y); if (y <= c->y) break; c->y = y; oublier(c); }
    }
    c->g += c->marge;
    if (c->d - c->g < 20) c->g = c->d - 20;
    c->x = c->g; c->s0 = z->m->ns; c->asc = c->desc = c->inter = 0; c->coupe = 0; c->blancs = 0;
    c->ouverte = 1;
}

static void haut_ligne(Col *c, int asc, int desc, int inter)
{
    if (asc > c->asc) c->asc = asc;
    if (desc > c->desc) c->desc = desc;
    if (inter > c->inter) c->inter = inter;
}

/* Termine la ligne : alignement, hauteur, ligne de base. derniere : fin de paragraphe */
static void fin_ligne(Mise *z, Col *c, int derniere)
{
    NavMise *m = z->m;
    const unsigned char *t = z->doc->t;
    long k, fin;
    int reste, dec = 0;
    if (!c->ouverte) return;
    fin = m->ns;
    c->ouverte = 0;
    if (m->memoire) return;
    if (fin == c->s0) return;                             /* ligne vide : rien */
    /* le blanc de fin de ligne ne compte pas */
    {
        NavSeg *s = &m->s[fin - 1];
        if (s->genre == SG_TEXTE && s->n && t[s->a + s->n - 1] == ' ') {
            int l = z->pol->p[s->police].l[' '];
            s->n--; s->l = (short)(s->l - l); c->x -= l; c->blancs--;
        }
    }
    reste = c->d - c->x;
    if (reste > 0) {
        if (c->align == AL_C) dec = reste / 2;
        else if (c->align == AL_D) dec = reste;
        else if (c->align == AL_J && !derniere && c->blancs > 2 && reste < (c->d - c->g) / 4) {
            int faits = 0, vus = 0;                       /* pixels répartis également entre les blancs */
            for (k = c->s0; k < fin; k++) {
                NavSeg *s = &m->s[k];
                s->x = (short)(s->x + faits);
                if (s->genre == SG_TEXTE) {
                    long i; int b = 0, apres;
                    for (i = 0; i < s->n; i++) if (t[s->a + i] == ' ') b++;
                    vus += b;
                    apres = (int)((long)reste * vus / c->blancs);
                    s->extra = (short)(apres - faits); s->reste = (unsigned char)(b > 255 ? 255 : b);
                    s->l = (short)(s->l + s->extra);
                    faits = apres;
                }
            }
        }
    }
    for (k = c->s0; k < fin; k++) {
        NavSeg *s = &m->s[k];
        s->x = (short)(s->x + dec);
        if (s->genre == SG_TEXTE || s->genre == SG_PUCE || s->genre == SG_NUMERO) s->y = c->y + c->asc - s->base;
        else s->y = c->y + c->asc - s->base;
    }
    if (c->puce && c->s0 < fin) {                         /* puce ou numéro, à gauche de la première ligne */
        const NavPolice *p = &z->pol->p[0];
        NavSeg *s = seg(z, c->puce < 0 ? SG_PUCE : SG_NUMERO);
        s->a = c->puce; s->police = 0; s->l = (short)(c->puce < 0 ? p->l[0xA5] : 3 * p->l['0']); s->x = (short)(c->g + dec - s->l - 5);
        if (c->puce > 0) { int v = c->puce, n = 1; while (v > 9) { v /= 10; n++; } s->l = (short)(n * p->l['0'] + p->l['.']); s->x = (short)(c->g + dec - s->l - 4); }
        s->h = (short)(p->asc + p->desc); s->base = p->asc; s->y = c->y + c->asc - s->base; s->coul = c->puce_coul;
        c->puce = 0;
    }
    c->y += c->asc + c->desc + c->inter;
}

/* Une boîte (image, contrôle) dans la ligne */
static void boite(Mise *z, Col *c, int genre, long num, int w, int h, int asc, int lien, int marge, int fond)
{
    NavSeg *s;
    ouvrir_ligne(z, c);
    if (c->x + w > c->d && c->x > c->g) { fin_ligne(z, c, 0); ouvrir_ligne(z, c); }
    while (c->x + w > c->d && c->nf) {                    /* ne tient pas à côté des flottants */
        long y = sous_flottants(c, c->y);
        if (y <= c->y) break;
        c->ouverte = 0; c->y = y; ouvrir_ligne(z, c);
    }
    s = seg(z, genre);
    s->x = (short)c->x; s->l = (short)w; s->h = (short)h; s->base = (short)asc; s->a = num; s->lien = (short)lien; s->fond = (unsigned char)fond;
    c->x += w + marge;
    haut_ligne(c, asc, h - asc + (genre == SG_IMAGE ? 4 : 2), 0);
    /* après une boîte, on peut couper */
    c->coupe = 1; c->c_ns = z->m->ns; c->c_n = -1; c->c_x = c->x; c->c_asc = c->asc; c->c_desc = c->desc; c->c_inter = c->inter; c->c_blancs = c->blancs;
}

/* Place un flottant de w x h ; renvoie son abscisse, son ordonnée dans *py */
static int poser_flottant(Mise *z, Col *c, int cote, int w, long *py)
{
    long y = c->y;
    int g, d, k;
    (void)z;
    if (c->nf == FLOTS) {                                 /* trop : on oublie le plus haut */
        for (k = 1; k < FLOTS; k++) c->f[k - 1] = c->f[k];
        c->nf--;
    }
    for (;;) {
        bornes(c, y, 1, &g, &d);
        if (d - g >= w || (g == c->x0 && d == c->x0 + c->larg)) break;
        { long b = sous_flottants(c, y); if (b <= y) break; y = b; }
    }
    *py = y;
    return cote == 1 ? g : d - w;
}

static long flux(Mise *z, long i, long fin, int x, int larg, long y, int prof);
static long tableau(Mise *z, long i, int x, int larg, long y, int prof);

static void image(Mise *z, Col *c, const NavOp *o)
{
    const NavImg *im = &z->doc->img[o->x];
    NavSeg *s;
    int w, h, x;
    long y;
    nav_taille_image(im, o->a, c->larg, z->hvue, z->pol->taille, &w, &h);
    if (!w) {                                             /* taille inconnue : un repère, pour la demander en arrivant là */
        if (im->etat != IE_INUTILE && im->etat != IE_ECHEC) { s = seg(z, SG_IMAGE); s->x = (short)c->x0; s->y = c->y; s->a = o->x; s->lien = o->lien; if (c->ouverte && c->s0 == z->m->ns - 1) c->s0++; }
        return;
    }
    switch (o->a) {
    case IM_GAUCHE: case IM_DROITE: case IM_VIGNETTE: {
        int cote = o->a == IM_DROITE ? 2 : 1;
        if (c->ouverte && z->m->ns > c->s0) fin_ligne(z, c, 0);
        c->ouverte = 0;
        if (o->a == IM_VIGNETTE) {                        /* un nouvel article : sous le précédent */
            int k;
            for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai;
            c->nf = 0;
        }
        oublier(c);
        x = poser_flottant(z, c, cote, w + GOUTTIERE, &y);
        s = seg(z, SG_IMAGE);
        s->x = (short)(cote == 1 ? x : x + GOUTTIERE); s->y = y + 3; s->l = (short)w; s->h = (short)h; s->a = o->x; s->lien = o->lien; s->fond = o->c;
        if (c->nf < FLOTS) {
            Flottant *f = &c->f[c->nf++];
            f->cote = (char)cote; f->g = x; f->d = x + w + GOUTTIERE; f->bas = f->vrai = y + h + 8;
            /* vignette : le résumé garde sa colonne, même s'il dépasse un peu l'image */
            if (o->a == IM_VIGNETTE) f->bas += 5 * (z->pol->p[0].asc + z->pol->p[0].desc);
        }
        break;
    }
    case IM_CENTRE: {
        int g, d;
        fin_ligne(z, c, 1);
        for (;;) {
            bornes(c, c->y, 1, &g, &d);
            if (d - g >= w || !c->nf) break;
            y = sous_flottants(c, c->y);
            if (y <= c->y) break;
            c->y = y;
        }
        s = seg(z, SG_IMAGE);
        s->x = (short)(g + (d - g - w) / 2); s->y = c->y + 2; s->l = (short)w; s->h = (short)h; s->a = o->x; s->lien = o->lien; s->fond = o->c;
        c->y += h + 6;
        break;
    }
    default:
        boite(z, c, SG_IMAGE, o->x, w, h, h, o->lien, o->a == IM_GRILLE ? 8 : o->b ? 10 : 3, o->c);
    }
}

/* Texte : place les caractères, coupe aux blancs. Renvoie 1 si la lecture reprend
 * ailleurs (*pi, *po : le début du mot coupé). */
static int texte(Mise *z, Col *c, long *pi, long *po)
{
    const NavOp *o = &z->doc->op[*pi];
    const unsigned char *t = z->doc->t + o->x;
    const int np = nav_police(o->a, o->b);
    const NavPolice *p = &z->pol->p[np];
    NavMise *m = z->m;
    long k = *po, ks;
    int x;
    NavSeg *s;
    while (k < o->y) {
        ouvrir_ligne(z, c);
        if (m->ns == c->s0 && !c->pre) while (k < o->y && t[k] == ' ') k++;      /* pas de blanc en tête de ligne */
        if (k >= o->y) break;
        s = seg(z, SG_TEXTE);
        if (m->memoire) return 0;
        s->x = (short)c->x; s->police = (unsigned char)np; s->style = o->a; s->lien = o->lien; s->coul = o->c; s->fond = (unsigned char)o->d;
        s->h = (short)(p->asc + p->desc); s->base = p->asc; s->a = o->x + k;
        haut_ligne(c, p->asc, p->desc, p->inter);
        x = c->x; ks = k;
        while (k < o->y) {
            unsigned char ch = t[k];
            x += p->l[ch];
            if (x > c->d && ch != ' ') break;
            k++;
            if (ch == ' ') {                              /* après un blanc, on peut couper */
                c->blancs++;
                c->coupe = 1; c->c_ns = m->ns; c->c_n = k - ks; c->c_i = *pi; c->c_o = k; c->c_x = x;
                c->c_asc = c->asc; c->c_desc = c->desc; c->c_inter = c->inter; c->c_blancs = c->blancs;
            }
        }
        if (k >= o->y) {                                  /* tout est entré */
            s->n = k - ks; s->l = (short)(x - c->x); c->x = x;
            break;
        }
        /* débordement au caractère k */
        if (c->coupe) {
            if (c->c_n >= 0) {                            /* retour au dernier blanc, peut-être dans un morceau précédent */
                NavSeg *q;
                m->ns = c->c_ns;
                q = &m->s[m->ns - 1];
                if (q == s) { s->n = c->c_n; s->l = (short)(c->c_x - c->x); }
                else { q->n = c->c_n; q->l = (short)(c->c_x - q->x); }
                c->x = c->c_x; c->asc = c->c_asc; c->desc = c->c_desc; c->inter = c->c_inter; c->blancs = c->c_blancs;
                *pi = c->c_i; *po = c->c_o;
                fin_ligne(z, c, 0);
                return 1;
            }
            /* retour juste après une boîte */
            if (m->ns - 1 > c->c_ns - 1 && c->c_ns < m->ns) {
                /* morceaux de texte écrits depuis la boîte : ils passent à la ligne avec le mot */
                long i0 = m->s[c->c_ns].a, i;
                m->ns = c->c_ns;
                c->x = c->c_x; c->asc = c->c_asc; c->desc = c->c_desc; c->inter = c->c_inter;
                for (i = *pi; i > 0 && !(z->doc->op[i].op == NO_TEXTE && z->doc->op[i].x <= i0 && i0 < z->doc->op[i].x + z->doc->op[i].y); i--) ;
                *pi = i; *po = i0 - z->doc->op[i].x;
                fin_ligne(z, c, 0);
                return 1;
            }
        }
        if (c->nf && m->ns - 1 == c->s0) {                /* un mot trop long à côté d'un flottant : dessous */
            long y = sous_flottants(c, c->y);
            if (y > c->y) { m->ns--; c->ouverte = 0; c->y = y; *po = ks; k = ks; continue; }
        }
        /* mot plus long que la colonne : coupé net */
        if (k == ks && m->ns - 1 == c->s0) { x = c->x + p->l[t[k]]; k++; } else x -= p->l[t[k]];
        s->n = k - ks; s->l = (short)(x - c->x); c->x = x;
        if (!s->n) m->ns--;
        fin_ligne(z, c, 0);
    }
    *po = 0;
    return 0;
}

static void citations(Mise *z, Col *c)
{
    int k;
    for (k = 0; k < c->cit; k++) {
        NavSeg *s = seg(z, SG_CITATION);
        s->x = (short)(c->x0 + 4 + k * z->retrait); s->l = 2; s->y = c->cit_y; s->h = (short)(c->y - c->cit_y > 32000 ? 32000 : c->y - c->cit_y);
    }
}

/* Remplit une colonne avec les instructions i à fin (non comprise) ; renvoie le bas */
static long flux(Mise *z, long i, long fin, int x, int larg, long y, int prof)
{
    Col *c = (Col *)calloc(1, sizeof(Col));
    const NavOp *op = z->doc->op;
    const int q4 = (z->pol->p[0].asc + z->pol->p[0].desc) / 4 > 1 ? (z->pol->p[0].asc + z->pol->p[0].desc) / 4 : 2;
    long o = 0;
    int k, nb = 0;
    struct { int x0, larg; long s, y, haut; } pile[BOITES];           /* boîtes ouvertes (NO_BOITE) */
    if (!c) { z->m->memoire = 1; return y; }
    if (larg < 24) larg = 24;
    c->x0 = x; c->larg = larg; c->y = c->y_haut = y; c->align = AL_G;
    while (i < fin && !z->m->memoire) {
        const NavOp *p = &op[i];
        switch (p->op) {
        case NO_BLOC:
            fin_ligne(z, c, 1);
            if (c->cit) { citations(z, c); c->cit = 0; }
            if (c->y > c->y_haut) c->y += p->x * q4;
            c->align = p->a; c->pre = p->c & BL_PRE; c->puce = p->d; c->puce_coul = (unsigned char)p->lien;
            c->marge = (p->b + (p->y > 0 ? (int)p->y : 0)) * z->retrait;
            if (c->marge > c->larg / 2) c->marge = c->larg / 2;
            c->cit = (int)p->y; c->cit_y = c->y;
            break;
        case NO_TEXTE: if (texte(z, c, &i, &o)) continue; break;
        case NO_BR:
            if (!c->ouverte || z->m->ns == c->s0) { ouvrir_ligne(z, c); c->ouverte = 0; c->y += z->pol->p[c->pre ? 16 : 0].asc + z->pol->p[c->pre ? 16 : 0].desc + 1; }
            else fin_ligne(z, c, 1);
            break;
        case NO_IMAGE: image(z, c, p); break;
        case NO_CHAMP: {
            int w, h, a;
            taille_champ(z, &z->doc->ch[p->x], c->larg, &w, &h, &a);
            if (i + 1 < fin && op[i + 1].op == NO_IMAGE && op[i + 1].b) {       /* une case et son image ne se séparent pas */
                int w2, h2;
                nav_taille_image(&z->doc->img[op[i + 1].x], op[i + 1].a, c->larg, z->hvue, z->pol->taille, &w2, &h2);
                ouvrir_ligne(z, c);
                if (c->x + w + 4 + w2 > c->d && c->x > c->g) fin_ligne(z, c, 0);
            }
            boite(z, c, SG_CHAMP, p->x, w, h, a, 0, 4, p->c);
            break;
        }
        case NO_TRAIT: {
            NavSeg *s; int g, d;
            fin_ligne(z, c, 1);
            bornes(c, c->y, 1, &g, &d);
            c->y += q4 * 2;
            s = seg(z, SG_TRAIT); s->x = (short)g; s->l = (short)(d - g); s->y = c->y; s->h = 1;
            c->y += q4 * 2;
            break;
        }
        case NO_NET:
            fin_ligne(z, c, 1);
            for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai;
            c->nf = 0;
            break;
        case NO_FLOT:
            if (p->x > i && p->x < fin + 1) {
                int w = p->d, xf;
                long yf, bas, s0;
                if (w > c->larg / 2) w = c->larg / 2;
                if (w < 60) w = c->larg < 60 ? c->larg : 60;
                if (z->pol->taille < 12) w = w * z->pol->taille / 12;
                if (c->ouverte && z->m->ns > c->s0) fin_ligne(z, c, 0);
                c->ouverte = 0;
                oublier(c);
                if (c->nf && c->f[c->nf - 1].cote == p->a && c->f[c->nf - 1].d - c->f[c->nf - 1].g == w + GOUTTIERE) {      /* suite de vignettes : par rangées bien droites */
                    int g, d;
                    bornes(c, c->y, 1, &g, &d);
                    if (d - g < w + GOUTTIERE) { for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai; c->nf = 0; }
                }
                xf = poser_flottant(z, c, p->a, w + GOUTTIERE, &yf);
                s0 = z->m->ns;
                bas = prof < PROF_MAX ? flux(z, i + 1, p->x, p->a == 1 ? xf : xf + GOUTTIERE, w, yf + 2, prof + 1) : yf;
                if (z->m->ns > s0 && c->nf < FLOTS) {
                    Flottant *f = &c->f[c->nf++];
                    f->cote = (char)p->a; f->g = xf; f->d = xf + w + GOUTTIERE; f->bas = f->vrai = bas + 6;
                }
                i = p->x;
            }
            break;
        case NO_BOITE:
            fin_ligne(z, c, 1);
            if (c->cit) { citations(z, c); c->cit = 0; }
            if (c->y > c->y_haut) c->y += p->y * q4;
            if (nb++ < BOITES) {
                int g = (int)((long)c->larg * p->a / 100), w = p->d ? (int)((long)c->larg * p->d / 100) : c->larg;
                pile[nb - 1].x0 = c->x0; pile[nb - 1].larg = c->larg; pile[nb - 1].haut = c->y_haut; pile[nb - 1].y = c->y; pile[nb - 1].s = -1;
                if (w < ETROIT) w = c->larg < ETROIT ? c->larg : ETROIT;      /* fenêtre étroite : la lecture passe avant la marge */
                if (g + w > c->larg) g = c->larg - w;
                c->x0 += g; c->larg = w;
                if (p->c) {
                    NavSeg *s = seg(z, SG_FOND);
                    s->x = (short)c->x0; s->l = (short)w; s->y = c->y; s->fond = p->c;
                    pile[nb - 1].s = z->m->ns - 1;
                    c->x0 += 5; c->larg -= 10; c->y += 3;
                }
                c->y_haut = c->y;
            }
            break;
        case NO_FIN_BOITE:
            fin_ligne(z, c, 1);
            if (c->cit) { citations(z, c); c->cit = 0; }
            if (nb > 0 && --nb < BOITES) {
                if (pile[nb].s >= 0) {
                    for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai;      /* une image flottante reste sur sa couleur */
                    c->nf = 0; c->y += 4;
                    if (!z->m->memoire) z->m->s[pile[nb].s].a = c->y - pile[nb].y;
                }
                c->x0 = pile[nb].x0; c->larg = pile[nb].larg; c->y_haut = pile[nb].haut;
            }
            break;
        case NO_TABLE:
            if (p->x > i && p->x < fin + 1) {
                int g, d;
                fin_ligne(z, c, 1);
                if (c->cit) { citations(z, c); c->cit = 0; }
                if (c->y > c->y_haut) c->y += p->y * q4;
                bornes(c, c->y, 1, &g, &d);
                if (d - g < c->larg * 2 / 3 && c->nf) {      /* pas la place à côté d'une image */
                    for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai;
                    c->nf = 0; g = c->x0; d = c->x0 + c->larg;
                }
                if (prof < PROF_MAX) { c->y = tableau(z, i, g, d - g, c->y, prof + 1); i = p->x; }
            }
            break;
        }
        i++;
        o = 0;
    }
    fin_ligne(z, c, 1);
    if (c->cit) citations(z, c);
    for (k = 0; k < c->nf; k++) if (c->f[k].vrai > c->y) c->y = c->f[k].vrai;
    y = c->y;
    free(c);
    return y;
}

/* --- Tableaux ----------------------------------------------------------------------------- */

/* Largeur minimale (le mot le plus long) et souhaitée (sans couper) d'une suite d'instructions */
static void mesurer(const Mise *z, long i, long fin, int prof, long *pmin, long *ppref)
{
    long mini = 0, pref = 0, ligne = 0, mot = 0;
    const NavOp *op = z->doc->op;
#define FINIR_LIGNE() do { if (mot > mini) mini = mot; if (ligne > pref) pref = ligne; ligne = mot = 0; } while (0)
    for (; i < fin; i++) {
        const NavOp *p = &op[i];
        switch (p->op) {
        case NO_BLOC: FINIR_LIGNE(); ligne = mot = (long)(p->b + p->y) * z->retrait; break;
        case NO_BR: case NO_NET: case NO_TRAIT: FINIR_LIGNE(); break;
        case NO_TEXTE: {
            const NavPolice *f = &z->pol->p[nav_police(p->a, p->b)];
            const unsigned char *t = z->doc->t + p->x;
            long k;
            for (k = 0; k < p->y; k++) {
                int l = f->l[t[k]];
                ligne += l;
                if (t[k] == ' ') { if (mot > mini) mini = mot; mot = 0; } else mot += l;
            }
            break;
        }
        case NO_IMAGE: {
            int w, h;
            nav_taille_image(&z->doc->img[p->x], p->a, 800, z->hvue, z->pol->taille, &w, &h);
            ligne += w; if (w > (z->doc->fid ? 24 : 120)) w = z->doc->fid ? 24 : 120; if (w > mini) mini = w;
            mot = 0;
            break;
        }
        case NO_CHAMP: {
            int w, h, a;
            taille_champ(z, &z->doc->ch[p->x], 400, &w, &h, &a);
            ligne += w + 4; if (w > 160) w = 160; if (w > mini) mini = w;
            mot = 0;
            break;
        }
        case NO_BOITE: case NO_FIN_BOITE: FINIR_LIGNE(); if (p->c) ligne = mot = 10; break;
        case NO_FLOT: { long l = p->d; if (l > pref) pref = l; if (l > 120) l = 120; if (l > mini) mini = l; if (p->x > i) i = p->x; break; }
        case NO_TABLE: {                                  /* tableau dans le tableau : la rangée la plus large */
            long k = i + 1, rm = 0, rp = 0;
            FINIR_LIGNE();
            if (p->x <= i || prof > PROF_MAX) break;
            while (k < p->x) {
                if (op[k].op == NO_RANG) { if (rm > mini) mini = rm; if (rp > pref) pref = rp; rm = rp = 0; k++; }
                else if (op[k].op == NO_CASE && op[k].x > k) {
                    long a, b;
                    mesurer(z, k + 1, op[k].x, prof + 1, &a, &b);
                    if (op[k].b < 100) { if (!z->doc->fid) rm += a + 2 * PAD; else if (a + 2 * PAD > rm) rm = a + 2 * PAD; rp += b + 2 * PAD; }      /* de Firefox : ses parts priment */
                    k = op[k].x + 1;
                } else k++;
            }
            if (rm > mini) mini = rm;
            if (rp > pref) pref = rp;
            i = p->x;
            break;
        }
        }
    }
    FINIR_LIGNE();
#undef FINIR_LIGNE
    *pmin = mini; *ppref = pref < mini ? mini : pref;
}

#define COLS 40
typedef struct { long op, mini, pref; long s, s0, s1, b; short rang, col, cs, rs, d; } Case;     /* s : son fond ; s0 à s1 : son contenu ; b : son bas */

static long tableau(Mise *z, long i, int x, int larg, long y, int prof)
{
    const NavOp *op = z->doc->op, *t = &op[i];
    long fin = t->x, k, n = 0, cap = 0, smin = 0, spref = 0, W;
    Case *cs = NULL;
    long table_s = -1, j0 = 0;
    int rangs = 0, cols = 0, c, r, libre[COLS], jusque[COLS];
    long mini[COLS], pref[COLS], nat[COLS], lg[COLS], yr, bas_col[COLS];
    int xs[COLS + 1];
    /* --- cases, avec leur place dans la grille --- */
    memset(libre, 0, sizeof libre);
    for (k = i + 1, r = -1, c = 0; k < fin; k++) {
        if (op[k].op == NO_RANG) { int j; if (r >= 0) for (j = 0; j < COLS; j++) if (libre[j] > 0) libre[j]--; r++; c = 0; }
        else if (op[k].op == NO_CASE && op[k].x > k) {
            Case *q;
            if (r < 0) r = 0;
            while (c < COLS && libre[c] > 0) c++;
            if (c >= COLS) { k = op[k].x; continue; }
            if (n >= cap) {
                Case *b;
                cap = cap ? cap * 2 : 32;
                b = (Case *)cv_mem_realloc(cs, (size_t)cap * sizeof *cs);
                if (!b) { cv_mem_free(cs); z->m->memoire = 1; return y; }
                cs = b;
            }
            q = &cs[n++];
            q->op = k; q->rang = (short)r; q->col = (short)c; q->cs = op[k].b; q->rs = op[k].c; q->d = op[k].d;
            if (q->cs < 100 && c + q->cs > COLS) q->cs = (short)(COLS - c);
            mesurer(z, k + 1, op[k].x, prof, &q->mini, &q->pref);
            if (q->cs < 100) {
                int j;
                for (j = c; j < c + q->cs; j++) libre[j] = q->rs;
                c += q->cs;
                if (c > cols) cols = c;
            }
            k = op[k].x;
        }
    }
    rangs = r + 1;
    if (!n) { cv_mem_free(cs); return y; }
    if (!cols) cols = 1;
    /* --- largeurs des colonnes --- */
    for (c = 0; c < cols; c++) mini[c] = pref[c] = nat[c] = 0;
    for (k = 0; k < n; k++) {
        Case *q = &cs[k];
        long d = q->d > 0 ? q->d : q->d < 0 ? -(long)q->d * (z->doc->fid && t->d < 0 ? -(long)t->d * larg / 100 : larg) / 100 : 0;
        if (z->doc->fid && d) d = d > 2 * PAD + 8 ? d - 2 * PAD : 8;             /* Firefox compte les marges */
        if (q->cs >= 100) { q->cs = (short)cols; q->col = 0; q->pref = q->mini; }
        if (q->cs == 1) {
            if (q->pref > nat[q->col]) nat[q->col] = q->pref;
            if (d && z->pol->taille < 12 && q->d > 0) d = d * z->pol->taille / 12;
            if (d > q->mini) q->pref = q->pref < d ? q->pref : d;             /* largeur demandée : un plafond... */
            if (q->mini > mini[q->col]) mini[q->col] = q->mini;
            if (q->pref > pref[q->col]) pref[q->col] = q->pref;
            if (d > pref[q->col] && t->d) pref[q->col] = d;                    /* ... et un plancher dans un tableau de page */
        }
    }
    for (k = 0; k < n; k++) if (cs[k].cs > 1) {               /* cases étalées : le manque est réparti */
        Case *q = &cs[k];
        long sm = 0, sp = 0; int j, m = q->cs;
        if (q->col + m > cols) m = cols - q->col;
        for (j = 0; j < m; j++) { sm += mini[q->col + j]; sp += pref[q->col + j]; }
        for (j = 0; j < m && sm < q->mini; j++) mini[q->col + j] += (q->mini - sm + m - 1) / m;
        for (j = 0; j < m && sp < q->pref; j++) pref[q->col + j] += (q->pref - sp + m - 1) / m;
    }
    W = larg - (long)cols * 2 * PAD;
    if (W < cols * 8) W = cols * 8;
    for (c = 0; c < cols; c++) { if (pref[c] < mini[c]) pref[c] = mini[c]; smin += mini[c]; spref += pref[c]; }
    if (t->d && spref < W && !z->doc->fid) {                                  /* largeur voulue par la page */
        long veut = t->d > 0 ? (z->pol->taille < 12 ? (long)t->d * z->pol->taille / 12 : t->d) : -(long)t->d * larg / 100;
        veut -= (long)cols * 2 * PAD;
        if (veut > W) veut = W;
        if (veut > spref && spref > 0) { for (c = 0; c < cols; c++) pref[c] = pref[c] * veut / spref; spref = veut; }
    }
    for (c = 0; c < cols; c++) {
        if (spref <= W) lg[c] = pref[c];
        else if (smin <= W) lg[c] = mini[c] + (spref > smin ? (pref[c] - mini[c]) * (W - smin) / (spref - smin) : 0);
        else lg[c] = smin ? mini[c] * W / smin : W / cols;    /* trop de colonnes : tout est serré, les mots se coupent */
        if (lg[c] < 8) lg[c] = 8;
    }
    if (z->doc->fid) {                                        /* nos polices ne sont pas les siennes : une colonne prend le peu qui lui manque pour ne pas couper sa ligne */
        long reste = W;
        for (c = 0; c < cols; c++) reste -= lg[c];
        for (c = 0; c < cols; c++) { const long m = nat[c] - lg[c]; if (m > 0 && m <= reste && m <= lg[c] * 2 / 5 + 8) { lg[c] += m; reste -= m; } }
    }
    xs[0] = x;
    for (c = 0; c < cols; c++) xs[c + 1] = xs[c] + (int)lg[c] + 2 * PAD;
    /* tableau centré ou à droite : non suivi, il commence à gauche */
    /* --- rangées --- */
    for (c = 0; c < cols; c++) { bas_col[c] = y; jusque[c] = -1; }
    if (t->c) { NavSeg *s = seg(z, SG_FOND); s->x = (short)x; s->l = (short)(xs[cols] - x); s->y = y; s->fond = t->c; table_s = z->m->ns - 1; }
    yr = y;
    for (r = 0, k = 0; r < rangs; r++) {
        long bas = yr, k0 = k;
        for (; k < n && cs[k].rang == r; k++) {
            Case *q = &cs[k];
            int c2 = q->col + q->cs > cols ? cols : q->col + q->cs;
            long b;
            q->s = -1;
            if (op[q->op].y) { NavSeg *s = seg(z, SG_FOND); s->x = (short)xs[q->col]; s->l = (short)(xs[c2] - xs[q->col]); s->y = yr; s->fond = (unsigned char)op[q->op].y; q->s = z->m->ns - 1; }
            q->s0 = z->m->ns;
            b = flux(z, q->op + 1, op[q->op].x, xs[q->col] + PAD, xs[c2] - xs[q->col] - 2 * PAD, yr + PAD - 1, prof) + PAD;
            q->s1 = z->m->ns; q->b = b;
            if (q->rs <= 1) { if (b > bas) bas = b; }
            else { int j; for (j = q->col; j < c2; j++) { bas_col[j] = b; jusque[j] = r + q->rs - 1; } }
        }
        for (c = 0; c < cols; c++) if (jusque[c] == r || (r == rangs - 1 && jusque[c] >= r)) { if (bas_col[c] > bas) bas = bas_col[c]; jusque[c] = -1; }
        if (k == k0 && bas == yr) continue;                   /* rangée vide */
        if (!z->m->memoire) {                                 /* la rangée a sa hauteur : fonds étirés, contenu descendu au milieu */
            long j, w;
            while (j0 < k && cs[j0].rang + (cs[j0].rs > 1 ? cs[j0].rs : 1) - 1 < r) j0++;
            for (j = j0; j < k; j++) {
                Case *q = &cs[j];
                if (q->rang + (q->rs > 1 ? q->rs : 1) - 1 != r && !(r == rangs - 1 && q->rang + q->rs - 1 > r)) continue;
                if (q->s >= 0) z->m->s[q->s].a = bas - z->m->s[q->s].y;
                if ((op[q->op].a & 6) && bas - q->b > 1) { const long d = (op[q->op].a & 2) ? (bas - q->b) / 2 : bas - q->b; for (w = q->s0; w < q->s1; w++) z->m->s[w].y += d; }
            }
        }
        yr = bas;
        if (t->a && cols > 1 && r < rangs - 1) {              /* filet sous la rangée */
            NavSeg *s = seg(z, SG_FILET);
            s->x = (short)x; s->l = (short)(xs[cols] - x); s->y = yr; s->h = 1;
            yr += 2;
        }
    }
    if (table_s >= 0 && !z->m->memoire) z->m->s[table_s].a = yr - y;
    cv_mem_free(cs);
    return yr + 2;
}

/* --- Entrées -------------------------------------------------------------------------------- */

int nav_mise(NavMise *m, const NavDoc *doc, const NavPolices *pol, int larg, int hvue)
{
    Mise z;
    long k, b;
    m->ns = 0; m->memoire = 0; m->larg = (short)larg;
    z.m = m; z.doc = doc; z.pol = pol; z.hvue = hvue;
    z.retrait = (short)(pol->taille + 8);
    m->haut = flux(&z, 0, doc->nop, 0, larg, 0, 0);
    /* index par tranches de 128 pixels, pour ne dessiner que ce qui est visible */
    cv_mem_free(m->bande);
    m->nb = m->haut / 128 + 1;
    m->bande = (long *)cv_mem_malloc((size_t)m->nb * 2 * sizeof(long));
    if (!m->bande) { m->memoire = 1; m->nb = 0; return -1; }
    for (k = 0; k < m->nb; k++) { m->bande[2 * k] = m->ns; m->bande[2 * k + 1] = 0; }
    for (k = 0; k < m->ns; k++) {
        long a = m->s[k].y / 128, f = (m->s[k].y + (m->s[k].genre == SG_FOND ? m->s[k].a : m->s[k].h)) / 128;
        if (a < 0) a = 0;
        for (b = a; b <= f && b < m->nb; b++) {
            if (k < m->bande[2 * b]) m->bande[2 * b] = k;
            if (k + 1 > m->bande[2 * b + 1]) m->bande[2 * b + 1] = k + 1;
        }
    }
    return m->memoire ? -1 : 0;
}

void nav_mise_liberer(NavMise *m)
{
    cv_mem_free(m->s); cv_mem_free(m->bande);
    memset(m, 0, sizeof *m);
}

void nav_mise_entre(const NavMise *m, long y0, long y1, long *a, long *b)
{
    long k, f;
    *a = m->ns; *b = 0;
    if (y0 < 0) y0 = 0;
    f = (y1 - 1) / 128;
    for (k = y0 / 128; k <= f && k < m->nb; k++) {
        if (m->bande[2 * k] < *a) *a = m->bande[2 * k];
        if (m->bande[2 * k + 1] > *b) *b = m->bande[2 * k + 1];
    }
    if (*b < *a) *b = *a;
}

long nav_mise_sous(const NavMise *m, int x, long y)
{
    long a, b, k;
    nav_mise_entre(m, y, y + 1, &a, &b);
    for (k = a; k < b; k++) {
        const NavSeg *s = &m->s[k];
        if (s->genre <= SG_CHAMP && x >= s->x && x < s->x + s->l && y >= s->y - 1 && y < s->y + s->h + 1) return k;
    }
    return -1;
}

int nav_mise_x(const NavSeg *s, const NavDoc *doc, const NavPolices *pol, long k)
{
    const unsigned char *t = doc->t + s->a;
    const NavPolice *p = &pol->p[s->police];
    long i; int x = 0, b = 0;
    if (k > s->n) k = s->n;
    for (i = 0; i < k; i++) { x += p->l[t[i]]; if (t[i] == ' ') b++; }
    if (s->extra && s->reste) x += s->extra * b / s->reste;
    return x;
}

long nav_mise_car(const NavMise *m, const NavDoc *doc, const NavPolices *pol, int x, long y)
{
    long k, mieux = -1, dm = 0x7FFFFFFF, a, b, i;
    const NavSeg *s;
    int px = 0;
    nav_mise_entre(m, y > 200 ? y - 200 : 0, y + 200, &a, &b);
    if (a >= b) { a = 0; b = m->ns; }
    for (k = a; k < b; k++) {                             /* le morceau de texte le plus proche */
        long dy, dx;
        s = &m->s[k];
        if (s->genre != SG_TEXTE || !s->n) continue;
        dy = y < s->y ? s->y - y : y >= s->y + s->h ? y - s->y - s->h + 1 : 0;
        dx = x < s->x ? s->x - x : x >= s->x + s->l ? x - s->x - s->l + 1 : 0;
        if (dy * 16 + dx < dm) { dm = dy * 16 + dx; mieux = k; }
    }
    if (mieux < 0) return -1;
    s = &m->s[mieux];
    for (i = 0; i < s->n; i++) {
        int l = nav_mise_x(s, doc, pol, i + 1);
        if (x < s->x + (px + l) / 2) break;
        px = l;
    }
    return s->a + i;
}

long nav_mise_op(const NavMise *m, const NavDoc *doc, long o)
{
    long k, t = -1, im = -1;
    for (; o < doc->nop; o++) {
        if (doc->op[o].op == NO_TEXTE) { t = doc->op[o].x; break; }
        if (doc->op[o].op == NO_IMAGE) { im = doc->op[o].x; break; }
    }
    for (k = 0; k < m->ns; k++) {
        if (t >= 0 && m->s[k].genre == SG_TEXTE && m->s[k].a <= t && t < m->s[k].a + m->s[k].n) return m->s[k].y;
        if (im >= 0 && m->s[k].genre == SG_IMAGE && m->s[k].a == im) return m->s[k].y;
    }
    return -1;
}
