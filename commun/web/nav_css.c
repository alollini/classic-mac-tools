/* nav_css.c - voir nav_css.h */
#include <string.h>
#include <stdlib.h>
#include "nav_css.h"
#include "nav_html.h"
#include "cv_core.h"

/* Une déclaration gardée tient en 4 octets ; une règle pointe vers les siennes. */
typedef struct { unsigned char prop, imp; short v; } Decl;

/* Un sélecteur est lu de droite à gauche : c[0] vise l'élément, les suivants ses parents */
enum { ATT_AUCUN = 0, ATT_PRESENT, ATT_EGAL, ATT_CONTIENT, ATT_DEBUT, ATT_FIN };
typedef struct {
    unsigned long tag, id, cls[3];
    unsigned long sauf_cls;              /* :not(.x) */
    unsigned long sauf_id;
    const char *att; const char *val;    /* [att=val] : dans la réserve de textes (décalages au montage) */
    unsigned char ncls, op, lien, premier;   /* lien : ' ' ancêtre, '>' parent (vers le composé suivant) ; premier : :first-child */
} Compose;

typedef struct {
    long comp; short ncomp;              /* composés, le plus à droite d'abord */
    short ndecl; long decl;
    unsigned long poids;                 /* spécificité * 2^20 + ordre */
    long suiv;                           /* règle suivante du même panier */
} Regle;

#define PANIERS 512
struct NavCss {
    Regle   *r; long nr, capr;
    Compose *c; long nc, capc;
    Decl    *d; long nd, capd;
    char   **bloc; int nbloc;            /* textes des attributs : petits blocs qui ne bougent pas */
    char    *res; long nres, capres;
    long     panier[PANIERS];            /* par empreinte du composé de droite (id, sinon classe, sinon balise) */
    long     tous;                       /* règles « * » ou [att] seul */
    unsigned long ordre;
    char *red; long nred, capred;        /* règles gardées, en CSS lisible : enregistrées avec l'onglet */
};

NavCss *nav_css_creer(void)
{
    NavCss *c = (NavCss *)calloc(1, sizeof *c);
    int k;
    if (!c) return NULL;
    for (k = 0; k < PANIERS; k++) c->panier[k] = -1;
    c->tous = -1;
    return c;
}
void nav_css_liberer(NavCss *c)
{
    int k;
    if (!c) return;
    for (k = 0; k < c->nbloc; k++) free(c->bloc[k]);
    free(c->bloc);
    cv_mem_free(c->r); cv_mem_free(c->c); cv_mem_free(c->d); cv_mem_free(c->red);
    free(c);
}
int nav_css_nombre(const NavCss *c) { return c ? (int)c->nr : 0; }

static int agrandir(void **p, long *cap, long besoin, size_t taille)
{
    long n = *cap ? *cap : 256;
    void *q;
    if (besoin <= *cap) return 1;
    while (n < besoin) n += n / 2 + 64;
    q = cv_mem_realloc(*p, (size_t)n * taille);
    if (!q) return 0;
    *p = q; *cap = n;
    return 1;
}

static const char *garder(NavCss *c, const char *s, int n)
{
    char *q;
    if (!c->res || c->nres + n + 1 > c->capres) {
        char **t;
        long cap = n + 1 > 2000 ? n + 1 : 2000;
        t = (char **)realloc(c->bloc, (size_t)(c->nbloc + 1) * sizeof *t);
        if (!t) return NULL;
        c->bloc = t;
        q = (char *)malloc((size_t)cap);
        if (!q) return NULL;
        c->bloc[c->nbloc++] = q; c->res = q; c->nres = 0; c->capres = cap;
    }
    q = c->res + c->nres;
    memcpy(q, s, (size_t)n); q[n] = 0;
    c->nres += n + 1;
    return q;
}

