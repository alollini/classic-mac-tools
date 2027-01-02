/* nav_doc.c - voir nav_doc.h */
#include <string.h>
#include <stdlib.h>
#include "nav_doc.h"
#include "nav_html.h"
#include "cv_core.h"
#include "../../plume/src/macroman_tab.h"

/* --- MacRoman --------------------------------------------------------------- */

static const char *const CYR = "A\0B\0V\0G\0D\0E\0Zh\0Z\0I\0Y\0K\0L\0M\0N\0O\0P\0R\0S\0T\0U\0F\0Kh\0Ts\0Ch\0Sh\0Shch\0\0Y\0\0E\0Yu\0Ya\0";
static const char *const GREC = "A\0V\0G\0D\0E\0Z\0I\0Th\0I\0K\0L\0M\0N\0X\0O\0P\0R\0S\0S\0T\0Y\0F\0Ch\0Ps\0O\0";

static int lettre_de(const char *table, int k, int petite, unsigned char *o)
{
    int n = 0, i;
    while (k--) table += strlen(table) + 1;
    for (i = 0; table[i]; i++) o[n++] = (unsigned char)(petite || i ? table[i] | 32 : table[i]);
    return n;
}

/* Un caractère Unicode en MacRoman : 0 à 4 octets */
static int car_mr(unsigned long cp, unsigned char *o)
{
    int k;
    if (cp < 0x80) { o[0] = (unsigned char)cp; return 1; }
    switch (cp) {
    case 0xA0: case 0x202F: case 0x2007: o[0] = 0xCA; return 1;
    case 0x2002: case 0x2003: case 0x2009: case 0x200A: case 0x2008: case 0x3000: case 0x2004: case 0x2005: case 0x2006: o[0] = ' '; return 1;
    case 0x2010: case 0x2011: case 0x2212: o[0] = '-'; return 1;
    case 0x2012: o[0] = 0xD0; return 1;
    case 0x2015: o[0] = 0xD1; return 1;
    case 0x2032: o[0] = '\''; return 1;
    case 0x2033: o[0] = '"'; return 1;
    case 0x2023: case 0x25E6: case 0x2043: case 0x25CF: case 0x25AA: case 0x25A0: o[0] = 0xA5; return 1;
    case 0x22C5: case 0x2219: case 0x30FB: o[0] = 0xE1; return 1;
    case 0xD7: o[0] = 'x'; return 1;
    case 0x2192: case 0x279C: case 0x2794: case 0x27A1: case 0x27F6: o[0] = '-'; o[1] = '>'; return 2;
    case 0x2190: case 0x27F5: o[0] = '<'; o[1] = '-'; return 2;
    case 0x21D2: o[0] = '='; o[1] = '>'; return 2;
    case 0x2194: o[0] = '<'; o[1] = '>'; return 2;
    case 0x2191: o[0] = '^'; return 1;
    case 0x25B6: case 0x25BA: case 0x25B8: case 0x25B9: case 0x203A + 0x10000: o[0] = '>'; return 1;
    case 0x25C0: case 0x25C4: case 0x25C2: case 0x25C3: o[0] = '<'; return 1;
    case 0x2605: case 0x2606: o[0] = '*'; return 1;
    case 0x2713: case 0x2714: o[0] = 'v'; return 1;
    case 0x2717: case 0x2718: case 0x2715: case 0x2716: o[0] = 'x'; return 1;
    case 0xBC: memcpy(o, "1/4", 3); return 3;
    case 0xBD: memcpy(o, "1/2", 3); return 3;
    case 0xBE: memcpy(o, "3/4", 3); return 3;
    case 0xB9: o[0] = '1'; return 1;
    case 0xB2: o[0] = '2'; return 1;
    case 0xB3: o[0] = '3'; return 1;
    case 0x401: o[0] = 'E'; return 1;
    case 0x451: o[0] = 'e'; return 1;
    }
    for (k = 0; k < 128; k++) if (mr_hi[k] == cp) { o[0] = (unsigned char)(0x80 + k); return 1; }
    if (cp >= 0x2070 && cp <= 0x2079) { o[0] = (unsigned char)('0' + cp - 0x2070); return 1; }
    if (cp >= 0x2080 && cp <= 0x2089) { o[0] = (unsigned char)('0' + cp - 0x2080); return 1; }
    if (cp >= 0x410 && cp <= 0x44F) return lettre_de(CYR, (int)((cp - 0x410) & 31), cp >= 0x430, o);
    if (cp >= 0x391 && cp <= 0x3A9) return lettre_de(GREC, (int)(cp - 0x391), 0, o);
    if (cp >= 0x3B1 && cp <= 0x3C9) return lettre_de(GREC, (int)(cp - 0x3B1), 1, o);
    if (cp >= 0x100 && cp < 0x180) {                    /* latin étendu : la lettre sans son signe */
        static const char T[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
        o[0] = (unsigned char)T[cp - 0x100]; return 1;
    }
    /* invisibles, pictogrammes, polices d'icônes : rien */
    if (cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) || cp == 0x2060 || cp == 0xFEFF ||
        (cp >= 0xFE00 && cp <= 0xFE0F) || cp >= 0x1F000 || (cp >= 0x2600 && cp <= 0x27BF) || (cp >= 0x2300 && cp <= 0x23FF) ||
        (cp >= 0x2B00 && cp <= 0x2BFF) || (cp >= 0x25A0 && cp <= 0x25FF) || (cp >= 0xE000 && cp <= 0xF8FF)) return 0;
    o[0] = '?';
    return 1;
}

/* Un caractère UTF-8 en *p (avance), recomposé avec un accent combinant */
static int suivant_mr(const char **pp, const char *fin, unsigned char *o, unsigned char *avant)
{
    const unsigned char *s = (const unsigned char *)*pp, *f = (const unsigned char *)fin;
    unsigned long cp = s[0];
    int k, l = s[0] < 0x80 ? 1 : (s[0] & 0xE0) == 0xC0 ? 2 : (s[0] & 0xF0) == 0xE0 ? 3 : (s[0] & 0xF8) == 0xF0 ? 4 : 1;
    if (l > 1) {
        if (s + l > f) { *pp = fin; return 0; }
        cp &= (unsigned long)(0xFF >> (l + 1));
        for (k = 1; k < l; k++) { if ((s[k] & 0xC0) != 0x80) { *pp = (const char *)s + 1; return 0; } cp = (cp << 6) | (s[k] & 63); }
    } else if (cp >= 0x80) { *pp = (const char *)s + 1; return 0; }
    *pp = (const char *)s + l;
    if (cp >= 0x300 && cp <= 0x36F) {                   /* « e » + accent : é */
        if (avant && *avant < 0x80)
            for (k = 0; k < (int)(sizeof mr_comp / sizeof mr_comp[0]); k++)
                if (mr_comp[k][0] == *avant && mr_comp[k][1] == cp) { *avant = (unsigned char)mr_comp[k][2]; break; }
        return 0;
    }
    return car_mr(cp, o);
}

size_t nav_mr(const char *u8, size_t n, unsigned char *out, size_t cap)
{
    const char *p = u8, *fin = u8 + n;
    size_t o = 0;
    while (p < fin && o + 5 < cap) o += (size_t)suivant_mr(&p, fin, out + o, o ? out + o - 1 : NULL);
    if (cap) out[o] = 0;
    return o;
}

/* --- Tableaux qui grandissent -------------------------------------------------- */

static int agrandir(NavDoc *d, void **p, long *cap, long besoin, size_t taille)
{
    long n = *cap ? *cap : 64;
    void *q;
    if (besoin <= *cap) return 1;
    while (n < besoin) n += n / 2 + 64;
    q = cv_mem_realloc(*p, (size_t)n * taille);
    if (!q) { d->memoire = 1; return 0; }
    *p = q; *cap = n;
    return 1;
}

long nav_pool(NavDoc *d, const char *s, size_t n)
{
    long a;
    if (!d->np) { if (!agrandir(d, (void **)&d->pool, &d->capp, 1, 1)) return 0; d->pool[0] = 0; d->np = 1; }
    if (!n) return 0;
    if (!agrandir(d, (void **)&d->pool, &d->capp, d->np + (long)n + 1, 1)) return 0;
    a = d->np;
    memcpy(d->pool + a, s, n);
    d->pool[a + (long)n] = 0;
    d->np += (long)n + 1;
    return a;
}

/* --- Lecture -------------------------------------------------------------------- */

#define PILE 200
typedef struct {
    unsigned char tag, aff;
    /* état à rendre à la fermeture */
    unsigned char style, niv, align, pre, retrait, citation, enligne, cache, flex, nette;
    unsigned char esp_bas;               /* espace après, en quarts de ligne */
    unsigned char fin;                   /* NO_FIN_... à poser à la fermeture, 0 : rien */
    unsigned char liste, enfants;        /* 1 puces, 2 numéros, 3 sans marque */
    unsigned char flotte;                /* 1 gauche, 2 droite : l'image qu'il contient flottera */
    short lien, num;                     /* num : liste, son dernier numéro ; <label>, son rang + 1 */
    short larg;                          /* largeur fixée par le style, en pixels */
    unsigned char fond, encre, peint;    /* couleurs à rendre ; peint : fond donné par <tr> à ses cases */
    long op;                             /* instruction ouvrante à compléter */
} Elem;

typedef struct {
    NavDoc *d;
    const NavCss *css;
    Elem e[PILE];
    NavNoeud nd[PILE];
    int s;                               /* sommet de la pile */
    int trop;                            /* éléments ouverts au-delà de PILE */
    /* état courant */
    unsigned char style, niv, align, pre, retrait, citation, enligne, cache, flex;
    unsigned char fond, encre;           /* numéros de couleur (NavDoc) */
    unsigned char fid;                   /* page de Firefox (extension/page.js) : déjà mise en place, les devinettes sont coupées */
    short lien;
    /* paragraphe */
    int nouveau, esp, vide, blanc, sep;  /* nouveau : un paragraphe est demandé ; vide : rien d'écrit dedans */
    short puce;
    int cellule;                         /* dans une case de tableau ou un groupe flottant */
    long dern_img; int texte_depuis;     /* suites d'images : rangées côte à côte */
    int form;
    const char *fin;                     /* fin de la page réduite */
    int suite_vignettes;
} Lecteur;

static NavOp *op(Lecteur *L, int o)
{
    NavDoc *d = L->d;
    NavOp *q;
    static NavOp perdu;
    if (!agrandir(d, (void **)&d->op, &d->capop, d->nop + 1, sizeof(NavOp))) return &perdu;
    q = &d->op[d->nop++];
    memset(q, 0, sizeof *q);
    q->op = (unsigned char)o;
    return q;
}

/* --- Couleurs --- */

static int couleur(NavDoc *d, unsigned long v)          /* son numéro ; plus de 255 : la plus proche */
{
    int k, m = 1; long dm = 0x7FFFFFFF;
    if (!d->ncoul) d->ncoul = 1;
    for (k = 1; k < d->ncoul; k++) {
        long a = (long)(d->coul[k] >> 16) - (long)(v >> 16), b = (long)(d->coul[k] >> 8 & 255) - (long)(v >> 8 & 255), c = (long)(d->coul[k] & 255) - (long)(v & 255), e = a * a + b * b + c * c;
        if (!e) return k;
        if (e < dm) { dm = e; m = k; }
    }
    if (d->ncoul == 256) return m;
    d->coul[d->ncoul] = v;
    return d->ncoul++;
}
static int att_couleur(NavDoc *d, const NavJeton *j, const char *nom)     /* « #336699 », « #369 », « navy » ; 0 : rien */
{
    static const struct { const char *n; unsigned long v; } N[] = { {"black",0}, {"white",0xFFFFFF}, {"red",0xFF0000}, {"green",0x008000}, {"blue",0x0000FF},
        {"yellow",0xFFFF00}, {"gray",0x808080}, {"grey",0x808080}, {"silver",0xC0C0C0}, {"navy",0x000080}, {"maroon",0x800000}, {"olive",0x808000}, {"purple",0x800080},
        {"teal",0x008080}, {"lime",0x00FF00}, {"aqua",0x00FFFF}, {"cyan",0x00FFFF}, {"fuchsia",0xFF00FF}, {"orange",0xFFA500} };
    char v[24];
    const char *p = v;
    unsigned long c = 0;
    int k, n = nav_att(j->att, j->att_fin, nom, v, sizeof v);
    if (n <= 0) return 0;
    for (k = 0; k < (int)(sizeof N / sizeof N[0]); k++) if (nav_egal(v, n, N[k].n)) return couleur(d, N[k].v);
    if (*p == '#') { p++; n--; }
    if (n != 6 && n != 3) return 0;
    for (k = 0; k < n; k++) {
        int h = p[k] | 32;
        if (h >= '0' && h <= '9') h -= '0'; else if (h >= 'a' && h <= 'f') h -= 'a' - 10; else return 0;
        c = n == 3 ? c << 8 | (unsigned long)(h * 17) : c << 4 | (unsigned long)h;
    }
    return couleur(d, c);
}
static int clarte(unsigned long v) { return (int)(((v >> 16) * 30 + (v >> 8 & 255) * 59 + (v & 255) * 11) / 100); }
/* L'encre du texte à venir, lisible sur le fond courant */
static int encre_vue(Lecteur *L)
{
    NavDoc *d = L->d;
    const int f = L->fond ? clarte(d->coul[L->fond]) : 255, e = L->encre ? clarte(d->coul[L->encre]) : L->lien ? 23 : 0;
    if (e - f >= 60 || f - e >= 60) return L->encre;
    if (f >= 128) return L->encre && L->lien ? 0 : L->encre ? couleur(d, 0) : 0;      /* fond clair : noir, ou bleu */
    return couleur(d, L->lien ? 0x99CCFFUL : 0xFFFFFFUL);
}

static void octet(Lecteur *L, const unsigned char *s, long n)
{
    NavDoc *d = L->d;
    if (!agrandir(d, (void **)&d->t, &d->cap, d->n + n + 1, 1)) return;
    memcpy(d->t + d->n, s, (size_t)n);
    d->n += n;
}

/* Un nouveau paragraphe est demandé ; il ne sera posé que s'il a un contenu */
static void par(Lecteur *L, int esp)
{
    if (L->enligne) { if (!L->sep) L->sep = 1; return; }       /* menu en ligne : un simple blanc */
    L->nouveau = 1;
    if (esp > L->esp) L->esp = esp;
    L->blanc = 0;
}

static void poser_par(Lecteur *L)
{
    NavDoc *d = L->d;
    NavOp *q;
    if (!L->nouveau) return;
    if (d->nop >= 4) {                                  /* bandeau défilant : le même texte répété n'est gardé qu'une fois */
        const NavOp *o = &d->op[d->nop - 4];
        if (o[0].op == NO_BLOC && o[1].op == NO_TEXTE && o[2].op == NO_BLOC && o[3].op == NO_TEXTE && o[1].y == o[3].y && o[3].y >= 16 &&
            o[1].lien == o[3].lien && !memcmp(d->t + o[1].x, d->t + o[3].x, (size_t)o[3].y)) { d->n = o[3].x; d->nop -= 2; }
    }
    if (d->n && d->t[d->n - 1] != '\r') octet(L, (const unsigned char *)"\r", 1);
    q = op(L, NO_BLOC);
    q->a = L->align ? L->align : AL_G;
    q->b = L->retrait;
    q->c = (unsigned char)(L->pre ? BL_PRE : 0);
    q->d = L->puce;
    q->x = L->esp;
    q->y = L->citation;
    if (L->puce && (L->fond || L->encre)) { short l = L->lien; L->lien = 0; q->lien = (short)encre_vue(L); L->lien = l; }
    L->nouveau = 0; L->esp = 0; L->puce = 0; L->vide = 1; L->blanc = 0; L->sep = 0;
}

/* Texte MacRoman, dans le style courant (même style : le morceau s'allonge) */
static void morceau(Lecteur *L, const unsigned char *s, long n)
{
    NavDoc *d = L->d;
    NavOp *q = d->nop ? &d->op[d->nop - 1] : NULL;
    const int e = L->fond || L->encre ? encre_vue(L) : 0;
    long a = d->n;
    octet(L, s, n);
    if (d->memoire) return;
    if (q && q->op == NO_TEXTE && q->a == L->style && q->b == L->niv && q->lien == L->lien && q->c == e && q->d == L->fond && q->x + q->y == a) { q->y += n; }
    else { q = op(L, NO_TEXTE); q->a = L->style; q->b = L->niv; q->lien = L->lien; q->c = (unsigned char)e; q->d = L->fond; q->x = a; q->y = n; }
}

/* Avant un contenu : paragraphe posé, blanc ou séparateur de menu écrit */
static void avant(Lecteur *L)
{
    poser_par(L);
    if (!L->vide) {
        if (L->sep >= 2) {
            short l = L->lien; unsigned char st = L->style;
            L->lien = 0; L->style = 0;
            morceau(L, (const unsigned char *)" \xE1 ", 3);      /* « · » entre deux entrées de menu */
            L->lien = l; L->style = st;
        } else if (L->sep || L->blanc) {
            /* le blanc avant un lien n'est pas souligné : il va avec ce qui précède */
            const NavOp *q = L->d->nop ? &L->d->op[L->d->nop - 1] : NULL;
            short l = L->lien;
            if (l && !(q && q->op == NO_TEXTE && q->lien == l)) L->lien = 0;
            morceau(L, (const unsigned char *)" ", 1);
            L->lien = l;
        }
    }
    L->sep = 0; L->blanc = 0; L->vide = 0;
}