static int blanc(int c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f'; }
static int est_nom(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c < 0 || c >= 0x80; }

/* --- Propriétés ------------------------------------------------------------ */

static int propriete(const char *p, int n)
{
    static const struct { const char *nom; signed char prop; } T[] = {
        {"display",P_AFF},{"float",P_FLOT},{"text-align",P_ALIGN},{"position",P_POS},{"visibility",P_VIS},
        {"width",P_LARG},{"max-width",P_MAXL},{"height",P_HAUT},{"flex-direction",P_DIR},{"flex-flow",P_DIR},
        {"font-weight",P_GRAS},{"font-style",P_ITAL},{"white-space",P_BLANC},{"list-style",P_PUCE},
        {"list-style-type",P_PUCE},{"clear",P_NET},{"clip",P_COUPE},{"clip-path",P_COUPE},{"inline-size",P_LARG} };
    int k;
    for (k = 0; k < (int)(sizeof T / sizeof T[0]); k++) if (nav_egal(p, n, T[k].nom)) return T[k].prop;
    return -1;
}
int nav_css_utile(const char *prop, int n) { return propriete(prop, n) >= 0; }

/* Longueur : > 0 pixels, < 0 pour cent (de -1 à -100), 0 : autre chose (auto, calc...) */
static short longueur(const char *v, int n)
{
    long e = 0, f = 0, d = 1;
    int k = 0;
    double x;
    if (n && v[0] == '.') ;
    else if (!n || v[0] < '0' || v[0] > '9') return 0;
    while (k < n && v[k] >= '0' && v[k] <= '9' && e < 100000) e = e * 10 + (v[k++] - '0');
    if (k < n && v[k] == '.') for (k++; k < n && v[k] >= '0' && v[k] <= '9'; k++) if (d < 1000) { f = f * 10 + (v[k] - '0'); d *= 10; }
    x = (double)e + (double)f / (double)d;
    v += k; n -= k;
    if (n == 0) return (short)(x > 0 ? 0 : 1);                  /* « 0 » : au plus 1 pixel (voir texte caché) */
    if (v[0] == '%' || nav_egal(v, n, "vw")) { if (x > 100) x = 100; return (short)(x < 1 ? 1 : -(short)(x + 0.5)); }
    if (nav_egal(v, n, "px")) ;
    else if (nav_egal(v, n, "em") || nav_egal(v, n, "rem")) x *= 16;
    else if (nav_egal(v, n, "ch") || nav_egal(v, n, "ex")) x *= 8;
    else if (nav_egal(v, n, "pt")) x *= 1.33;
    else return 0;
    if (x > 30000) x = 30000;
    return (short)(x < 1 ? 1 : x + 0.5);
}

/* Valeur d'une propriété ; 0 : ignorée */
static short valeur(int prop, const char *v, int n)
{
    static const struct { signed char prop; const char *mot; signed char val; } T[] = {
        {P_AFF,"none",AFF_RIEN},{P_AFF,"block",AFF_BLOC},{P_AFF,"inline",AFF_LIGNE},{P_AFF,"inline-block",AFF_LIGNE_BLOC},
        {P_AFF,"flex",AFF_FLEX},{P_AFF,"inline-flex",AFF_FLEX_LIGNE},{P_AFF,"grid",AFF_GRILLE},{P_AFF,"inline-grid",AFF_FLEX_LIGNE},
        {P_AFF,"table",AFF_TABLE},{P_AFF,"table-row",AFF_RANG},{P_AFF,"table-cell",AFF_CASE},{P_AFF,"list-item",AFF_LISTE},
        {P_AFF,"contents",AFF_CONTENU},{P_AFF,"flow-root",AFF_BLOC},{P_AFF,"-webkit-box",AFF_BLOC},
        {P_FLOT,"none",FLOT_NON},{P_FLOT,"left",FLOT_G},{P_FLOT,"right",FLOT_D},{P_FLOT,"inline-start",FLOT_G},{P_FLOT,"inline-end",FLOT_D},
        {P_ALIGN,"left",AL_G},{P_ALIGN,"start",AL_G},{P_ALIGN,"center",AL_C},{P_ALIGN,"-webkit-center",AL_C},{P_ALIGN,"right",AL_D},
        {P_ALIGN,"end",AL_D},{P_ALIGN,"justify",AL_J},
        {P_POS,"static",POS_STATIQUE},{P_POS,"relative",POS_RELATIVE},{P_POS,"absolute",POS_ABSOLUE},{P_POS,"fixed",POS_FIXE},{P_POS,"sticky",POS_COLLANTE},
        {P_VIS,"hidden",1},{P_VIS,"collapse",1},{P_VIS,"visible",2},
        {P_DIR,"column",2},{P_DIR,"column-reverse",2},{P_DIR,"row",1},{P_DIR,"row-reverse",1},{P_DIR,"nowrap",1},{P_DIR,"wrap",1},
        {P_GRAS,"bold",2},{P_GRAS,"bolder",2},{P_GRAS,"normal",1},{P_GRAS,"lighter",1},
        {P_ITAL,"italic",2},{P_ITAL,"oblique",2},{P_ITAL,"normal",1},
        {P_BLANC,"pre",2},{P_BLANC,"pre-wrap",2},{P_BLANC,"pre-line",2},{P_BLANC,"break-spaces",2},{P_BLANC,"normal",1},{P_BLANC,"nowrap",1},
        {P_PUCE,"none",1},{P_PUCE,"disc",2},{P_PUCE,"circle",2},{P_PUCE,"square",2},{P_PUCE,"decimal",2},
        {P_NET,"both",2},{P_NET,"left",2},{P_NET,"right",2},{P_NET,"none",1} };
    int k, m = 0;
    while (n && blanc(*v)) { v++; n--; }
    while (n && blanc(v[n - 1])) n--;
    if (prop == P_LARG || prop == P_MAXL || prop == P_HAUT) return longueur(v, n);
    if (prop == P_COUPE) {                                    /* rect(0,0,0,0), inset(50%) : invisible à l'écran */
        if (n >= 6 && nav_egal(v, 5, "rect(") && (v[5] == '0' || v[5] == '1')) return 1;
        if (n >= 9 && nav_egal(v, 6, "inset(") && (nav_egal(v + 6, 3, "50%") || nav_egal(v + 6, 3, "100"))) return 1;
        return 2;
    }
    if (prop == P_GRAS && n == 3 && v[0] >= '1' && v[0] <= '9') return (short)(v[0] >= '6' ? 2 : 1);
    while (m < n && !blanc(v[m])) m++;                        /* premier mot (« column wrap », « none inside ») */
    for (k = 0; k < (int)(sizeof T / sizeof T[0]); k++) if (T[k].prop == prop && nav_egal(v, m, T[k].mot)) return T[k].val;
    return 0;
}

/* Déclarations « a: b; c: d » : ajoute à d[], renvoie leur nombre */
static int declarations(const char *s, const char *fin, Decl *d, int max)
{
    int n = 0;
    while (s < fin) {
        const char *nom, *nf, *v;
        int prop, imp = 0;
        short val;
        while (s < fin && (blanc(*s) || *s == ';')) s++;
        nom = s;
        while (s < fin && *s != ':' && *s != ';') s++;
        if (s >= fin || *s == ';') continue;
        nf = s++;
        while (nf > nom && blanc(nf[-1])) nf--;
        v = s;
        while (s < fin && *s != ';') {
            if (*s == '"' || *s == '\'') { char g = *s++; while (s < fin && *s != g) s++; }
            else if (*s == '(') { int p = 0; while (s < fin) { if (*s == '(') p++; else if (*s == ')' && --p == 0) break; s++; } }
            if (s < fin) s++;
        }
        if (nom < nf && *nom == '-') continue;                /* --variable, -webkit-... */
        prop = propriete(nom, (int)(nf - nom));
        if (prop < 0) continue;
        {
            const char *vf = s, *e;
            for (e = v; e < vf && *e != '!'; e++) ;
            if (e < vf) { imp = 1; vf = e; }
            val = valeur(prop, v, (int)(vf - v));
        }
        if (val && n < max) { d[n].prop = (unsigned char)prop; d[n].imp = (unsigned char)imp; d[n].v = val; n++; }
    }
    return n;
}

/* --- @media ------------------------------------------------------------------ */

static double long_media(const char *p, const char *fin)
{
    double x = 0, f = 0.1;
    while (p < fin && (blanc(*p) || *p == ':' || *p == '=' || *p == '<' || *p == '>')) p++;
    if (p >= fin || *p < '0' || *p > '9') return -1;
    while (p < fin && *p >= '0' && *p <= '9') x = x * 10 + (*p++ - '0');
    if (p < fin && *p == '.') for (p++; p < fin && *p >= '0' && *p <= '9'; p++, f /= 10) x += f * (*p - '0');
    if (p + 1 < fin && (*p | 32) != 'p') x *= 16;             /* em, rem */
    return x;
}

/* Une condition entre parenthèses, déjà sans elles */
static int condition(const char *p, const char *fin)
{
    const char *q = p, *d;
    double x;
    while (p < fin && blanc(*p)) p++;
    if (nav_egal(p, (int)(fin - p > 9 ? 9 : fin - p), "min-width")) { x = long_media(p + 9, fin); return x < 0 || NAV_MEDIA >= x; }
    if (nav_egal(p, (int)(fin - p > 9 ? 9 : fin - p), "max-width")) { x = long_media(p + 9, fin); return x >= 0 && NAV_MEDIA <= x; }
    for (q = p; q + 5 <= fin; q++) if (nav_egal(q, 5, "width") && (q == p || q[-1] != '-')) {     /* (width >= 768px), (400px <= width < 900px) */
        const char *g = q;
        while (g > p && blanc(g[-1])) g--;
        if (g > p && (g[-1] == '=' || g[-1] == '<' || g[-1] == '>')) {
            int eg = g[-1] == '=';
            char op;
            d = g - 1 - eg;
            if (d >= p) {
                op = *d;
                x = long_media(p, d);
                if (x >= 0 && !(op == '<' ? (eg ? x <= NAV_MEDIA : x < NAV_MEDIA) : (eg ? x >= NAV_MEDIA : x > NAV_MEDIA))) return 0;
            }
        }
        d = q + 5;
        while (d < fin && blanc(*d)) d++;
        if (d < fin && (*d == '<' || *d == '>')) {
            int eg = d + 1 < fin && d[1] == '=';
            x = long_media(d + 1 + eg, fin);
            if (x >= 0) return *d == '<' ? (eg ? NAV_MEDIA <= x : NAV_MEDIA < x) : (eg ? NAV_MEDIA >= x : NAV_MEDIA > x);
        }
        return 1;
    }
    for (q = p; q < fin; q++) {
        int r = (int)(fin - q);
        if (r >= 4 && nav_egal(q, 4, "dark")) return 0;
        if (r >= 6 && nav_egal(q, 6, "reduce")) return 1;     /* pas d'animation : tout est montré tout de suite */
        if (r >= 8 && nav_egal(q, 8, "portrait")) return 0;
        if (r >= 6 && nav_egal(q, 6, "coarse")) return 0;
        if (r >= 11 && nav_egal(q, 11, "hover: none")) return 0;
        if (r >= 10 && nav_egal(q, 10, "hover:none")) return 0;
        if (r >= 13 && nav_egal(q, 13, "forced-colors")) return 0;
        if (r >= 12 && nav_egal(q, 12, "display-mode")) return 0;
        if (r >= 10 && nav_egal(q, 10, "max-height")) return 0;
    }
    return 1;
}

int nav_css_media(const char *q, size_t n)
{
    const char *p = q, *fin = q + n;
    while (p < fin) {                               /* une requête par virgule : une seule suffit */
        int ok = 1, non = 0, vu = 0;
        while (p < fin && *p != ',') {
            if (blanc(*p)) { p++; continue; }
            if (*p == '(') {
                const char *d = ++p;
                int prof = 1;
                while (p < fin) { if (*p == '(') prof++; else if (*p == ')' && --prof == 0) break; p++; }
                if (!condition(d, p)) ok = 0;
                vu = 1;
                if (p < fin) p++;
                continue;
            }
            {
                const char *d = p;
                int m;
                while (p < fin && !blanc(*p) && *p != ',' && *p != '(') p++;
                m = (int)(p - d);
                if (nav_egal(d, m, "not")) non = 1;
                else if (nav_egal(d, m, "print") || nav_egal(d, m, "speech") || nav_egal(d, m, "aural") || nav_egal(d, m, "tty") ||
                         nav_egal(d, m, "handheld") || nav_egal(d, m, "projection")) { ok = 0; vu = 1; }
                else if (nav_egal(d, m, "screen") || nav_egal(d, m, "all")) vu = 1;
                else if (nav_egal(d, m, "or")) { if (ok) return !non; ok = 1; }
            }
        }
        if (non) ok = !ok;
        if (ok || !vu) return 1;
        if (p < fin) p++;
    }
    return n == 0;
}

/* --- Sélecteurs --------------------------------------------------------------- */

/* Lit un nom CSS (échappements « \: » compris : Tailwind) ; renvoie son empreinte */
static unsigned long lire_nom(const char **pp, const char *fin)
{
    const char *p = *pp;
    char t[128];
    int n = 0;
    while (p < fin && (est_nom((signed char)*p) || *p == '\\')) {
        if (*p == '\\' && p + 1 < fin) p++;
        if (n < (int)sizeof t) t[n++] = *p;
        p++;
    }
    *pp = p;
    return n ? nav_empreinte(t, (size_t)n) : 0;
}

/* Un composé « div.a#b[c=d]:not(.e) » ; renvoie 0 si on ne sait pas le juger (:hover, :checked...) */
static int compose(NavCss *css, const char **pp, const char *fin, Compose *c, int *spec)
{
    const char *p = *pp;
    int vu = 0;
    memset(c, 0, sizeof *c);
    while (p < fin) {
        if (*p == '*') { p++; vu = 1; }
        else if (*p == '.') {
            unsigned long h;
            p++;
            if (!(h = lire_nom(&p, fin))) return 0;
            if (c->ncls < 3) c->cls[c->ncls++] = h; else return 0;
            *spec += 256; vu = 1;
        } else if (*p == '#') { p++; if (!(c->id = lire_nom(&p, fin))) return 0; *spec += 65536; vu = 1; }
        else if (*p == '[') {
            const char *a = ++p, *af, *v = NULL, *vf = NULL;
            int op = ATT_PRESENT;
            while (p < fin && est_nom((signed char)*p)) p++;
            af = p;
            while (p < fin && blanc(*p)) p++;
            if (p < fin && *p != ']') {
                op = *p == '*' || *p == '~' ? ATT_CONTIENT : *p == '^' || *p == '|' ? ATT_DEBUT : *p == '$' ? ATT_FIN : ATT_EGAL;
                while (p < fin && *p != '=' && *p != ']') p++;
                if (p < fin && *p == '=') p++;
                while (p < fin && blanc(*p)) p++;
                if (p < fin && (*p == '"' || *p == '\'')) { char g = *p++; v = p; while (p < fin && *p != g) p++; vf = p; if (p < fin) p++; }
                else { v = p; while (p < fin && *p != ']' && !blanc(*p)) p++; vf = p; }
            }
            while (p < fin && *p != ']') p++;
            if (p < fin) p++;
            if (c->op) return 0;                              /* deux attributs : rare */
            c->op = (unsigned char)op;
            c->att = garder(css, a, (int)(af - a));
            c->val = v ? garder(css, v, (int)(vf - v)) : NULL;
            if (!c->att) return 0;
            *spec += 256; vu = 1;
        } else if (*p == ':') {
            const char *n;
            p++;
            if (p < fin && *p == ':') return 0;               /* ::before : du décor */
            n = p;
            while (p < fin && est_nom((signed char)*p)) p++;
            if (nav_egal(n, (int)(p - n), "not") && p < fin && *p == '(') {
                p++;
                while (p < fin && blanc(*p)) p++;
                if (p < fin && *p == '.' && !c->sauf_cls) { p++; c->sauf_cls = lire_nom(&p, fin); *spec += 256; }
                else if (p < fin && *p == '#') { p++; c->sauf_id = lire_nom(&p, fin); *spec += 65536; }
                else return 0;
                while (p < fin && blanc(*p)) p++;
                if (p >= fin || *p != ')') return 0;
                p++;
            } else if (nav_egal(n, (int)(p - n), "first-child")) { c->premier = 1; *spec += 256; }
            else if (nav_egal(n, (int)(p - n), "root")) { c->tag = nav_empreinte("html", 4); *spec += 256; }
            else if (nav_egal(n, (int)(p - n), "link") || nav_egal(n, (int)(p - n), "any-link")) *spec += 256;
            else return 0;
            vu = 1;
        } else if (est_nom((signed char)*p) || *p == '\\') {
            if (vu) return 0;
            if (!(c->tag = lire_nom(&p, fin))) return 0;
            *spec += 1; vu = 1;
        } else break;
    }
    *pp = p;
    return vu;
}

/* Un sélecteur entier ; ses composés sont ajoutés de droite à gauche */
static int selecteur(NavCss *css, const char *p, const char *fin, long *ou, int *nb, int *spec)
{
    Compose t[8];
    int n = 0, k;
    unsigned char lien = 0;
    *spec = 0;
    while (p < fin && blanc(*p)) p++;
    while (fin > p && blanc(fin[-1])) fin--;
    while (p < fin) {
        if (n == 8) return 0;
        if (!compose(css, &p, fin, &t[n], spec)) return 0;
        t[n].lien = lien;                           /* lien avec le composé de gauche */
        n++;
        lien = 0;
        while (p < fin && blanc(*p)) { p++; lien = ' '; }
        if (p < fin && *p == '>') { lien = '>'; p++; }
        else if (p < fin && (*p == '+' || *p == '~')) return 0;    /* frères : on ne les suit pas */
        else if (p < fin && !lien) return 0;
        while (p < fin && blanc(*p)) p++;
    }
    if (!n) return 0;
    if (!agrandir((void **)&css->c, &css->capc, css->nc + n, sizeof(Compose))) return -1;
    *ou = css->nc; *nb = n;
    for (k = n - 1; k >= 0; k--) css->c[css->nc++] = t[k];
    return 1;
}

const char *nav_css_reduit(const NavCss *c, size_t *n) { *n = c ? (size_t)c->nred : 0; return c ? c->red : NULL; }

static void red(NavCss *css, const char *s, long n)
{
    if (!agrandir((void **)&css->red, &css->capred, css->nred + n + 1, 1)) return;
    memcpy(css->red + css->nred, s, (size_t)n);
    css->nred += n;
}

/* « sélecteurs{propriétés utiles} » : le même CSS, sans le décor */
static void garder_regle(NavCss *css, const char *sel, const char *sf, const char *d, const char *df)
{
    while (sf > sel && blanc(sf[-1])) sf--;
    red(css, sel, sf - sel); red(css, "{", 1);
    while (d < df) {
        const char *nom, *nf;
        while (d < df && (blanc(*d) || *d == ';')) d++;
        nom = d;
        while (d < df && *d != ':' && *d != ';') d++;
        nf = d;
        while (nf > nom && blanc(nf[-1])) nf--;
        while (d < df && *d != ';') {
            if (*d == '(') { int p = 0; while (d < df) { if (*d == '(') p++; else if (*d == ')' && --p == 0) break; d++; } }
            if (d < df) d++;
        }
        if (nf > nom && propriete(nom, (int)(nf - nom)) >= 0 && d - nom < 200) { red(css, nom, d - nom); red(css, ";", 1); }
    }
    red(css, "}\n", 2);
}

static int regle(NavCss *css, const char *sel, const char *sf, const char *d, const char *df)
{
    Decl t[24];
    int nd = declarations(d, df, t, 24), n = 0, prof = 0;
    long decl;
    const char *p = sel, *a = sel;
    if (!nd) return 0;
    if (css->nr > 30000) return 0;
    if (!agrandir((void **)&css->d, &css->capd, css->nd + nd, sizeof(Decl))) return -1;
    decl = css->nd;
    memcpy(css->d + css->nd, t, (size_t)nd * sizeof(Decl));
    for (;; p++) {                                  /* « a, b, c » */
        if (p < sf && (*p == '(' || *p == '[')) prof++;
        else if (p < sf && (*p == ')' || *p == ']')) prof--;
        if (p >= sf || (*p == ',' && prof <= 0)) {
            long ou; int nb, spec, r = selecteur(css, a, p, &ou, &nb, &spec);
            if (r < 0) return -1;
            if (r > 0) {
                Regle *g;
                const Compose *c0;
                long *pan;
                unsigned long s2;
                if (!agrandir((void **)&css->r, &css->capr, css->nr + 1, sizeof(Regle))) return -1;
                g = &css->r[css->nr];
                g->comp = ou; g->ncomp = (short)nb; g->decl = decl; g->ndecl = (short)nd;
                /* spécificité (id, classes, balises) ramenée sur 12 bits, puis l'ordre sur 20 */
                s2 = (unsigned long)((((spec >> 16) & 7) << 9) | ((((spec >> 8) & 255) > 31 ? 31 : ((spec >> 8) & 255)) << 4) | ((spec & 255) > 15 ? 15 : (spec & 255)));
                g->poids = (s2 << 20) | (css->ordre & 0xFFFFF);
                c0 = &css->c[ou];
                pan = c0->id ? &css->panier[c0->id % PANIERS] : c0->ncls ? &css->panier[c0->cls[0] % PANIERS] :
                      c0->tag ? &css->panier[c0->tag % PANIERS] : &css->tous;
                g->suiv = *pan; *pan = css->nr++;
                n++;
            }
            a = p + 1;
            if (p >= sf) break;
        }
    }
    css->ordre++;
    if (n) { css->nd += nd; garder_regle(css, sel, sf, d, df); }
    return n;
}

int nav_css_lire(NavCss *css, const char *s, size_t n, NavImporte importe, void *ctx)
{
    const char *p = s, *fin = s + n;
    int total = 0, prof = 0;
    char pile[32];                                  /* 1 : @media ouvert (on lit dedans) */
    while (p < fin) {
        const char *a, *b;
        while (p < fin && (blanc(*p) || *p == ';')) p++;
        if (p >= fin) break;
        if (p + 1 < fin && p[0] == '/' && p[1] == '*') {
            p += 2;
            while (p + 1 < fin && !(p[0] == '*' && p[1] == '/')) p++;
            p = p + 1 < fin ? p + 2 : fin;
            continue;
        }
        if (*p == '}') { if (prof) prof--; p++; continue; }
        if (!strncmp(p, "<!--", fin - p >= 4 ? 4 : (size_t)(fin - p)) && fin - p >= 4) { p += 4; continue; }
        if (!strncmp(p, "-->", fin - p >= 3 ? 3 : (size_t)(fin - p)) && fin - p >= 3) { p += 3; continue; }
        /* prélude, jusqu'à « { » ou « ; » */
        a = p;
        while (p < fin && *p != '{' && *p != ';' && *p != '}') {
            if (*p == '"' || *p == '\'') { char g = *p++; while (p < fin && *p != g) { if (*p == '\\') p++; p++; } if (p > fin) p = fin; }
            else if (*p == '/' && p + 1 < fin && p[1] == '*') { p += 2; while (p + 1 < fin && !(p[0] == '*' && p[1] == '/')) p++; p++; }
            else if (*p == '(') { while (p < fin && *p != ')' && *p != '{') p++; if (p < fin && *p == '{') break; }
            else if (*p == '\\') p++;
            if (p < fin) p++;
        }
        if (p > fin) p = fin;
        b = p;
        if (p >= fin || *p == '}') continue;
        if (*a == '@') {
            const char *m = a + 1;
            int nm = 0, dedans = 0;
            while (m + nm < b && est_nom((signed char)m[nm])) nm++;
            if (*p == ';') {
                if (nav_egal(m, nm, "import") && importe) {
                    const char *q = m + nm, *v;
                    char u[NAV_URL];
                    while (q < b && *q != '"' && *q != '\'' && *q != '(') q++;
                    if (q < b && *q == '(') { q++; if (q < b && (*q == '"' || *q == '\'')) q++; } else if (q < b) q++;
                    v = q;
                    while (q < b && *q != '"' && *q != '\'' && *q != ')') q++;
                    if (q > v && q - v < NAV_URL) {
                        memcpy(u, v, (size_t)(q - v)); u[q - v] = 0;
                        while (q < b && (*q == '"' || *q == '\'' || *q == ')')) q++;
                        if (nav_css_media(q, (size_t)(b - q))) importe(ctx, u);
                    }
                }
                p++;
                continue;
            }
            p++;                                    /* « { » */
            if (nav_egal(m, nm, "media")) dedans = nav_css_media(m + nm, (size_t)(b - m - nm));
            else if (nav_egal(m, nm, "supports")) {
                const char *q = m + nm;
                while (q < b && blanc(*q)) q++;
                dedans = !(b - q > 3 && nav_egal(q, 3, "not"));
            } else if (nav_egal(m, nm, "layer") || nav_egal(m, nm, "scope") || nav_egal(m, nm, "document")) dedans = 1;
            else if (nav_egal(m, nm, "container")) dedans = 1;
            if (dedans && prof < 31) { pile[prof++] = 1; continue; }
            {                                       /* @font-face, @keyframes, @media refusé : sauté en bloc */
                int q = 1;
                while (p < fin && q) {
                    if (*p == '{') q++;
                    else if (*p == '}') q--;
                    else if (*p == '"' || *p == '\'') { char g = *p++; while (p < fin && *p != g && *p != '\n') { if (*p == '\\') p++; p++; } }
                    p++;
                }
                if (p > fin) p = fin;
            }
            continue;
        }
        /* règle ordinaire : déclarations jusqu'à « } » ; les règles emboîtées sont sautées */
        {
            const char *d = ++p, *df = NULL;
            int q = 1;
            while (p < fin && q) {
                if (*p == '{') { if (!df) { df = p; while (df > d && df[-1] != ';') df--; } q++; }
                else if (*p == '}') q--;
                else if (*p == '"' || *p == '\'') { char g = *p++; while (p < fin && *p != g && *p != '\n') { if (*p == '\\') p++; p++; } if (p >= fin) break; }
                p++;
            }
            if (p > fin) p = fin;
            if (!df) df = q ? p : p - 1;
            q = regle(css, a, b, d, df);
            if (q < 0) return -1;
            total += q;
        }
    }
    (void)pile;
    return total;
}

/* --- Application --------------------------------------------------------------- */

static int juge(const Compose *c, const NavNoeud *n)
{
    int i, k;
    if (c->tag && c->tag != n->tag) return 0;
    if (c->id && c->id != n->id) return 0;
    if (c->premier && n->rang != 1) return 0;
    for (i = 0; i < c->ncls; i++) {
        for (k = 0; k < n->ncls && n->cls[k] != c->cls[i]; k++) ;
        if (k == n->ncls) return 0;
    }
    if (c->sauf_id && c->sauf_id == n->id) return 0;
    if (c->sauf_cls) for (k = 0; k < n->ncls; k++) if (n->cls[k] == c->sauf_cls) return 0;
    if (c->op) {
        char v[200];
        int l = nav_att(n->att, n->att_fin, c->att, v, sizeof v), m;
        if (l < 0) return 0;
        if (c->op == ATT_PRESENT) return 1;
        if (!c->val) return 0;
        m = (int)strlen(c->val);
        if (!m) return c->op == ATT_EGAL && l == 0;
        if (c->op == ATT_EGAL) return !strcmp(v, c->val);
        if (c->op == ATT_CONTIENT) return strstr(v, c->val) != NULL;
        if (c->op == ATT_DEBUT) return !strncmp(v, c->val, (size_t)m);
        return l >= m && !strcmp(v + l - m, c->val);
    }
    return 1;
}

static int convient(const NavCss *css, const Regle *r, const NavNoeud *p, int sommet)
{
    const Compose *c = css->c + r->comp;
    int k, i = sommet;
    if (!juge(&c[0], &p[i])) return 0;
    for (k = 1; k < r->ncomp; k++) {
        if (c[k - 1].lien == '>') { if (--i < 0 || !juge(&c[k], &p[i])) return 0; }
        else {                                      /* ancêtre : le plus proche qui convient */
            do i--; while (i >= 0 && !juge(&c[k], &p[i]));
            if (i < 0) return 0;
        }
    }
    return 1;
}

void nav_css_style(const NavCss *css, const NavNoeud *p, int sommet, const char *st, size_t n, NavStyle *out)
{
    unsigned long mieux[P_NB];
    unsigned char imp[P_NB];
    int k;
    memset(out, 0, sizeof *out);
    memset(mieux, 0, sizeof mieux);
    memset(imp, 0, sizeof imp);
    if (css && css->nr) {
        const NavNoeud *e = &p[sommet];
        long pan[NAV_CLASSES + 3];
        int np = 0, i;
        pan[np++] = css->tous;
        if (e->tag) pan[np++] = css->panier[e->tag % PANIERS];
        if (e->id) pan[np++] = css->panier[e->id % PANIERS];
        for (i = 0; i < e->ncls; i++) {             /* deux classes dans le même panier : une seule fois */
            unsigned long h = e->cls[i] % PANIERS;
            int j;
            if (h == e->tag % PANIERS || (e->id && h == e->id % PANIERS)) continue;
            for (j = 0; j < i && e->cls[j] % PANIERS != h; j++) ;
            if (j == i) pan[np++] = css->panier[h];
        }
        for (i = 0; i < np; i++) {
            long r;
            for (r = pan[i]; r >= 0; r = css->r[r].suiv) {
                const Regle *g = &css->r[r];
                if (!convient(css, g, p, sommet)) continue;
                for (k = 0; k < g->ndecl; k++) {
                    const Decl *d = &css->d[g->decl + k];
                    if (d->imp < imp[d->prop] || (d->imp == imp[d->prop] && g->poids < mieux[d->prop])) continue;
                    imp[d->prop] = d->imp; mieux[d->prop] = g->poids; out->v[d->prop] = d->v;
                }
            }
        }
    }
    if (st && n) {
        Decl t[16];
        int nd = declarations(st, st + n, t, 16);
        for (k = 0; k < nd; k++) if (t[k].imp || !imp[t[k].prop]) out->v[t[k].prop] = t[k].v;
    }
}