static void texte(Lecteur *L, const char *s, const char *f)
{
    unsigned char m[256];
    int n = 0;
    if (L->cache) return;
    if (L->pre) {
        while (s < f) {
            unsigned long cp; int e; char u[4]; const char *q; int k;
            if (L->nouveau && (*s == '\n' || *s == '\r')) {      /* la première fin de ligne d'un <pre> ne compte pas */
                if (*s == '\r' && s + 1 < f && s[1] == '\n') s++;
                s++;
            }
            if (s >= f) break;
            poser_par(L);
            if (*s == '\n' || *s == '\r') {
                if (*s == '\r' && s + 1 < f && s[1] == '\n') s++;
                s++;
                if (n) { morceau(L, m, n); n = 0; }
                op(L, NO_BR); octet(L, (const unsigned char *)"\r", 1);
                continue;
            }
            if (*s == '\t') { memcpy(m + n, "    ", 4); n += 4; s++; }
            else if (*s == '&' && (e = nav_entite(s, f, &cp)) > 0) { k = nav_utf8(cp, u); q = u; s += e; n += suivant_mr(&q, u + k, m + n, NULL); }
            else n += suivant_mr(&s, f, m + n, n ? m + n - 1 : NULL);
            L->vide = 0; L->texte_depuis = 1;
            if (n > 240) { morceau(L, m, n); n = 0; }
        }
        if (n) morceau(L, m, n);
        return;
    }
    while (s < f) {
        unsigned char o[6];
        int k;
        if (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t' || *s == '\f') {
            while (s < f && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t' || *s == '\f')) s++;
            if (n) { morceau(L, m, n); n = 0; }
            if (!L->nouveau && !L->vide) L->blanc = 1;
            continue;
        }
        if (*s == '&') {
            unsigned long cp; int e = nav_entite(s, f, &cp);
            if (e > 0) {
                char u[4]; const char *q = u; int l = nav_utf8(cp, u);
                s += e;
                k = suivant_mr(&q, u + l, o, n ? m + n - 1 : NULL);
            } else { o[0] = '&'; k = 1; s++; }
        } else k = suivant_mr(&s, f, o, n ? m + n - 1 : NULL);
        if (!k) continue;
        if (!n) {
            if (o[0] == 0xCA && (L->nouveau || L->vide)) continue;   /* &nbsp; seul en tête : pas une ligne */
            avant(L);
        }
        memcpy(m + n, o, (size_t)k); n += k;
        L->texte_depuis = 1; L->suite_vignettes = 0;
        if (n > 240) { morceau(L, m, n); n = 0; }
    }
    if (n) morceau(L, m, n);
}

/* --- Coups d'oeil en avant ---------------------------------------------------------- */

/* Contenu de l'élément qui commence après p (jusqu'à sa fermeture, max octets) :
 * lettres, images, titres ou paragraphes, liens, entrées de liste, champs */
typedef struct { long lettres, img, blocs, liens, li, champs, larg_img, sous_listes; int entier; } Coup;
static void coup_oeil(const Lecteur *L, const char *p, int tag, long max, Coup *c)
{
    NavJeton j;
    int prof = 1, g;
    memset(c, 0, sizeof *c);
    nav_jetons(&j, p, (size_t)(L->fin - p > max ? max : L->fin - p));
    while ((g = nav_jeton(&j)) != NJ_FIN) {
        if (g == NJ_TEXTE) {
            const char *q;
            for (q = j.txt; q < j.txt_fin; q++) if (*q != ' ' && *q != '\n') c->lettres++;
        } else if (j.tag == tag) {
            if (g == NJ_OUVRE) { prof++; if (tag == T_UL || tag == T_OL) c->sous_listes++; }
            else if (--prof == 0) { c->entier = 1; return; }
        }
        if (g == NJ_OUVRE) switch (j.tag) {
        case T_IMG: {
            int w = nav_att_nombre(j.att, j.att_fin, "width", NULL);
            c->img++;
            if (w > c->larg_img) c->larg_img = w;
            break;
        }
        case T_H1: case T_H2: case T_H3: case T_H4: case T_P: case T_TABLE: case T_BLOCKQUOTE: case T_PRE: c->blocs++; break;
        case T_A: c->liens++; break;
        case T_LI: c->li++; break;
        case T_INPUT: case T_SELECT: case T_TEXTAREA: case T_BUTTON: c->champs++; break;
        }
    }
}

/* Une liste qui n'est qu'un menu : entrées courtes, sans images ni paragraphes */
static int est_menu(const Lecteur *L, const char *p, int tag)
{
    Coup c;
    coup_oeil(L, p, tag, 12000, &c);
    if (c.img > 1 || c.blocs || !c.li) return 0;
    return c.li == 1 ? c.lettres < 40 : c.lettres / c.li <= 32;
}

/* --- Pile ---------------------------------------------------------------------------- */

static void rendre(Lecteur *L, const Elem *e)
{
    L->style = e->style; L->niv = e->niv; L->align = e->align; L->pre = e->pre; L->retrait = e->retrait;
    L->citation = e->citation; L->cache = e->cache; L->flex = e->flex; L->lien = e->lien; L->fond = e->fond; L->encre = e->encre;
    if (L->enligne && !e->enligne) { L->enligne = 0; L->sep = 0; L->nouveau = 1; }
    L->enligne = e->enligne;
}

/* Ferme l'élément du sommet */
static void depiler(Lecteur *L)
{
    Elem *e = &L->e[L->s];
    int cache = L->cache;
    if (e->fin && !cache) {
        NavOp *q;
        if (e->fin == NO_FIN_CASE || e->fin == NO_FIN_FLOT) L->cellule--;
        q = op(L, e->fin);
        (void)q;
        if (e->op < L->d->nop) L->d->op[e->op].x = L->d->nop - 1;
        L->nouveau = 1; L->esp = 0; L->puce = 0;
    }
    if (e->aff == AFF_BLOC && !cache) par(L, e->esp_bas);
    if (e->nette && !cache) { op(L, NO_NET); L->nouveau = 1; }
    if (e->tag == T_FORM) L->form = e->num - 1;         /* un formulaire dans un autre (pages de Firefox) : retour au premier */
    if (e->tag == T_LABEL && e->num) { NavEtiq *q = &L->d->etiq[e->num - 1]; q->t1 = L->d->n; q->i1 = L->d->ni; q->chfin = (short)L->d->nc; }
    rendre(L, e);
    L->s--;
}

/* Barrière : une fermeture ne traverse pas une case ou un tableau */
static int barriere(int t) { return t == T_TD || t == T_TH || t == T_TABLE || t == T_CAPTION; }

static void fermer(Lecteur *L, int tag, unsigned long h)
{
    int k;
    if (L->trop) { L->trop--; return; }
    for (k = L->s; k > 0; k--) {
        if (tag ? L->e[k].tag == tag : (!L->e[k].tag && L->nd[k].tag == h)) break;
        if (barriere(L->e[k].tag) && tag != T_TABLE && tag != T_TR && tag != T_TBODY && tag != T_THEAD && tag != T_TFOOT) return;
        if (L->e[k].tag == T_TABLE) return;
    }
    if (k <= 0) { if (tag == T_P) par(L, 3); return; }
    while (L->s >= k) depiler(L);
}

/* Fermetures sous-entendues avant l'ouverture de tag */
static void sous_entendu(Lecteur *L, int tag)
{
    int k;
    if (tag == T_LI || tag == T_DT || tag == T_DD || tag == T_OPTION) {
        for (k = L->s; k > 0; k--) {
            int t = L->e[k].tag;
            if ((tag == T_LI && t == T_LI) || (tag != T_LI && (t == T_DT || t == T_DD))) { while (L->s >= k) depiler(L); break; }
            if (t == T_UL || t == T_OL || t == T_DL || t == T_MENU || barriere(t)) break;
        }
        return;
    }
    if (tag == T_TR || tag == T_TBODY || tag == T_THEAD || tag == T_TFOOT) {
        for (k = L->s; k > 0 && L->e[k].tag != T_TABLE; k--)
            if (L->e[k].tag == T_TR || (tag != T_TR && (L->e[k].tag == T_TBODY || L->e[k].tag == T_THEAD))) { while (L->s >= k) depiler(L); break; }
        return;
    }
    if (tag == T_TD || tag == T_TH) {
        for (k = L->s; k > 0 && L->e[k].tag != T_TABLE; k--)
            if (L->e[k].tag == T_TD || L->e[k].tag == T_TH) { while (L->s >= k) depiler(L); break; }
        return;
    }
    if (nav_balise_props(tag) & TB_BLOC)                /* un bloc ferme le <p> resté ouvert */
        for (k = L->s; k > 0; k--) {
            int t = L->e[k].tag;
            if (t == T_P) { while (L->s >= k) depiler(L); break; }
            if (nav_balise_props(t) & TB_BLOC) break;
        }
}

/* --- Images ----------------------------------------------------------------------------- */

static int finit_image(const char *u)
{
    size_t n = strcspn(u, "?#");
    static const char *const E[] = { ".jpg", ".jpeg", ".png", ".gif", ".webp", ".tif", ".tiff" };
    int k;
    for (k = 0; k < 7; k++) { size_t l = strlen(E[k]); if (n > l && nav_egal(u + n - l, (int)l, E[k])) return 1; }
    return 0;
}
static int contient_n(const char *s, int n, const char *mot)
{
    int l = (int)strlen(mot);
    for (; n >= l; s++, n--) if (nav_egal(s, l, mot)) return 1;
    return 0;
}
static int contient(const char *s, const char *mot) { return contient_n(s, (int)strlen(s), mot); }

static void image(Lecteur *L, const NavJeton *j, const NavStyle *st)
{
    NavDoc *d = L->d;
    char v[NAV_URL];
    const char *a = j->att, *f = j->att_fin;
    NavImg im;
    NavOp *q;
    int place = IM_CENTRE, k, pc, flot = 0, n, cote = 0;
    const char *u;
    if (L->cache || d->ni > 3000) return;
    memset(&im, 0, sizeof im);
    n = nav_att_nombre(a, f, "width", &pc);  if (n > 0) { if (pc) im.lcss = (short)-(n > 100 ? 100 : n); else im.w = (short)(n > 30000 ? 30000 : n); }
    n = nav_att_nombre(a, f, "height", &pc); if (n > 0 && !pc) im.h = (short)(n > 30000 ? 30000 : n);
    if ((im.w && im.w <= 3) || (im.h && im.h <= 3)) return;             /* pixels espions, cales */
    if ((n = nav_att(a, f, "src", v, sizeof v)) > 0) im.src = nav_pool(d, v, (size_t)n);
    if (im.src) {                                                       /* dessins vectoriels : pas lus (« Plan.svg.png » : une image) */
        const char *s = d->pool + im.src; size_t l = strcspn(s, "?#");
        if (!L->fid && l > 4 && nav_egal(s + l - 4, 4, ".svg")) im.src = 0;          /* Firefox, lui, les rend en PNG */
    }
    if (nav_att(a, f, "data-g", v, sizeof v) > 0) im.grande = nav_pool(d, v, strlen(v));
    n = nav_att(a, f, "alt", v, sizeof v);
    if (n > 0) im.alt = nav_pool(d, v, (size_t)n);
    if (st->v[P_LARG]) im.lcss = st->v[P_LARG];
    else if (st->v[P_MAXL] > 0 && st->v[P_MAXL] < 800) im.lcss = st->v[P_MAXL];
    im.lien = L->lien;
    u = L->lien ? d->pool + d->lien[L->lien] : "";          /* après les nav_pool : la réserve a pu bouger */

    /* petits dessins (icônes, flèches) : le mot plutôt que l'image, et seulement s'il sert */
    if ((!L->fid && im.w && im.w <= 32 && (!im.h || im.h <= 32)) || (im.lcss > 0 && im.lcss <= 32) || !im.src) {
        if (n > 0 && n < 15 && L->lien && !L->texte_depuis) texte(L, v, v + n);    /* « Suivant », pas « Drapeau de... » */
        else if (!im.src && n > 0 && n < 120) texte(L, v, v + n);
        return;
    }
    if (nav_att(a, f, "align", v, 20) > 0) { if (nav_egal(v, (int)strlen(v), "left")) flot = 1; else if (nav_egal(v, (int)strlen(v), "right")) flot = 2; }
    if (st->v[P_FLOT] == FLOT_G) flot = 1; else if (st->v[P_FLOT] == FLOT_D) flot = 2;
    if (!flot && !L->cellule) for (k = L->s; k > 0 && k > L->s - 3 && !flot; k--)   /* seule dans un parent flottant */
        flot = L->e[k].flotte;

    if (L->fid) place = flot == 1 ? IM_GAUCHE : flot ? IM_DROITE : IM_LIGNE;      /* sa place est déjà dite */
    else if (L->enligne) place = IM_LOGO;
    else if (flot) place = flot == 1 ? IM_GAUCHE : IM_DROITE;
    else if (L->lien && !finit_image(u) && !contient(u, "file:") && !contient(u, "fichier:")) {
        /* image dans un lien : le logo du site, ou la vignette d'un article */
        char c[300];
        if (nav_att(a, f, "class", c, sizeof c) < 0) c[0] = 0;
        if (!strcmp(u, "/") || contient(c, "logo") || contient(im.src ? d->pool + im.src : "", "logo")) place = IM_LOGO;
        else place = IM_VIGNETTE;
    } else if (im.w && im.w < 200 && im.h && im.h < 120) place = IM_LIGNE;
    if (L->cellule && (place == IM_VIGNETTE || place == IM_CENTRE)) place = IM_LIGNE;

    /* image d'un <label>, juste après sa case : côte à côte, à la suite de la précédente, à la taille prévue */
    if (d->nop && d->op[d->nop - 1].op == NO_CHAMP && (d->ch[d->op[d->nop - 1].x].genre == CH_CASE || d->ch[d->op[d->nop - 1].x].genre == CH_RADIO)) {
        for (k = L->s; k > 0 && L->e[k].tag != T_LABEL; k--) ;
        if (k > 0) {
            NavOp *z = &d->op[d->nop - 1];
            short l = 160;
            for (k = L->s; k > 0 && k > L->s - 4; k--) if (L->e[k].larg >= 24) { l = L->e[k].larg; break; }
            if (l < 140) l = 140;                       /* il faut y reconnaître quelque chose */
            if (im.lcss <= 0 || im.lcss > l) im.lcss = l;
            place = IM_LIGNE; cote = 1; L->blanc = 0;
            if (d->nop >= 3 && z[-1].op == NO_BLOC && z[-2].op == NO_IMAGE && z[-2].b) { z[-1] = *z; d->nop--; }
        }
    }

    /* deux images de suite, rien entre elles : côte à côte, en petit */
    if ((place == IM_CENTRE || place == IM_VIGNETTE) && L->dern_img >= 0 && !L->texte_depuis) {
        NavOp *pr = &d->op[L->dern_img];
        if (pr->a == IM_VIGNETTE || pr->a == IM_CENTRE || pr->a == IM_GRILLE) {
            pr->a = IM_GRILLE; place = IM_GRILLE;
            if (L->nouveau) { L->nouveau = 0; L->blanc = 1; }
        }
    }
    if (!L->fid && d->ni && !strcmp(d->pool + d->img[d->ni - 1].src, d->pool + im.src)) return;      /* la même deux fois de suite (chargement différé et <noscript>) */
    if (!agrandir(d, (void **)&d->img, &d->capi, d->ni + 1, sizeof(NavImg))) return;
    d->img[d->ni] = im;
    if (place == IM_VIGNETTE && !L->nouveau) { L->nouveau = 1; }
    if (place == IM_CENTRE) par(L, 2);
    if (place == IM_GAUCHE || place == IM_DROITE || place == IM_VIGNETTE) { if (L->nouveau) poser_par(L); }
    else avant(L);
    q = op(L, NO_IMAGE);
    q->a = (unsigned char)place; q->b = (unsigned char)cote; q->c = L->fond; q->lien = L->lien; q->x = d->ni++;
    L->dern_img = d->nop - 1; L->texte_depuis = 0;
    if (place == IM_CENTRE) { L->nouveau = 1; L->esp = 2; }
}

/* --- Formulaires ------------------------------------------------------------------------------ */

static long att_pool(Lecteur *L, const NavJeton *j, const char *nom, long absent)
{
    char v[NAV_URL * 2];
    int n = nav_att(j->att, j->att_fin, nom, v, sizeof v);
    if (n < 0) return absent;
    return n ? nav_pool(L->d, v, (size_t)n) : 0;
}

static NavChamp *champ(Lecteur *L, int genre, const NavJeton *j)
{
    NavDoc *d = L->d;
    NavChamp *c;
    if (d->nc > 2000 || !agrandir(d, (void **)&d->ch, &d->capc, d->nc + 1, sizeof(NavChamp))) return NULL;
    c = &d->ch[d->nc];
    memset(c, 0, sizeof *c);
    c->genre = (unsigned char)genre;
    c->form = (short)L->form;
    c->nom = att_pool(L, j, "name", 0);
    c->valeur = -1;
    c->id = L->nd[L->s + 1].id;
    c->inactif = nav_att(j->att, j->att_fin, "disabled", NULL, 0) >= 0;
    if (genre != CH_CACHE) {
        avant(L);
        { NavOp *q = op(L, NO_CHAMP); q->x = d->nc; q->c = L->fond; }
        L->texte_depuis = 1;
    }
    d->nc++;
    return &d->ch[d->nc - 1];
}

static void entree(Lecteur *L, const NavJeton *j)
{
    char t[20];
    NavChamp *c;
    int n;
    if (nav_att(j->att, j->att_fin, "type", t, sizeof t) <= 0) strcpy(t, "text");
    n = (int)strlen(t);
    if (nav_egal(t, n, "hidden")) { c = champ(L, CH_CACHE, j); if (c) c->valeur = c->valeur0 = att_pool(L, j, "value", 0); return; }
    if (L->cache) {                                     /* caché par le style : envoyé quand même, comme le fait un navigateur */
        const int boite = nav_egal(t, n, "checkbox") || nav_egal(t, n, "radio");
        if (L->form < 0 || nav_egal(t, n, "submit") || nav_egal(t, n, "image") || nav_egal(t, n, "reset") || nav_egal(t, n, "button") || nav_egal(t, n, "file") ||
            (boite && nav_att(j->att, j->att_fin, "checked", NULL, 0) < 0)) return;
        c = champ(L, CH_CACHE, j);
        if (!c) return;
        c->valeur = att_pool(L, j, "value", boite ? -1 : 0);
        if (c->valeur < 0) c->valeur = nav_pool(L->d, "on", 2);
        c->valeur0 = c->valeur;
        return;
    }
    if (nav_egal(t, n, "submit") || nav_egal(t, n, "image") || nav_egal(t, n, "reset")) {
        if (L->form < 0) return;
        c = champ(L, nav_egal(t, n, "reset") ? CH_EFFACE : CH_BOUTON, j);
        if (!c) return;
        c->valeur = c->valeur0 = att_pool(L, j, "value", -1);
        c->indice = c->valeur > 0 ? c->valeur : att_pool(L, j, "alt", 0);
        if (c->indice <= 0) c->indice = att_pool(L, j, "aria-label", 0);
        return;
    }
    if (L->form < 0) return;                            /* hors formulaire : ne sert qu'à JavaScript */
    if (nav_egal(t, n, "checkbox") || nav_egal(t, n, "radio")) {
        c = champ(L, nav_egal(t, n, "radio") ? CH_RADIO : CH_CASE, j);
        if (!c) return;
        c->valeur = c->valeur0 = att_pool(L, j, "value", -1);
        c->coche = c->coche0 = nav_att(j->att, j->att_fin, "checked", NULL, 0) >= 0;
        L->blanc = 1;
        return;
    }
    if (nav_egal(t, n, "button") || nav_egal(t, n, "file") || nav_egal(t, n, "color") || nav_egal(t, n, "range")) return;
    c = champ(L, nav_egal(t, n, "password") ? CH_SECRET : CH_TEXTE, j);
    if (!c) return;
    c->valeur = c->valeur0 = att_pool(L, j, "value", 0);
    c->indice = att_pool(L, j, "placeholder", 0);
    n = nav_att_nombre(j->att, j->att_fin, "size", NULL);
    c->taille = (short)(n > 0 && n < 200 ? n : 24);
    L->blanc = 1;
}

/* Case (ou bouton radio) que le style cache parce que son <label>, une image ou un dessin,
 * en tient lieu : on montre la vraie. Sans nom, elle ne sert qu'à ouvrir un menu : non. */
static int case_doublee(const Lecteur *L, const NavJeton *j)
{
    char t[20], v[200], w[200];
    NavJeton s;
    int n, k, g;
    if (L->form < 0 || (n = nav_att(j->att, j->att_fin, "type", t, sizeof t)) <= 0) return 0;
    if ((!nav_egal(t, n, "checkbox") && !nav_egal(t, n, "radio")) || nav_att(j->att, j->att_fin, "name", v, sizeof v) <= 0) return 0;
    for (k = L->s; k > 0; k--) if (L->e[k].tag == T_LABEL) return 1;
    if (nav_att(j->att, j->att_fin, "id", v, sizeof v) <= 0) return 0;
    nav_jetons(&s, j->p, (size_t)(L->fin - j->p > 3000 ? 3000 : L->fin - j->p));
    while ((g = nav_jeton(&s)) != NJ_FIN)
        if (g == NJ_OUVRE && s.tag == T_LABEL && nav_att(s.att, s.att_fin, "for", w, sizeof w) > 0 && !strcmp(v, w)) return 1;
    return 0;
}

/* <select> : lu d'un trait jusqu'à </select> */
static void liste(Lecteur *L, NavJeton *j)
{
    NavJeton s = *j;
    NavChamp *c = NULL;
    NavDoc *d = L->d;
    int g, dans = 0, choix = -1, n = 0;
    char val[600], tx[300];
    size_t tn = 0;
    long debut = 0, avant_np;
    int a_val = 0;
    if (!L->cache && L->form >= 0) c = champ(L, CH_LISTE, j);
    for (;;) {
        g = nav_jeton(j);
        if (g == NJ_TEXTE && dans && tn < sizeof tx - 1) {
            size_t k = nav_decoder(j->txt, (size_t)(j->txt_fin - j->txt), tx + tn, sizeof tx - tn);
            tn += k;
        }
        if (g == NJ_FIN || (g == NJ_FERME && (j->tag == T_SELECT || j->tag == T_OPTION)) || (g == NJ_OUVRE && (j->tag == T_OPTION || j->tag == T_OPTGROUP))) {
            if (dans && c && n < 3000) {                 /* option finie : « texte\0valeur\0 » */
                while (tn && (tx[tn - 1] == ' ' || tx[tn - 1] == '\n')) tn--;
                tx[tn] = 0;
                avant_np = d->np;
                if (!nav_pool(d, tn ? tx : " ", tn ? tn : 1)) break;
                if (!debut) debut = avant_np;
                if (a_val && !val[0]) { if (nav_pool(d, " ", 1)) { d->pool[d->np - 2] = 0; d->np--; } }  /* valeur vide : « \0 » */
                else nav_pool(d, a_val ? val : (tn ? tx : " "), a_val ? strlen(val) : (tn ? tn : 1));
                n++;
            }
            dans = 0;
        }
        if (g == NJ_FIN || (g == NJ_FERME && j->tag == T_SELECT)) break;
        if (g == NJ_OUVRE && (j->tag == T_SELECT || j->tag == T_TEXTAREA || j->tag == T_FORM)) { *j = s; break; }  /* jamais refermé */
        if (g == NJ_OUVRE && j->tag == T_OPTION) {
            a_val = nav_att(j->att, j->att_fin, "value", val, sizeof val) >= 0;
            if (nav_att(j->att, j->att_fin, "selected", NULL, 0) >= 0) choix = n;
            dans = 1; tn = 0;
        }
    }
    if (c) {
        c = &d->ch[d->nc - 1];
        c->options = debut; c->nopt = (short)n;
        c->choix = c->choix0 = (short)(choix >= 0 && choix < n ? choix : 0);
        if (!n) c->inactif = 1;
    }
    L->blanc = 1;
}

/* <button> : son texte devient le titre d'un vrai bouton. Sans formulaire (ou
 * type="button"), il ne sert qu'à JavaScript : on ne le montre pas. */
static void bouton(Lecteur *L, NavJeton *j)
{
    char ty[20], tx[120], lab[80];
    size_t n = 0;
    NavJeton s = *j;
    int g, utile;
    NavChamp *c;
    if (nav_att(j->att, j->att_fin, "type", ty, sizeof ty) <= 0) strcpy(ty, "submit");
    if (nav_att(j->att, j->att_fin, "aria-label", lab, sizeof lab) <= 0 && nav_att(j->att, j->att_fin, "title", lab, sizeof lab) <= 0) lab[0] = 0;
    utile = !L->cache && L->form >= 0 && !nav_egal(ty, (int)strlen(ty), "button");
    for (;;) {
        g = nav_jeton(j);
        if (g == NJ_FIN) { *j = s; return; }
        if (g == NJ_FERME && j->tag == T_BUTTON) break;
        if (g == NJ_OUVRE && (j->tag == T_BUTTON || j->tag == T_FORM)) { *j = s; return; }
        if (g == NJ_TEXTE && n < sizeof tx - 8) n += nav_decoder(j->txt, (size_t)(j->txt_fin - j->txt), tx + n, sizeof tx - n);
    }
    if (!utile) return;
    while (n && tx[n - 1] == ' ') n--;
    tx[n] = 0;
    c = champ(L, nav_egal(ty, (int)strlen(ty), "reset") ? CH_EFFACE : CH_BOUTON, &s);
    if (!c) return;
    c->valeur = c->valeur0 = att_pool(L, &s, "value", -1);
    c->indice = n ? nav_pool(L->d, tx[0] == ' ' ? tx + 1 : tx, tx[0] == ' ' ? n - 1 : n) : lab[0] ? nav_pool(L->d, lab, strlen(lab)) : 0;
}

/* --- Ouverture ---------------------------------------------------------------------------------- */

/* Bandeaux de cookies, texte pour lecteurs d'écran : reconnus à leur classe */
static int bruit(const char *c, int n)
{
    static const char *const M[] = { "cookie-banner","cookie-consent","cookie-notice","cookie-bar","cookiebar","cc-window",
        "cc-banner","onetrust","didomi","gdpr","consent-banner","sr-only","visually-hidden","visuallyhidden","screen-reader-text",
        "screen-reader-only","skip-link","skip-to-content","mw-editsection","noprint-ads","advertisement","mw-jump-link", NULL };
    int k, i;
    for (k = 0; M[k]; k++) {
        int l = (int)strlen(M[k]);
        for (i = 0; i + l <= n; i++) if ((i == 0 || c[i - 1] == ' ' || c[i - 1] == '-' || c[i - 1] == '_') && nav_egal(c + i, l, M[k])) return 1;
    }
    return 0;
}

static void ouvrir(Lecteur *L, NavJeton *j)
{
    const int t = j->tag, props = nav_balise_props(t);
    NavDoc *d = L->d;
    NavStyle st;
    Elem *e;
    NavNoeud *nd;
    const char *a, *nom, *val, *cls = NULL, *sty = NULL, *role = NULL;
    int nn, vn, cn = 0, sn = 0, rn = 0, cache = 0, aff, bloc, k, absolu;

    sous_entendu(L, t);
    if (L->s + 1 >= PILE) { if (!(props & TB_VIDE)) L->trop++; return; }

    /* --- le noeud, pour les sélecteurs --- */
    nd = &L->nd[L->s + 1];
    nd->tag = nav_empreinte(j->nom, (size_t)j->nom_n);
    nd->id = 0; nd->ncls = 0; nd->att = j->att; nd->att_fin = j->att_fin;
    nd->rang = (short)(L->e[L->s].enfants < 200 ? ++L->e[L->s].enfants : 200);
    for (a = j->att; nav_att_suivant(&a, j->att_fin, &nom, &nn, &val, &vn);) {
        if (nn == 5 && nav_egal(nom, 5, "class")) {
            const char *p = val, *f = val + vn;
            cls = val; cn = vn;
            while (p < f && nd->ncls < NAV_CLASSES) {
                const char *q;
                while (p < f && *p <= ' ') p++;
                q = p;
                while (p < f && *p > ' ') p++;
                if (p > q) nd->cls[nd->ncls++] = nav_empreinte(q, (size_t)(p - q));
            }
        } else if (nn == 2 && nav_egal(nom, 2, "id")) {
            nd->id = nav_empreinte(val, (size_t)vn);
            if (vn && !L->cache && d->na < 20000 && agrandir(d, (void **)&d->anc, &d->capa, d->na + 1, sizeof(NavAncre))) { d->anc[d->na].h = nd->id; d->anc[d->na++].op = d->nop; }
        } else if (nav_egal(nom, nn, "style")) { sty = val; sn = vn; }
        else if (nav_egal(nom, nn, "role")) { role = val; rn = vn; }
        else if (nav_egal(nom, nn, "hidden")) cache = 1;
        else if (nav_egal(nom, nn, "aria-hidden") && nav_egal(val, vn, "true") && (t == T_SPAN || t == T_I || t == T_B || t == T_EM)) cache = 1;
        else if (t == T_A && nav_egal(nom, nn, "name") && vn && d->na < 20000 && agrandir(d, (void **)&d->anc, &d->capa, d->na + 1, sizeof(NavAncre))) {
            d->anc[d->na].h = nav_empreinte(val, (size_t)vn); d->anc[d->na++].op = d->nop;
        }
    }
    if (L->cache) memset(&st, 0, sizeof st);
    else nav_css_style(L->css, L->nd, L->s + 1, sty, (size_t)sn, &st);

    /* --- caché ? --- */
    aff = st.v[P_AFF];
    absolu = st.v[P_POS] == POS_ABSOLUE || st.v[P_POS] == POS_FIXE;
    if (aff == AFF_RIEN || st.v[P_VIS] == 1) cache = 1;
    if (absolu && (st.v[P_COUPE] == 1 || (st.v[P_LARG] == 1 && st.v[P_HAUT] == 1))) cache = 1;      /* lecteurs d'écran */
    if (st.v[P_POS] == POS_FIXE && t != T_HEADER && t != T_NAV && t != T_MAIN && t != T_BODY && t != T_HTML && t != T_ARTICLE) cache = 1;  /* bandeaux collés à l'écran */
    if (cls && t != T_BODY && t != T_HTML && t != T_MAIN && bruit(cls, cn)) cache = 1;
    if (t == T_BODY || t == T_HTML || t == T_MAIN) cache = 0;

    /* --- éléments sans contenu --- */
    if (props & TB_VIDE || t == T_IMG) {
        if (L->cache || (cache && t != T_INPUT)) return;
        switch (t) {
        case T_BR:
            if (st.v[P_NET] == 2 || nav_att(j->att, j->att_fin, "clear", NULL, 0) >= 0) { if (!L->enligne) { L->nouveau = 1; op(L, NO_NET); } }
            else if (L->nouveau) { if (!L->vide || L->d->nop) L->esp = L->esp < 4 ? L->esp + 2 : 4; }
            else if (L->enligne) L->sep = L->sep ? L->sep : 1;
            else { op(L, NO_BR); octet(L, (const unsigned char *)"\r", 1); L->blanc = 0; L->vide = 1; L->sep = 0; }
            break;
        case T_HR: if (!L->enligne) { L->nouveau = 1; op(L, NO_TRAIT); L->esp = 0; } break;
        case T_IMG: image(L, j, &st); break;
        case T_INPUT: if (cache && !case_doublee(L, j)) { unsigned char c0 = L->cache; L->cache = 1; entree(L, j); L->cache = c0; } else entree(L, j); break;
        case T_AREA: {                              /* image cliquable par zones : ses zones deviennent un menu */
            char u[NAV_URL], v[120];
            int n = nav_att(j->att, j->att_fin, "href", u, sizeof u), m = nav_att(j->att, j->att_fin, "alt", v, sizeof v);
            if (m <= 0) m = nav_att(j->att, j->att_fin, "title", v, sizeof v);
            if (n > 0 && m > 0 && d->nl < 30000 && !nav_egal(u, n < 11 ? n : 11, "javascript:")) {
                if (!d->nl) { if (!agrandir(d, (void **)&d->lien, &d->capl, 1, sizeof(long))) return; d->lien[0] = 0; d->nl = 1; }
                if (!agrandir(d, (void **)&d->lien, &d->capl, d->nl + 1, sizeof(long))) return;
                d->lien[d->nl] = nav_pool(d, u, (size_t)n);
                L->sep = 2; L->lien = (short)d->nl++;
                texte(L, v, v + m);
                L->lien = 0;
            }
            break;
        }
        case T_WBR: break;
        }
        return;
    }
    if (t == T_SELECT) { unsigned char c0 = L->cache; if (cache) L->cache = 1; liste(L, j); L->cache = c0; return; }
    if (t == T_BUTTON) { unsigned char c0 = L->cache; if (cache) L->cache = 1; bouton(L, j); L->cache = c0; return; }
    if (t == T_TEXTAREA) {
        NavChamp *c = L->cache || cache || L->form < 0 ? NULL : champ(L, CH_ZONE, j);
        if (c) {
            c->taille = (short)nav_att_nombre(j->att, j->att_fin, "cols", NULL); if (c->taille <= 0) c->taille = 40;
            c->rangs = (short)nav_att_nombre(j->att, j->att_fin, "rows", NULL); if (c->rangs <= 0) c->rangs = 4;
            if (c->rangs > 16) c->rangs = 16;
            c->indice = att_pool(L, j, "placeholder", 0);
        }
        if (nav_jeton(j) == NJ_TEXTE && c) {
            size_t n = (size_t)(j->txt_fin - j->txt);
            char *b = (char *)malloc(n + 8);
            if (b) {
                n = nav_decoder(j->txt, n, b, n + 8);
                c = &d->ch[d->nc - 1];
                c->valeur = c->valeur0 = b[0] == '\n' ? nav_pool(d, b + 1, n - 1) : nav_pool(d, b, n);
                free(b);
            }
        } else if (c) d->ch[d->nc - 1].valeur = 0;
        return;
    }

    /* --- empiler --- */
    e = &L->e[++L->s];
    memset(e, 0, sizeof *e);
    e->tag = (unsigned char)t;
    e->style = L->style; e->niv = L->niv; e->align = L->align; e->pre = L->pre; e->retrait = L->retrait;
    e->citation = L->citation; e->enligne = L->enligne; e->cache = L->cache; e->flex = L->flex; e->lien = L->lien;
    e->fond = L->fond; e->encre = L->encre;
    if (cache) L->cache = 1;
    if (L->cache) { if (t == T_FORM) L->form = -1; return; }
    e->larg = st.v[P_LARG] > 0 ? st.v[P_LARG] : 0;

    /* enfant d'une boîte « flex » : au moins un blanc entre voisins */
    if (L->flex && !L->nouveau && !L->vide) L->blanc = 1;
    L->flex = 0;

    /* en bloc ou en ligne ? la balise le dit, le style peut changer d'avis */
    bloc = (props & TB_BLOC) != 0;
    if (aff == AFF_BLOC || aff == AFF_FLEX || aff == AFF_GRILLE || aff == AFF_TABLE) { if (t != T_A || !L->enligne) bloc = 1; }
    else if (aff == AFF_LIGNE || aff == AFF_LIGNE_BLOC || aff == AFF_FLEX_LIGNE || aff == AFF_CONTENU || aff == AFF_CASE) {
        if (t == T_DIV || t == T_P || t == T_UL || t == T_OL || t == T_SECTION || t == T_DL || t == T_DT || t == T_DD || t == T_FORM) {
            bloc = 0;
            if (!L->nouveau && !L->vide) L->blanc = 1;
        }
    }
    if (t == T_TR || t == T_TD || t == T_TH || t == T_TBODY || t == T_THEAD || t == T_TFOOT) bloc = 0;
    if (bloc) { e->aff = AFF_BLOC; par(L, 0); }
    if (st.v[P_NET] == 2 && !L->enligne) { L->nouveau = 1; op(L, NO_NET); }

    /* styles hérités */
    if (st.v[P_ALIGN] && !L->enligne) L->align = (unsigned char)st.v[P_ALIGN];
    if (st.v[P_GRAS] == 2) L->style |= S_GRAS; else if (st.v[P_GRAS] == 1 && !L->niv) L->style &= (unsigned char)~S_GRAS;
    if (st.v[P_ITAL] == 2) L->style |= S_ITAL; else if (st.v[P_ITAL] == 1) L->style &= (unsigned char)~S_ITAL;
    if (st.v[P_BLANC] == 2 && t != T_TEXTAREA) L->pre = (t == T_PRE || t == T_CODE) ? 1 : L->pre;
    else if (st.v[P_BLANC] == 1 && L->pre && t != T_CODE && t != T_SPAN) L->pre = 0;
    if ((aff == AFF_FLEX || aff == AFF_FLEX_LIGNE || aff == AFF_GRILLE) && st.v[P_DIR] != 2) L->flex = 1;

    {   /* align="..." d'autrefois */
        char v[12];
        if (nav_att(j->att, j->att_fin, "align", v, sizeof v) > 0 && t != T_TABLE && !L->enligne) {
            int l = (int)strlen(v);
            if (nav_egal(v, l, "center") || nav_egal(v, l, "middle")) L->align = AL_C;
            else if (nav_egal(v, l, "right")) L->align = AL_D;
            else if (nav_egal(v, l, "left")) L->align = AL_G;
            else if (nav_egal(v, l, "justify")) L->align = AL_J;
        }
    }

    /* groupe flottant : une figure et sa légende, une boîte étroite ; pas une colonne de page */
    if ((st.v[P_FLOT] == FLOT_G || st.v[P_FLOT] == FLOT_D) && bloc && !L->enligne && (!L->cellule || L->fid) &&
        (t == T_FIGURE || t == T_DIV || t == T_ASIDE || t == T_TABLE || t == T_SECTION || t == T_LI || t == T_BLOCKQUOTE)) {
        Coup c;
        long l = st.v[P_LARG] > 0 ? st.v[P_LARG] : st.v[P_LARG] < 0 ? -(long)st.v[P_LARG] * NAV_MEDIA / 100 : 0;
        coup_oeil(L, j->p, t, 60000, &c);
        if (!l && c.larg_img) l = c.larg_img;
        if (!l && t == T_TABLE) l = 300;
        if (l && l <= NAV_MEDIA * (L->fid ? 60 : 45) / 100 && l >= (L->fid ? 30 : 60) && (L->fid || (c.entier && (c.img || t == T_TABLE) && (c.lettres < 2500 || t == T_TABLE)))) {
            NavOp *q;
            if (L->nouveau) poser_par(L);
            q = op(L, NO_FLOT);
            q->a = (unsigned char)(st.v[P_FLOT] == FLOT_G ? 1 : 2); q->d = (short)l;
            e->fin = NO_FIN_FLOT; e->op = d->nop - 1; e->aff = 0;
            L->cellule++;
            L->nouveau = 1; L->esp = 0;
        } else if (c.img == 1 && c.lettres < 12) e->flotte = (unsigned char)(st.v[P_FLOT] == FLOT_G ? 1 : 2);   /* l'image elle-même flottera */
    }
    if ((st.v[P_FLOT] == FLOT_G || st.v[P_FLOT] == FLOT_D) && !bloc) e->flotte = (unsigned char)(st.v[P_FLOT] == FLOT_G ? 1 : 2);

    switch (t) {
    case T_H1: case T_H2: case T_H3: case T_H4: case T_H5: case T_H6:
        L->niv = (unsigned char)(t == T_H1 ? 1 : t == T_H2 ? 2 : 3); L->style |= S_GRAS;
        par(L, t == T_H1 ? 3 : 4); e->esp_bas = 2;
        break;
    case T_P: par(L, 3); e->esp_bas = 3; break;
    case T_BLOCKQUOTE: par(L, 3); e->esp_bas = 3; if (L->citation < 6) L->citation++; break;
    case T_FIGURE: par(L, 2); e->esp_bas = 2; break;
    case T_FIGCAPTION: case T_SMALL: L->style |= S_PETIT; if (t == T_FIGCAPTION) e->esp_bas = 1; break;
    case T_PRE: L->pre = 1; L->style |= S_MONO; par(L, 2); e->esp_bas = 2; break;
    case T_CENTER: L->align = AL_C; break;
    case T_ADDRESS: L->style |= S_ITAL; break;
    case T_B: case T_STRONG: case T_LEGEND: case T_SUMMARY: L->style |= S_GRAS; break;
    case T_DT: L->style |= S_GRAS; par(L, 1); break;
    case T_DD: if (L->retrait < 12) L->retrait++; break;
    case T_I: case T_EM: case T_CITE: case T_DFN: case T_VAR: L->style |= S_ITAL; break;
    case T_U: case T_INS: L->style |= S_SOUL; break;
    case T_S: case T_DEL: case T_STRIKE: L->style |= S_BARRE; break;
    case T_CODE: case T_KBD: case T_SAMP: case T_TT: L->style |= S_MONO; break;
    case T_SUP: case T_SUB: L->style |= S_PETIT; break;
    case T_Q: { static const unsigned char g[] = { 0xD2 }; avant(L); morceau(L, g, 1); break; }
    case T_FONT: {
        char v[8];
        if (nav_att(j->att, j->att_fin, "size", v, sizeof v) > 0) {
            if (!strcmp(v, "1") || !strcmp(v, "2") || v[0] == '-') L->style |= S_PETIT;
            else if (L->fid && v[0] == '3') { L->niv = 0; L->style &= (unsigned char)~S_PETIT; }
            else if (v[0] == '+' || v[0] >= '4') { L->niv = (unsigned char)(v[0] == '+' ? 3 : v[0] >= '6' ? 1 : 2); }
        }
        if ((k = att_couleur(d, j, "color")) != 0) L->encre = (unsigned char)k;
        break;
    }
    case T_BODY:
        if (nav_att(j->att, j->att_fin, "data-ff", NULL, 0) >= 0) L->fid = d->fid = 1;
        d->fond = L->fond = (unsigned char)att_couleur(d, j, "bgcolor");
        if (d->fond && d->coul[d->fond] == 0xFFFFFFUL) d->fond = L->fond = 0;
        L->encre = (unsigned char)att_couleur(d, j, "text");
        break;
    case T_DIV: {                                       /* fond, ou place, donnés par Firefox */
        char v[20];
        NavOp *q;
        int g = 0, l = 0;
        const int f = att_couleur(d, j, "bgcolor");
        if (nav_att(j->att, j->att_fin, "data-b", v, sizeof v) > 0) { char *p; g = (int)strtol(v, &p, 10); l = (int)strtol(p, NULL, 10); if (g < 0 || l <= 0 || g + l > 104) g = l = 0; }
        if ((!f && !l) || L->enligne || e->fin) break;              /* fond pas peint : pas compté non plus */
        q = op(L, NO_BOITE);
        q->a = (unsigned char)g; q->d = (short)l; q->c = (unsigned char)f; q->y = L->esp;
        if (f) L->fond = (unsigned char)f;
        e->fin = NO_FIN_BOITE; e->op = d->nop - 1;
        L->nouveau = 1; L->esp = 0;
        break;
    }
    case T_NAV:
        if (!L->enligne) { par(L, 2); poser_par(L); L->enligne = 1; L->align = AL_G; }
        break;
    case T_UL: case T_OL: case T_MENU: case T_DIR: {
        int menu = 0;
        e->liste = (unsigned char)(st.v[P_PUCE] == 1 ? 3 : t == T_OL ? 2 : 1);
        k = nav_att_nombre(j->att, j->att_fin, "start", NULL);
        e->num = (short)(k > 0 && k < 30000 ? k - 1 : 0);
        if (!L->enligne) {
            if (aff == AFF_FLEX || (aff == AFF_GRILLE && 0)) menu = 1;
            for (k = L->s; k > 0 && !menu; k--) if (L->e[k].tag == T_HEADER || L->e[k].tag == T_FOOTER || L->e[k].tag == T_NAV) menu = 1;
            if (role && (nav_egal(role, rn, "menubar") || nav_egal(role, rn, "menu") || nav_egal(role, rn, "tablist"))) menu = 1;
            if (menu && est_menu(L, j->p, t)) { par(L, 1); poser_par(L); L->enligne = 1; }
            else {
                int dans = 0;
                for (k = L->s - 1; k > 0; k--) if (L->e[k].liste) { dans = 1; break; }
                if (e->liste != 3 && L->retrait < 12) L->retrait++;
                else if (dans && L->retrait < 12) L->retrait++;
                if (!dans) { par(L, 2); e->esp_bas = 2; }
            }
        }
        break;
    }
    case T_LI: {
        Elem *u = NULL;
        for (k = L->s - 1; k > 0; k--) if (L->e[k].liste) { u = &L->e[k]; break; }
        if (u) u->num++;
        k = nav_att_nombre(j->att, j->att_fin, "value", NULL);
        if (u && k > 0 && k < 30000) u->num = (short)k;
        /* entrées côte à côte d'après le style : un menu, si elles sont courtes. e->enligne = 1 :
         * l'état « en ligne » reste jusqu'à la fermeture de la liste */
        if (!L->enligne && u && u->num == 1 && (aff == AFF_LIGNE || aff == AFF_LIGNE_BLOC || st.v[P_FLOT] == FLOT_G) &&
            est_menu(L, j->p, u->tag)) { par(L, 1); poser_par(L); L->enligne = e->enligne = 1; }
        if (L->enligne) { e->aff = 0; L->sep = 2; }
        else { L->puce = (short)(!u || u->liste == 3 || st.v[P_PUCE] == 1 ? 0 : u->liste == 2 ? u->num : -1); }
        break;
    }
    case T_A: {
        char v[NAV_URL];
        int n = nav_att(j->att, j->att_fin, "href", v, sizeof v);
        if (n > 0 && !nav_egal(v, n < 11 ? n : 11, "javascript:") && !nav_egal(v, n < 4 ? n : 4, "tel:") && d->nl < 30000) {
            if (!d->nl) { if (!agrandir(d, (void **)&d->lien, &d->capl, 1, sizeof(long))) return; d->lien[0] = 0; d->nl = 1; }
            if (!agrandir(d, (void **)&d->lien, &d->capl, d->nl + 1, sizeof(long))) return;
            d->lien[d->nl] = nav_pool(d, v, (size_t)n);
            L->lien = (short)d->nl++;
            if (!L->nouveau && !L->vide && !L->blanc && !L->sep && d->nop && d->op[d->nop - 1].op == NO_TEXTE && d->op[d->nop - 1].lien) L->blanc = 1;
            /* lien fait d'une icône seule : son nom, s'il est court */
            {
                Coup c;
                coup_oeil(L, j->p, T_A, 3000, &c);
                if (c.entier && !c.lettres && !c.img && v[0] != '#') {
                    n = nav_att(j->att, j->att_fin, "aria-label", v, sizeof v);
                    if (n <= 0) n = nav_att(j->att, j->att_fin, "title", v, sizeof v);
                    if (n > 0 && n <= 40) texte(L, v, v + n);
                }
            }
        } else L->lien = 0;
        break;
    }
    case T_LABEL: {
        char v[200];
        NavEtiq *q;
        if (d->ne >= 3000 || !agrandir(d, (void **)&d->etiq, &d->cape, d->ne + 1, sizeof(NavEtiq))) break;
        q = &d->etiq[d->ne++];
        k = nav_att(j->att, j->att_fin, "for", v, sizeof v);
        q->pour = k > 0 ? nav_empreinte(v, (size_t)k) : 0;
        q->t0 = q->t1 = d->n; q->i0 = q->i1 = d->ni; q->ch = q->chfin = (short)d->nc;
        e->num = (short)d->ne;
        break;
    }
    case T_FORM: {
        char v[8];
        if (agrandir(d, (void **)&d->form, &d->capf, d->nf + 1, sizeof(NavForm))) {
            d->form[d->nf].action = att_pool(L, j, "action", 0);
            d->form[d->nf].poste = (char)(nav_att(j->att, j->att_fin, "method", v, sizeof v) > 0 && nav_egal(v, (int)strlen(v), "post"));
            e->num = (short)(L->form + 1);
            L->form = (int)d->nf++;
        }
        break;
    }
    case T_TABLE: {
        NavOp *q;
        char v[8];
        if (L->enligne) break;
        L->nouveau = 1;
        q = op(L, NO_TABLE);
        q->a = (unsigned char)(nav_att(j->att, j->att_fin, "border", v, sizeof v) > 0 && v[0] > '0');
        if (cls && (contient_n(cls, cn, "wikitable") || contient_n(cls, cn, "infobox"))) q->a = 1;
        k = nav_att_nombre(j->att, j->att_fin, "width", &nn);
        q->d = (short)(k <= 0 ? st.v[P_LARG] : nn ? -(k > 100 ? 100 : k) : k > 30000 ? 30000 : k);
        q->y = L->fid || L->esp > 2 ? L->esp : 2;
        if ((q->c = (unsigned char)att_couleur(d, j, "bgcolor")) != 0) L->fond = q->c;
        if (!e->fin) { e->fin = NO_FIN_TABLE; e->op = d->nop - 1; e->aff = 0; }
        else {                                          /* tableau flottant : deux fins à poser */
            Elem *e2 = L->s + 1 < PILE ? &L->e[L->s + 1] : NULL;
            if (e2) {
                *e2 = *e; e2->fin = NO_FIN_TABLE; e2->op = d->nop - 1; e2->aff = 0; e2->tag = T_TABLE;
                L->nd[L->s + 1] = L->nd[L->s];
                e->tag = T_DIV;
                L->s++;
            }
        }
        L->nouveau = 1; L->esp = 0; L->align = AL_G; L->retrait = 0; L->citation = 0; L->puce = 0;
        break;
    }
    case T_TBODY: case T_THEAD: case T_TFOOT: e->peint = L->e[L->s - 1].tag == T_TABLE ? 0 : L->e[L->s - 1].peint; break;
    case T_TR: if ((k = att_couleur(d, j, "bgcolor")) != 0) { e->peint = (unsigned char)k; L->fond = (unsigned char)k; }
        if (!L->enligne && !(L->s > 1 && L->e[L->s - 1].tag == T_TD)) op(L, NO_RANG);
        break;
    case T_TD: case T_TH: case T_CAPTION: {
        NavOp *q;
        int cs, rs;
        for (k = L->s - 1; k > 0 && L->e[k].tag != T_TABLE; k--) ;
        if (L->enligne || !k || L->e[k].fin != NO_FIN_TABLE) { L->blanc = 1; break; }
        if (t == T_CAPTION || L->e[L->s - 1].tag != T_TR) op(L, NO_RANG);
        q = op(L, NO_CASE);
        cs = nav_att_nombre(j->att, j->att_fin, "colspan", NULL); rs = nav_att_nombre(j->att, j->att_fin, "rowspan", NULL);
        q->b = (unsigned char)(t == T_CAPTION ? 200 : cs < 1 ? 1 : cs > 200 ? 200 : cs);
        q->c = (unsigned char)(rs < 1 ? 1 : rs > 200 ? 200 : rs);
        k = nav_att_nombre(j->att, j->att_fin, "width", &nn);
        q->d = (short)(k <= 0 ? st.v[P_LARG] : nn ? -(k > 100 ? 100 : k) : k > 30000 ? 30000 : k);
        q->a = (unsigned char)(t == T_TH);
        {
            char v[10];
            const int f = att_couleur(d, j, "bgcolor");
            if (nav_att(j->att, j->att_fin, "valign", v, sizeof v) > 0) { if (nav_egal(v, (int)strlen(v), "middle")) q->a |= 2; else if (nav_egal(v, (int)strlen(v), "bottom")) q->a |= 4; }
            q->y = f ? f : L->e[L->s - 1].tag == T_TR ? L->e[L->s - 1].peint : 0;
            if (f) L->fond = (unsigned char)f;
        }
        if (t == T_TH || t == T_CAPTION) { L->style |= S_GRAS; if (!st.v[P_ALIGN] && t == T_CAPTION) L->align = AL_C; }
        e->fin = NO_FIN_CASE; e->op = d->nop - 1; e->aff = 0;
        L->cellule++;
        L->nouveau = 1; L->esp = 0; L->retrait = 0; L->puce = 0; L->dern_img = -1;
        break;
    }
    }
    if (role && t != T_NAV && !L->enligne && nav_egal(role, rn, "navigation")) { par(L, 2); poser_par(L); L->enligne = 1; }
}

/* Page de liste (accueil d'un journal) : une image suivie d'un titre qui est un
 * lien annonce un article. Elle devient une vignette à gauche de son résumé. */
static void articles(NavDoc *d)
{
    long i, k;
    for (i = 0; i < d->nop; i++) {
        long petits = 0;
        if (d->op[i].op != NO_IMAGE || d->op[i].a != IM_CENTRE) continue;
        for (k = i + 1; k < d->nop && k < i + 8; k++) {
            const NavOp *o = &d->op[k];
            if (o->op == NO_BLOC || o->op == NO_NET) continue;
            if (o->op != NO_TEXTE) break;
            if (o->b && o->lien) { d->op[i].a = IM_VIGNETTE; break; }
            petits += o->y;
            if (o->b || petits > 60) break;             /* une légende, un crédit : courts */
        }
    }
}

/* Chaque <label> trouve son contrôle : celui de son « for », ou le premier qu'il contient */
static void etiquettes(NavDoc *d)
{
    long i, k, n = 0;
    for (i = 0; i < d->ne; i++) {
        NavEtiq q = d->etiq[i];
        const long fin = q.pour ? d->nc : q.chfin;
        if (q.t1 > d->n) q.t1 = d->n;                   /* un lien répété, retiré (poser_par), a raccourci le texte */
        if (q.t0 > q.t1) q.t0 = q.t1;
        for (k = q.pour ? 0 : q.ch; k < fin && (d->ch[k].genre == CH_CACHE || (q.pour && d->ch[k].id != q.pour)); k++) ;
        if (k >= fin || (q.t1 <= q.t0 && q.i1 <= q.i0)) continue;
        q.ch = (short)k;
        d->etiq[n++] = q;
    }
    d->ne = n;
}

/* --- Entrée ------------------------------------------------------------------------------------------- */

int nav_doc_lire(NavDoc *d, const char *s, size_t n, const NavCss *css)
{
    Lecteur *L = (Lecteur *)calloc(1, sizeof *L);
    NavJeton j;
    int g;
    memset(d, 0, sizeof *d);
    if (!L) { d->memoire = 1; return -1; }
    L->d = d; L->css = css; L->form = -1; L->dern_img = -1; L->nouveau = 1; L->align = AL_G; L->vide = 1;
    L->fin = s + n;
    nav_pool(d, "", 0);
    if (!d->np) nav_pool(d, "x", 1);
    L->nd[0].tag = nav_empreinte("html", 4); L->nd[0].att = L->nd[0].att_fin = s;
    nav_jetons(&j, s, n);
    while (!d->memoire && (g = nav_jeton(&j)) != NJ_FIN) {
        if (g == NJ_TEXTE) texte(L, j.txt, j.txt_fin);
        else if (g == NJ_FERME) {
            if (j.tag == T_Q && !L->cache && !L->nouveau) { static const unsigned char q[] = { 0xD3 }; L->blanc = 0; morceau(L, q, 1); }
            fermer(L, j.tag, j.tag ? 0 : nav_empreinte(j.nom, (size_t)j.nom_n));
        } else ouvrir(L, &j);
    }
    while (L->s > 0) depiler(L);
    articles(d);
    etiquettes(d);
    /* instructions ouvrantes jamais refermées (mémoire) : elles vont jusqu'à la fin */
    for (g = 0; g < d->nop; g++)
        if ((d->op[g].op == NO_TABLE || d->op[g].op == NO_CASE || d->op[g].op == NO_FLOT || d->op[g].op == NO_BOITE) && (d->op[g].x <= g || d->op[g].x >= d->nop)) d->op[g].x = d->nop - 1;
    free(L);
    return d->memoire ? -1 : 0;
}

void nav_doc_liberer(NavDoc *d)
{
    cv_mem_free(d->t); cv_mem_free(d->op); cv_mem_free(d->lien); cv_mem_free(d->img); cv_mem_free(d->ch);
    cv_mem_free(d->form); cv_mem_free(d->etiq); cv_mem_free(d->anc); cv_mem_free(d->pool);
    memset(d, 0, sizeof *d);
}
