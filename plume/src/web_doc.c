/* web_doc.c - voir web_doc.h.
 *
 * Lecture du HTML en un seul passage, sans arbre : une pile d'éléments
 * ouverts suffit pour savoir où l'on est (titre, lien, liste, tableau, partie
 * à sauter). Ce que Lynx montre, à peu près : titres en gras, listes à puces,
 * cellules séparées par « | », liens soulignés. Sautés : scripts, styles,
 * menus, pieds de page, formulaires, boîtes de navigation de Wikipédia,
 * appels de notes. Les blancs sont réduits comme le ferait un navigateur. */
#include <stdlib.h>
#include <string.h>
#include "web_doc.h"
#include "texte.h"
#include "cv_core.h"
#define JSMN_STATIC
#include "jsmn.h"
#include "api.h"

#define TEXTE_MAX (600L * 1024)     /* au-delà : la suite est coupée (avis) */
#define LIENS_MAX 6000
#define IMAGES_MAX 300
#define PILE 200

/* --- Mémoire --------------------------------------------------------------- */

static int agrandir(void **p, long *cap, long besoin, size_t taille)
{
    long c = *cap ? *cap : 64;
    void *q;
    if (besoin <= *cap) return 0;
    while (c < besoin) c *= 2;
    q = cv_mem_realloc(*p, (size_t)c * taille);
    if (!q) return -1;
    *p = q;
    *cap = c;
    return 0;
}

void web_init(WebDoc *d)
{
    memset(d, 0, sizeof *d);
    d->blanc = 1;
    d->lignes = 2;
    if (!agrandir((void **)&d->runs, &d->capr, 1, sizeof(FmtRun))) {
        d->runs[0].debut = 0; d->runs[0].style = ST_TEXTE; d->nr = 1;
    }
}

void web_liberer(WebDoc *d)
{
    cv_mem_free(d->t); cv_mem_free(d->runs); cv_mem_free(d->liens);
    cv_mem_free(d->pool); cv_mem_free(d->img);
    memset(d, 0, sizeof *d);
}

static long pool_ajout(WebDoc *d, const char *s, size_t n)
{
    long o = d->np;
    if (agrandir((void **)&d->pool, &d->capp, d->np + (long)n + 1, 1)) return -1;
    memcpy(d->pool + o, s, n);
    d->pool[o + n] = 0;
    d->np += (long)n + 1;
    return o;
}

/* --- Écriture du texte ----------------------------------------------------- */

static void poser_style(WebDoc *d, int st)
{
    if (st == d->st || !d->runs) return;
    if (d->runs[d->nr - 1].debut == d->n) {                  /* rien écrit depuis : on remplace */
        d->runs[d->nr - 1].style = st;
        if (d->nr > 1 && d->runs[d->nr - 2].style == st) d->nr--;
    } else if (!agrandir((void **)&d->runs, &d->capr, d->nr + 1, sizeof(FmtRun))) {
        d->runs[d->nr].debut = d->n;
        d->runs[d->nr].style = st;
        d->nr++;
    }
    d->st = st;
}

static void octets(WebDoc *d, const unsigned char *m, long k)
{
    if (d->plein || k <= 0) return;
    if (d->n + k > TEXTE_MAX) { d->plein = 1; return; }
    if (agrandir((void **)&d->t, &d->cap, d->n + k + 1, 1)) { d->plein = 1; return; }
    memcpy(d->t + d->n, m, (size_t)k);
    d->n += k;
}

void web_ligne(WebDoc *d, int k)
{
    int st = d->st;
    if (d->pre && k == 1) { octets(d, (const unsigned char *)"\r", 1); d->lignes = 1; d->blanc = 1; return; }
    while (d->n > 0 && d->t[d->n - 1] == ' ') d->n--;
    if (d->n == 0) { d->lignes = 2; d->blanc = 1; return; }
    if (d->st != ST_TEXTE && d->st != ST_CODE) poser_style(d, ST_TEXTE);   /* pas de lien sur les sauts */
    while (d->lignes < k) { octets(d, (const unsigned char *)"\r", 1); d->lignes++; }
    poser_style(d, st);
    d->blanc = 1;
}

/* UTF-8 -> MacRoman, blancs réduits (sauf dans <pre>) */
static void ecrire(WebDoc *d, const char *s, size_t n)
{
    char tampon[1024];
    unsigned char mr[1024];
    size_t i = 0, k = 0;
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        if (d->pre) {
            if (c == '\n') {
                if (k) { long m = (long)utf8_vers_mr(tampon, k, mr, sizeof mr); octets(d, mr, m); k = 0; }
                octets(d, (const unsigned char *)"\r", 1);
                i++; continue;
            }
            if (c == '\r') { i++; continue; }
            if (c == '\t') c = ' ';
            d->lignes = 0;
        } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
            i++;
            if (!d->blanc) { tampon[k++] = ' '; d->blanc = 1; }
            if (k >= sizeof tampon - 8) { long m = (long)utf8_vers_mr(tampon, k, mr, sizeof mr); octets(d, mr, m); k = 0; }
            continue;
        } else {
            d->blanc = 0;
            d->lignes = 0;
        }
        tampon[k++] = (char)c;
        i++;
        if (k >= sizeof tampon - 8 && (i >= n || ((unsigned char)s[i] & 0xC0) != 0x80)) {
            long m = (long)utf8_vers_mr(tampon, k, mr, sizeof mr);
            octets(d, mr, m);
            k = 0;
        }
    }
    if (k) { long m = (long)utf8_vers_mr(tampon, k, mr, sizeof mr); octets(d, mr, m); }
}

void web_texte(WebDoc *d, const char *u8, int style)
{
    int av = d->st;
    poser_style(d, style);
    ecrire(d, u8, strlen(u8));
    poser_style(d, av);
}

static void lien_ajout(WebDoc *d, long debut, long fin, const char *cible)
{
    long c;
    if (fin <= debut || d->nl >= LIENS_MAX) return;
    if (agrandir((void **)&d->liens, &d->capl, d->nl + 1, sizeof(WebLien))) return;
    c = pool_ajout(d, cible, strlen(cible));
    if (c < 0) return;
    d->liens[d->nl].debut = debut; d->liens[d->nl].fin = fin; d->liens[d->nl].cible = c;
    d->nl++;
}

void web_lien_texte(WebDoc *d, const char *u8, const char *cible)
{
    int av = d->st;
    long debut;
    if (!d->blanc && d->n && d->t[d->n - 1] != '\r') ecrire(d, " ", 1);
    debut = d->n;
    poser_style(d, ST_LIEN);
    ecrire(d, u8, strlen(u8));
    poser_style(d, av);
    lien_ajout(d, debut, d->n, cible);
}

/* --- Entités --------------------------------------------------------------- */

static const char *const LATIN1[96] = {       /* U+00A0 à U+00FF, dans l'ordre */
    "nbsp","iexcl","cent","pound","curren","yen","brvbar","sect","uml","copy","ordf","laquo","not","shy","reg","macr",
    "deg","plusmn","sup2","sup3","acute","micro","para","middot","cedil","sup1","ordm","raquo","frac14","frac12","frac34","iquest",
    "Agrave","Aacute","Acirc","Atilde","Auml","Aring","AElig","Ccedil","Egrave","Eacute","Ecirc","Euml","Igrave","Iacute","Icirc","Iuml",
    "ETH","Ntilde","Ograve","Oacute","Ocirc","Otilde","Ouml","times","Oslash","Ugrave","Uacute","Ucirc","Uuml","Yacute","THORN","szlig",
    "agrave","aacute","acirc","atilde","auml","aring","aelig","ccedil","egrave","eacute","ecirc","euml","igrave","iacute","icirc","iuml",
    "eth","ntilde","ograve","oacute","ocirc","otilde","ouml","divide","oslash","ugrave","uacute","ucirc","uuml","yacute","thorn","yuml" };
static const struct { const char *nom; unsigned short cp; } AUTRES[] = {
    {"amp",38},{"lt",60},{"gt",62},{"quot",34},{"apos",39},{"ndash",0x2013},{"mdash",0x2014},
    {"lsquo",0x2018},{"rsquo",0x2019},{"sbquo",0x201A},{"ldquo",0x201C},{"rdquo",0x201D},{"bdquo",0x201E},
    {"hellip",0x2026},{"bull",0x2022},{"prime",0x2032},{"Prime",0x2033},{"euro",0x20AC},{"trade",0x2122},
    {"minus",0x2212},{"thinsp",0x2009},{"ensp",0x2002},{"emsp",0x2003},{"zwj",0x200D},{"zwnj",0x200C},
    {"lrm",0x200E},{"rlm",0x200F},{"larr",0x2190},{"rarr",0x2192},{"le",0x2264},{"ge",0x2265},{"ne",0x2260},
    {"asymp",0x2248},{"infin",0x221E},{"pi",0x3C0},{"mu",0x3BC},{"Delta",0x394},{"Omega",0x3A9},{"OElig",0x152},
    {"oelig",0x153},{"dagger",0x2020},{"Dagger",0x2021},{"permil",0x2030},{"lsaquo",0x2039},{"rsaquo",0x203A},
    {"nbhy",0x2011},{"NoBreak",0x2060},{"hairsp",0x200A},{"numsp",0x2007} };

static int utf8(unsigned long v, char *o)
{
    if (v < 0x80) { o[0] = (char)v; return 1; }
    if (v < 0x800) { o[0] = (char)(0xC0 | (v >> 6)); o[1] = (char)(0x80 | (v & 0x3F)); return 2; }
    if (v < 0x10000) { o[0] = (char)(0xE0 | (v >> 12)); o[1] = (char)(0x80 | ((v >> 6) & 0x3F));
                       o[2] = (char)(0x80 | (v & 0x3F)); return 3; }
    o[0] = (char)(0xF0 | (v >> 18)); o[1] = (char)(0x80 | ((v >> 12) & 0x3F));
    o[2] = (char)(0x80 | ((v >> 6) & 0x3F)); o[3] = (char)(0x80 | (v & 0x3F)); return 4;
}

/* « &...; » en p (après le &) : longueur lue (point-virgule compris), *cp ; 0 si inconnue */
static int entite(const char *p, const char *fin, unsigned long *cp)
{
    char nom[12];
    int k = 0;
    size_t i;
    if (p < fin && *p == '#') {
        unsigned long v = 0;
        const char *q = p + 1;
        int hexa = q < fin && (*q == 'x' || *q == 'X'), chiffres = 0;
        if (hexa) q++;
        while (q < fin && chiffres < 8 && ((*q >= '0' && *q <= '9') ||
               (hexa && (((*q | 32) >= 'a') && ((*q | 32) <= 'f'))))) {
            v = v * (hexa ? 16 : 10) + (unsigned long)(*q <= '9' ? *q - '0' : (*q | 32) - 'a' + 10);
            q++; chiffres++;
        }
        if (!chiffres || v == 0 || v >= 0x110000UL) return 0;
        if (v >= 0x80 && v < 0xA0) {             /* Windows-1252 annoncé comme numérique */
            static const unsigned short w[32] = { 0x20AC,0,0x201A,0x192,0x201E,0x2026,0x2020,0x2021,0x2C6,0x2030,0x160,
                0x2039,0x152,0,0x17D,0,0,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x2DC,0x2122,0x161,0x203A,0x153,0,0x17E,0x178 };
            v = w[v - 0x80] ? w[v - 0x80] : '?';
        }
        *cp = v;
        return (int)(q - p) + (q < fin && *q == ';');
    }
    while (p + k < fin && k < 10 && ((p[k] >= 'a' && p[k] <= 'z') || (p[k] >= 'A' && p[k] <= 'Z') || (p[k] >= '0' && p[k] <= '9')))
        { nom[k] = p[k]; k++; }
    if (!k || k >= 10) return 0;
    nom[k] = 0;
    for (i = 0; i < 96; i++) if (!strcmp(nom, LATIN1[i])) { *cp = 0xA0 + i; return k + (p + k < fin && p[k] == ';'); }
    for (i = 0; i < sizeof AUTRES / sizeof AUTRES[0]; i++)
        if (!strcmp(nom, AUTRES[i].nom)) { *cp = AUTRES[i].cp; return k + (p + k < fin && p[k] == ';'); }
    return 0;
}

/* Texte HTML (entités) -> UTF-8, dans o (cap) ; renvoie la longueur */
static size_t decoder(const char *s, size_t n, char *o, size_t cap)
{
    size_t i = 0, k = 0;
    while (i < n && k + 4 < cap) {
        unsigned long cp;
        int l;
        if (s[i] == '&' && (l = entite(s + i + 1, s + n, &cp)) > 0) {
            if (cp == 0xAD || cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x200E || cp == 0x200F || cp == 0x2060) {
                i += (size_t)l + 1; continue;             /* invisibles : rien */
            }
            k += (size_t)utf8(cp, o + k);
            i += (size_t)l + 1;
        } else o[k++] = s[i++];
    }
    o[k] = 0;
    return k;
}

/* --- Adresses ------------------------------------------------------------- */

int web_absolu(const char *base, const char *href, size_t hn, char *out, size_t cap)
{
    char h[1024];
    size_t n, b;
    const char *p, *q;
    n = decoder(href, hn, h, sizeof h);
    while (n && (h[n - 1] == ' ' || h[n - 1] == '\n' || h[n - 1] == '\r' || h[n - 1] == '\t')) h[--n] = 0;
    p = h;
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++;
    if (!*p || *p == '#') return -1;
    if (!strncmp(p, "mailto:", 7) || !strncmp(p, "javascript:", 11) || !strncmp(p, "tel:", 4) || !strncmp(p, "data:", 5))
        return -1;
    if (!strncmp(p, "https://", 8) || !strncmp(p, "http://", 7)) { if (strlen(p) >= cap) return -1; strcpy(out, p); }
    else if (!strncmp(p, "//", 2)) {                     /* même protocole que la page */
        const char *sch = base && !strncmp(base, "http://", 7) ? "http:" : "https:";
        if (strlen(p) + 7 >= cap) return -1;
        strcpy(out, sch); strcat(out, p);
    }
    else {
        if (!base || (strncmp(base, "https://", 8) && strncmp(base, "http://", 7))) return -1;
        q = strstr(base, "://") + 3;
        b = strcspn(q, "/?#");                           /* fin de l'hôte */
        if (*p == '?') b = (size_t)(q - base) + strcspn(q, "?#");     /* même page, autre requête */
        else if (*p == '/') b = (size_t)(q - base) + b;
        else {                                           /* relatif : dossier de la page */
            const char *f = q + b, *dern = NULL;
            while (*f && *f != '?' && *f != '#') { if (*f == '/') dern = f; f++; }
            b = dern ? (size_t)(dern - base) + 1 : (size_t)(q - base) + strcspn(q, "/?#");
            if (!dern) { if (b + 1 >= cap) return -1; }
            while (!strncmp(p, "./", 2)) p += 2;
            while (!strncmp(p, "../", 3)) {              /* remonte d'un dossier */
                p += 3;
                if (b > (size_t)(q - base) + 1) { b--; while (b > (size_t)(q - base) && base[b - 1] != '/') b--; }
            }
        }
        if (b + strlen(p) + 2 >= cap) return -1;
        memcpy(out, base, b);
        out[b] = 0;
        if (*p != '/' && *p != '?' && (b == 0 || out[b - 1] != '/')) strcat(out, "/");
        strcat(out, p);
    }
    out[strcspn(out, "#")] = 0;                          /* pas de fragment */
    for (q = out; *q; q++) if ((unsigned char)*q <= ' ') return -1;
    return 0;
}

/* --- Lecture du HTML ------------------------------------------------------ */

typedef struct { const char *nom; size_t n; const char *v; size_t vn; } Attr;

typedef struct {
    char nom[12];
    signed char st_avant;
    char saut, liste, cellules, pre_avant, lien;
    short num;
    long debut_lien;
} Elem;

typedef struct {
    WebDoc *d;
    const char *base;
    int mode;
    Elem pile[PILE];
    int np, saut;                       /* éléments ouverts ; profondeur sautée */
    int racine;                         /* mode page : fin quand la pile se vide */
    char lien[1024];                    /* cible du lien ouvert, ou "" */
    long tete, tete_fin;                /* dernier intertitre (h2-h6) : début, fin ; -1 : aucun */
    int tete_niv;
} Lecteur;

static int nom_est(const char *nom, const char *liste)        /* liste : « |a|b|c| » */
{
    char m[16];
    m[0] = '|';
    strncpy(m + 1, nom, 12);
    m[13] = 0;
    strcat(m, "|");
    return strstr(liste, m) != NULL;
}

static const Attr *attr(const Attr *a, int na, const char *nom)
{
    int i;
    size_t l = strlen(nom);
    for (i = 0; i < na; i++) {                           /* sans casse : <IMG SRC=...> (pages anciennes) */
        size_t k;
        if (a[i].n != l) continue;
        for (k = 0; k < l && (a[i].nom[k] | 32) == nom[k]; k++) ;
        if (k == l) return &a[i];
    }
    return NULL;
}

/* La classe contient-elle un de ces mots (liste « |a|b| ») ? */
static int classe(const Attr *a, int na, const char *mots)
{
    const Attr *c = attr(a, na, "class");
    size_t i = 0;
    if (!c) return 0;
    while (i < c->vn) {
        char m[40];
        size_t k = 0;
        while (i < c->vn && (c->v[i] == ' ' || c->v[i] == '\t' || c->v[i] == '\n')) i++;
        m[k++] = '|';
        while (i < c->vn && c->v[i] != ' ' && c->v[i] != '\t' && c->v[i] != '\n' && k < sizeof m - 2) m[k++] = c->v[i++];
        while (i < c->vn && c->v[i] != ' ' && c->v[i] != '\t' && c->v[i] != '\n') i++;
        m[k++] = '|';
        m[k] = 0;
        if (k > 2 && strstr(mots, m)) return 1;
    }
    return 0;
}

static int valeur_est(const Attr *x, const char *v)
{
    size_t l = strlen(v);
    return x && x->vn == l && !memcmp(x->v, v, l);
}

static int contient(const Attr *x, const char *v)
{
    size_t l = strlen(v), i;
    if (!x || x->vn < l) return 0;
    for (i = 0; i + l <= x->vn; i++) if (!memcmp(x->v + i, v, l)) return 1;
    return 0;
}

/* Partie à sauter entièrement ? */
static int a_sauter(const Lecteur *L, const char *nom, const Attr *a, int na)
{
    const Attr *x;
    if (nom_est(nom, "|script|style|template|svg|math|head|nav|footer|aside|form|button|select|option|"
                     "iframe|object|video|audio|canvas|map|noembed|dialog|"))
        return 1;
    if (attr(a, na, "hidden")) return 1;
    x = attr(a, na, "aria-hidden");
    if (valeur_est(x, "true")) return 1;
    x = attr(a, na, "role");
    if (x && (valeur_est(x, "navigation") || valeur_est(x, "banner") || valeur_est(x, "contentinfo") ||
              valeur_est(x, "search") || valeur_est(x, "complementary") || valeur_est(x, "dialog")))
        return 1;
    x = attr(a, na, "style");
    if (contient(x, "display:none") || contient(x, "display: none")) return 1;
    if (classe(a, na, "|navbox|vertical-navbox|navbox-inner|mw-editsection|reference|references|reflist|"
                      "mw-references-wrap|noprint|metadata|mw-jump-link|catlinks|mw-empty-elt|shortdescription|"
                      "sr-only|screen-reader-text|visually-hidden|sharedaddy|jp-relatedposts|share|social|"
                      "comments|comment-respond|breadcrumb|breadcrumbs|newsletter|mw-cite-backlink|"
                      "printfooter|mw-indicators|sistersitebox|side-box|ambox|hatnote-icon|"))
        return 1;
    (void)L;
    return 0;
}

static void empiler(Lecteur *L, const char *nom, int saut)
{
    Elem *e;
    if (L->np >= PILE) return;
    e = &L->pile[L->np++];
    memset(e, 0, sizeof *e);
    strncpy(e->nom, nom, sizeof e->nom - 1);
    e->st_avant = (signed char)L->d->st;
    e->saut = (char)saut;
    e->pre_avant = (char)L->d->pre;
    if (saut) L->saut++;
}

static int prof_liste(const Lecteur *L)
{
    int i, k = 0;
    for (i = 0; i < L->np; i++) if (L->pile[i].liste) k++;
    return k;
}

static Elem *parent_nomme(Lecteur *L, const char *liste)
{
    int i;
    for (i = L->np - 1; i >= 0; i--) if (nom_est(L->pile[i].nom, liste)) return &L->pile[i];
    return NULL;
}

/* Texte, styles et liens ramenés à la longueur a */
static void couper(WebDoc *d, long a)
{
    int st = d->st;
    long k;
    d->n = a;
    while (d->nr > 1 && d->runs[d->nr - 1].debut >= a) d->nr--;
    while (d->nl && d->liens[d->nl - 1].debut >= a) d->nl--;
    d->st = d->runs ? d->runs[d->nr - 1].style : ST_TEXTE;
    for (k = 0; k < d->n && k < 2 && d->t[d->n - 1 - k] == '\r'; k++) ;
    d->lignes = d->n ? (int)k : 2;
    d->blanc = !d->n || d->t[d->n - 1] == '\r' || d->t[d->n - 1] == ' ';
    poser_style(d, st);
}

/* Intertitre sans rien dessous (ex. « Notes et références » dont la liste
 * est sautée) : retiré quand vient un intertitre de même niveau ou la fin. */
static void tete_vide(Lecteur *L, int niv)
{
    WebDoc *d = L->d;
    long i;
    if (L->tete < 0 || L->tete_fin < 0 || niv > L->tete_niv) return;
    for (i = L->tete_fin; i < d->n; i++) if (d->t[i] != '\r' && d->t[i] != ' ') { L->tete = -1; return; }
    couper(d, L->tete);
    L->tete = -1;
}

/* Fin d'un élément : ce qu'il avait changé est rendu */
static void fermer_elem(Lecteur *L, Elem *e)
{
    WebDoc *d = L->d;
    if (e->saut) { L->saut--; return; }
    if (L->saut) return;
    if (e->lien) {
        if (d->n > e->debut_lien && L->lien[0]) lien_ajout(d, e->debut_lien, d->n, L->lien);
        L->lien[0] = 0;
    }
    if (e->nom[0] == 'h' && e->nom[1] >= '1' && e->nom[1] <= '6' && !e->nom[2]) {
        web_ligne(d, 2);
        if (L->tete >= 0 && e->nom[1] > '1') L->tete_fin = d->n;
    } else if (nom_est(e->nom, "|p|blockquote|pre|table|ul|ol|dl|figure|"))
        web_ligne(d, prof_liste(L) > 0 && nom_est(e->nom, "|ul|ol|") ? 1 : 2);
    else if (nom_est(e->nom, "|div|section|article|main|header|li|dt|dd|tr|figcaption|caption|details|summary|address|center|"))
        web_ligne(d, 1);
    poser_style(d, e->st_avant);
    d->pre = e->pre_avant;
}

static void depiler_jusque(Lecteur *L, const char *nom)
{
    int i;
    for (i = L->np - 1; i >= 0; i--) if (!strcmp(L->pile[i].nom, nom)) break;
    if (i < 0) return;                                   /* fermeture orpheline : ignorée */
    while (L->np > i) fermer_elem(L, &L->pile[--L->np]);
}

/* Nom de fichier d'une image de Wikimedia (vignette ou original), décodé */
static int fichier_wiki(const char *url, char *o, size_t cap)
{
    const char *p = strstr(url, "upload.wikimedia.org/"), *f, *seg[12];
    int ns = 0, k;
    size_t i = 0;
    if (!p) return -1;
    for (f = p; *f && ns < 12; f++) if (*f == '/') seg[ns++] = f + 1;
    if (ns < 4) return -1;
    for (k = 0; k < ns; k++) if (!strncmp(seg[k], "thumb/", 6)) break;
    f = (k < ns && k + 3 < ns) ? seg[k + 3] : seg[ns - 1];     /* thumb/a/ab/NOM/250px-NOM */
    strcpy(o, "File:");
    i = 5;
    while (*f && *f != '/' && *f != '?' && i + 2 < cap) {
        if (*f == '%' && f[1] && f[2]) {
            int a = f[1] <= '9' ? f[1] - '0' : (f[1] | 32) - 'a' + 10, b = f[2] <= '9' ? f[2] - '0' : (f[2] | 32) - 'a' + 10;
            o[i++] = (char)(a * 16 + b); f += 3;
        } else { o[i++] = (*f == '_') ? ' ' : *f; f++; }
    }
    o[i] = 0;
    return i > 5 ? 0 : -1;
}

static int finit_par_image(const char *u)
{
    const char *p = u + strcspn(u, "?");
    size_t n = (size_t)(p - u);
    static const char *const ext[] = { ".jpg", ".jpeg", ".png", ".gif", ".webp" };
    int k;
    for (k = 0; k < 5; k++) {
        size_t l = strlen(ext[k]), i;
        if (n < l) continue;
        for (i = 0; i < l && (u[n - l + i] | 32) == ext[k][i]; i++) ;
        if (i == l) return 1;
    }
    return 0;
}

/* 1.0d19 : FrogFind (frogfind.com) ne montre pas les images d'un article :
 * il les liste en liens « [1] [2] » vers image.php?loc=US&i=<adresse>
 * (i : dernier paramètre, adresse brute). Renvoie l'adresse de l'image, ou NULL. */
static const char *image_frogfind(const char *u)
{
    const char *p = strstr(u, "://"), *q;
    if (!p) return NULL;
    p += 3;
    if (!strncmp(p, "www.", 4)) p += 4;
    if (strncmp(p, "frogfind.com/", 13)) return NULL;
    p += 13;
    if (strncmp(p, "image.php?", 10) && strncmp(p, "image_compressed.php?", 21)) return NULL;
    for (q = strchr(p, '?'); q; q = strchr(q + 1, '&'))
        if (q[1] == 'i' && q[2] == '=') {
            q += 3;
            return (!strncmp(q, "https://", 8) || !strncmp(q, "http://", 7)) && finit_par_image(q) ? q : NULL;
        }
    return NULL;
}

static void copier_c(char *d, const char *s, size_t cap)
{
    size_t n = strlen(s);
    if (n >= cap) n = cap - 1;
    memcpy(d, s, n);
    d[n] = 0;
}

static void image_ajout(WebDoc *d, const char *grand, const char *petit, long larg)
{
    int i;
    long g, p;
    if (d->ni >= IMAGES_MAX) return;
    for (i = 0; i < d->ni; i++) if (!strcmp(d->pool + d->img[i].grand, grand)) return;   /* déjà là */
    if (agrandir((void **)&d->img, &d->capi, d->ni + 1, sizeof(WebImage))) return;
    g = pool_ajout(d, grand, strlen(grand));
    p = (petit && strcmp(petit, grand)) ? pool_ajout(d, petit, strlen(petit)) : g;
    if (g < 0 || p < 0) return;
    d->img[d->ni].grand = g;
    d->img[d->ni].petit = p;
    d->img[d->ni].larg = larg;
    d->ni++;
}

/* <img> : adresse de l'original et d'une vignette (srcset), ou titre wiki */
static void balise_img(Lecteur *L, const Attr *a, int na)
{
    const Attr *s = attr(a, na, "src"), *ds = attr(a, na, "data-src"), *ss = attr(a, na, "srcset"),
               *w = attr(a, na, "width"), *h = attr(a, na, "height"), *alt = attr(a, na, "alt");
    char src[1024], grand[1024], petit[1024];
    long lw = 0, lh = 0, larg = 0;
    size_t i;
    if (!ds) ds = attr(a, na, "data-lazy-src");
    if (ds) s = ds;
    if (w) for (i = 0; i < w->vn && w->v[i] >= '0' && w->v[i] <= '9'; i++) lw = lw * 10 + (w->v[i] - '0');
    if (h) for (i = 0; i < h->vn && h->v[i] >= '0' && h->v[i] <= '9'; i++) lh = lh * 10 + (h->v[i] - '0');
    if ((w || h) && (lw > lh ? lw : lh) < 64) return;   /* icônes, drapeaux, pixels espions */
    if (!s || web_absolu(L->base, s->v, s->vn, src, sizeof src)) return;
    if (L->mode & WEB_WIKI) {
        char t[400];
        if (!fichier_wiki(src, t, sizeof t)) image_ajout(L->d, t, NULL, 0);
    } else {
        strcpy(grand, src);
        strcpy(petit, src);
        if (ss && !(L->mode & WEB_WIKI)) {               /* « a.jpg 300w, b.jpg 1024w » */
            long meilleur = 0, plus_petit = 1L << 30;
            int en_w = 1;                                /* largeurs « w » (pas « 2x ») : celle du grand est sûre */
            size_t k = 0;
            while (k < ss->vn) {
                size_t d0, d1;
                long v = 0;
                char u[1024];
                while (k < ss->vn && (ss->v[k] == ' ' || ss->v[k] == ',' || ss->v[k] == '\n')) k++;
                d0 = k;
                while (k < ss->vn && ss->v[k] != ' ' && ss->v[k] != ',') k++;
                d1 = k;
                while (k < ss->vn && ss->v[k] == ' ') k++;
                while (k < ss->vn && ss->v[k] >= '0' && ss->v[k] <= '9') v = v * 10 + (ss->v[k++] - '0');
                if (k >= ss->vn || (ss->v[k] | 32) != 'w') en_w = 0;
                while (k < ss->vn && ss->v[k] != ',') k++;
                if (d1 > d0 && !web_absolu(L->base, ss->v + d0, d1 - d0, u, sizeof u)) {
                    if (v > meilleur) { meilleur = v; strcpy(grand, u); }
                    if (v >= 200 && v < plus_petit) { plus_petit = v; strcpy(petit, u); }
                }
            }
            larg = en_w && meilleur > 0 && strcmp(grand, petit) ? meilleur : 0;
        }
        if (L->lien[0] && finit_par_image(L->lien) && strcmp(L->lien, grand)) {   /* <a href="grande.jpg"><img> */
            strcpy(grand, L->lien);
            larg = -1;
        }
        if (!strncmp(grand, "data:", 5) || strstr(grand, ".svg")) return;
        image_ajout(L->d, grand, petit, larg);
    }
    if (L->lien[0] && alt && alt->vn && L->d->n == L->pile[L->np - 1].debut_lien) {
        char t[200];                                     /* image seule dans un lien : son texte */
        size_t m = decoder(alt->v, alt->vn < 150 ? alt->vn : 150, t + 1, sizeof t - 2);
        t[0] = '['; t[m + 1] = ']'; t[m + 2] = 0;
        ecrire(L->d, t, m + 2);
    }
}

/* Lien : cible absolue, « wiki:Titre », ou rien */
static void cible_lien(Lecteur *L, const Attr *a, int na)
{
    const Attr *h = attr(a, na, "href");
    char u[1024];
    L->lien[0] = 0;
    if (!h || classe(a, na, "|new|image|mw-file-description|")) return;
    if ((L->mode & WEB_WIKI) && h->vn > 6 && (!memcmp(h->v, "/wiki/", 6) || !memcmp(h->v, "./", 2))) {
        size_t deb = h->v[0] == '/' ? 6 : 2, i, k = 5;
        strcpy(u, "wiki:");
        for (i = deb; i < h->vn && h->v[i] != '#' && k + 2 < sizeof u; i++) {
            if (h->v[i] == '%' && i + 2 < h->vn) {
                int x = h->v[i + 1] <= '9' ? h->v[i + 1] - '0' : (h->v[i + 1] | 32) - 'a' + 10;
                int y = h->v[i + 2] <= '9' ? h->v[i + 2] - '0' : (h->v[i + 2] | 32) - 'a' + 10;
                u[k++] = (char)(x * 16 + y); i += 2;
            } else u[k++] = h->v[i] == '_' ? ' ' : h->v[i];
        }
        u[k] = 0;
        if (k == 5) return;
        {   /* fichiers, pages spéciales, aide : pas des articles */
            static const char *const ns[] = { "File:", "Fichier:", "Image:", "Special:", "Spécial:", "Help:", "Aide:",
                                              "Template:", "Modèle:", "Talk:", "Discussion:" };
            int j;
            for (j = 0; j < 11; j++) if (!strncmp(u + 5, ns[j], strlen(ns[j]))) return;
        }
        strcpy(L->lien, u);
        return;
    }
    if (!web_absolu(L->base, h->v, h->vn, u, sizeof u)) {
        const char *o = image_frogfind(u);
        if (o) {                                         /* l'original, lu en direct ; et à l'onglet Images */
            copier_c(L->lien, o, sizeof L->lien);
            image_ajout(L->d, L->lien, L->lien, 0);
        } else strcpy(L->lien, u);
    }
}

static void ouvrir(Lecteur *L, const char *nom, const Attr *a, int na, int vide)
{
    WebDoc *d = L->d;
    Elem *e;
    static const char *const VIDES = "|br|img|hr|meta|link|input|source|wbr|area|base|col|embed|param|track|";
    int est_vide = nom_est(nom, VIDES);
    if (L->saut) { if (!est_vide && !vide) empiler(L, nom, 0); return; }
    if (a_sauter(L, nom, a, na)) { if (!est_vide && !vide) empiler(L, nom, 1); return; }

    if (!strcmp(nom, "br")) { web_ligne(d, 1); return; }
    if (!strcmp(nom, "hr")) { web_ligne(d, 1); web_texte(d, "\xE2\x80\x94\xE2\x80\x94\xE2\x80\x94\xE2\x80\x94\xE2\x80\x94", ST_AVIS); web_ligne(d, 1); return; }
    if (!strcmp(nom, "img")) { balise_img(L, a, na); return; }
    if (est_vide) return;

    /* éléments implicitement fermés */
    if (!strcmp(nom, "li") && L->np && !strcmp(L->pile[L->np - 1].nom, "li")) depiler_jusque(L, "li");
    if (!strcmp(nom, "p") && L->np && !strcmp(L->pile[L->np - 1].nom, "p")) depiler_jusque(L, "p");
    if ((!strcmp(nom, "td") || !strcmp(nom, "th")) && L->np &&
        (!strcmp(L->pile[L->np - 1].nom, "td") || !strcmp(L->pile[L->np - 1].nom, "th")))
        depiler_jusque(L, L->pile[L->np - 1].nom);
    if ((!strcmp(nom, "dt") || !strcmp(nom, "dd")) && L->np &&
        (!strcmp(L->pile[L->np - 1].nom, "dt") || !strcmp(L->pile[L->np - 1].nom, "dd")))
        depiler_jusque(L, L->pile[L->np - 1].nom);

    empiler(L, nom, 0);
    if (vide) { L->np--; return; }
    e = &L->pile[L->np - 1];

    if (nom[0] == 'h' && nom[1] >= '1' && nom[1] <= '6' && !nom[2]) {
        if (nom[1] > '1') {
            tete_vide(L, nom[1] - '0');
            L->tete = d->n; L->tete_fin = -1; L->tete_niv = nom[1] - '0';
        }
        web_ligne(d, 2);
        poser_style(d, nom[1] == '1' ? ST_GRAND : ST_TITRE);
    } else if (!strcmp(nom, "p") || !strcmp(nom, "blockquote") || !strcmp(nom, "table") || !strcmp(nom, "figure")) {
        web_ligne(d, 2);
    } else if (!strcmp(nom, "ul") || !strcmp(nom, "ol") || !strcmp(nom, "dl")) {
        web_ligne(d, prof_liste(L) > 0 ? 1 : 2);
        e->liste = (char)(nom[0] == 'o' ? 2 : 1);
    } else if (!strcmp(nom, "li")) {
        Elem *l = parent_nomme(L, "|ul|ol|");
        int k = prof_liste(L), j;
        web_ligne(d, 1);
        for (j = 1; j < k; j++) ecrire(d, "\xC2\xA0\xC2\xA0\xC2\xA0", 6);
        if (l && l->liste == 2) {
            char t[16];
            int v = ++l->num, m = 0;
            char c[8];
            do { c[m++] = (char)('0' + v % 10); v /= 10; } while (v && m < 6);
            for (j = 0; j < m; j++) t[j] = c[m - 1 - j];
            t[m] = '.'; t[m + 1] = ' '; t[m + 2] = 0;
            ecrire(d, t, (size_t)m + 2);
        } else ecrire(d, "\xE2\x80\xA2 ", 4);
        d->blanc = 1;
    } else if (!strcmp(nom, "tr")) {
        web_ligne(d, 1);
        e->cellules = 0;
    } else if (!strcmp(nom, "td") || !strcmp(nom, "th")) {
        Elem *tr = parent_nomme(L, "|tr|");
        if (tr && tr->cellules++) ecrire(d, " | ", 3);
        if (nom[1] == 'h') poser_style(d, ST_GRAS);
    } else if (!strcmp(nom, "dt")) {
        web_ligne(d, 1); poser_style(d, ST_GRAS);
    } else if (!strcmp(nom, "dd")) {
        web_ligne(d, 1); ecrire(d, "\xC2\xA0\xC2\xA0\xC2\xA0 ", 7); d->blanc = 1;
    } else if (!strcmp(nom, "pre")) {
        web_ligne(d, 2); d->pre = 1; poser_style(d, ST_CODE);
    } else if (!strcmp(nom, "figcaption") || !strcmp(nom, "caption")) {
        web_ligne(d, 1); poser_style(d, ST_AVIS);
    } else if (nom_est(nom, "|div|section|article|main|header|details|summary|address|center|")) {
        web_ligne(d, 1);
    } else if (!strcmp(nom, "a")) {
        cible_lien(L, a, na);
        if (L->lien[0]) {
            e->lien = 1;
            e->debut_lien = d->n;
            poser_style(d, ST_LIEN);
        }
    } else if (nom_est(nom, "|b|strong|")) {
        if (d->st == ST_TEXTE) poser_style(d, ST_GRAS);
    } else if (nom_est(nom, "|i|em|cite|var|dfn|")) {
        if (d->st == ST_TEXTE) poser_style(d, ST_ITALIQUE);
    } else if (nom_est(nom, "|code|kbd|samp|tt|")) {
        if (d->st != ST_LIEN) poser_style(d, ST_CODE);
    }
}

/* Texte brut d'un élément (script, style, title...) : jusqu'à </nom> */
static const char *jusque_fermeture(const char *p, const char *fin, const char *nom)
{
    size_t l = strlen(nom);
    for (; p + l + 2 < fin; p++)
        if (p[0] == '<' && p[1] == '/') {
            size_t i;
            for (i = 0; i < l && (p[2 + i] | 32) == nom[i]; i++) ;
            if (i == l) return p;
        }
    return fin;
}

static void texte_html(Lecteur *L, const char *s, size_t n)
{
    char t[2048];
    size_t i = 0;
    if (L->saut || !n) return;
    while (i < n) {                  /* par morceaux coupés sur un blanc : ni entité ni caractère coupés */
        size_t k = n - i > 1500 ? 1500 : n - i, m;
        if (k < n - i) {
            size_t j = k;
            while (j > 1000 && s[i + j] != ' ' && s[i + j] != '\n') j--;
            if (j > 1000) k = j;
            else while (k > 1000 && (((unsigned char)s[i + k] & 0xC0) == 0x80 || s[i + k - 1] == '&')) k--;
        }
        m = decoder(s + i, k, t, sizeof t);
        ecrire(L->d, t, m);
        i += k;
    }
}

/* Lit les attributs de p (après le nom) jusqu'à « > » ; renvoie la fin */
static const char *lire_attributs(const char *p, const char *fin, Attr *a, int *na, int *vide)
{
    *na = 0;
    *vide = 0;
    while (p < fin && *p != '>') {
        const char *n0;
        if (*p == '/' && p + 1 < fin && p[1] == '>') { *vide = 1; p++; break; }
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '/') { p++; continue; }
        n0 = p;
        while (p < fin && *p != '=' && *p != '>' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != '/') p++;
        if (*na < 16) { a[*na].nom = n0; a[*na].n = (size_t)(p - n0); a[*na].v = p; a[*na].vn = 0; }
        while (p < fin && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) p++;
        if (p < fin && *p == '=') {
            p++;
            while (p < fin && (*p == ' ' || *p == '\n' || *p == '\t')) p++;
            if (p < fin && (*p == '"' || *p == '\'')) {
                char q = *p++;
                const char *v0 = p;
                while (p < fin && *p != q) p++;
                if (*na < 16) { a[*na].v = v0; a[*na].vn = (size_t)(p - v0); }
                if (p < fin) p++;
            } else {
                const char *v0 = p;
                while (p < fin && *p != '>' && *p != ' ' && *p != '\t' && *p != '\n') p++;
                if (*na < 16) { a[*na].v = v0; a[*na].vn = (size_t)(p - v0); }
            }
        }
        if (*na < 16) (*na)++;                           /* 1.0d19 : majuscules gardées (attr() compare sans casse) */
    }
    return p < fin ? p + 1 : fin;
}

static void lire(Lecteur *L, const char *s, size_t n)
{
    const char *p = s, *fin = s + n, *t0 = s;
    while (p < fin) {
        const char *q;
        char nom[16];
        size_t k = 0;
        int ferme = 0;
        if (*p != '<') { p++; continue; }
        if (p + 1 >= fin) break;
        q = p + 1;
        if (*q == '/') { ferme = 1; q++; }
        if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || *q == '!' || *q == '?')) { p++; continue; }
        texte_html(L, t0, (size_t)(p - t0));
        if (*q == '!' || *q == '?') {                    /* commentaire, doctype, CDATA */
            if (!strncmp(q, "!--", 3)) {
                const char *e = strstr(q + 3, "-->");
                p = e && e < fin ? e + 3 : fin;
            } else if (!strncmp(q, "![CDATA[", 8)) {
                const char *e = strstr(q + 8, "]]>");
                if (!e || e > fin) e = fin;
                texte_html(L, q + 8, (size_t)(e - q - 8));
                p = e < fin ? e + 3 : fin;
            } else {
                while (p < fin && *p != '>') p++;
                if (p < fin) p++;
            }
            t0 = p;
            continue;
        }
        while (q < fin && k < sizeof nom - 1 && ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '-' || *q == ':')) {
            nom[k++] = (char)((*q >= 'A' && *q <= 'Z') ? *q + 32 : *q);
            q++;
        }
        nom[k] = 0;
        if (ferme) {
            while (q < fin && *q != '>') q++;
            p = q < fin ? q + 1 : fin;
            if (k < 12) depiler_jusque(L, nom);
            if (L->racine && L->np == 0) return;         /* conteneur principal fini */
        } else {
            Attr a[16];
            int na, vide;
            p = lire_attributs(q, fin, a, &na, &vide);
            if (k >= 12) { t0 = p; continue; }
            if (!strcmp(nom, "title") || !strcmp(nom, "script") || !strcmp(nom, "style") ||
                !strcmp(nom, "textarea") || !strcmp(nom, "xmp")) {
                const char *e = jusque_fermeture(p, fin, nom);
                if (nom[0] == 't' && nom[1] == 'i' && !L->d->titre[0]) {
                    size_t m = decoder(p, (size_t)(e - p) < 600 ? (size_t)(e - p) : 600, L->d->titre, sizeof L->d->titre);
                    (void)m;
                }
                p = e;
                while (p < fin && *p != '>') p++;
                if (p < fin) p++;
            } else ouvrir(L, nom, a, na, vide);
        }
        t0 = p;
    }
    texte_html(L, t0, (size_t)(fin - t0));
    while (L->np) fermer_elem(L, &L->pile[--L->np]);
}

/* Windows-1252 / ISO-8859-1 -> UTF-8 (malloc) */
static char *depuis_latin(const char *s, size_t n, size_t *on)
{
    static const unsigned short w[32] = { 0x20AC,'?',0x201A,0x192,0x201E,0x2026,0x2020,0x2021,0x2C6,0x2030,0x160,
        0x2039,0x152,'?',0x17D,'?','?',0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x2DC,0x2122,0x161,0x203A,0x153,'?',0x17E,0x178 };
    char *o = (char *)cv_mem_malloc(n * 3 + 1);
    size_t i, k = 0;
    if (!o) return NULL;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        unsigned long v = c >= 0x80 && c < 0xA0 ? w[c - 0x80] : c;
        k += (size_t)utf8(v, o + k);
    }
    o[k] = 0;
    *on = k;
    return o;
}

/* Le conteneur du contenu principal : début de son élément, ou NULL */
static const char *conteneur(const char *s, size_t n)
{
    static const char *const indices[] = { "class=\"entry-content", "itemprop=\"articleBody\"", "class=\"post-content",
                                           "class=\"article-body", "<article", "<main", "id=\"mw-content-text\"",
                                           "id=\"content\"", "id=\"main\"", "<body" };
    size_t k;
    for (k = 0; k < sizeof indices / sizeof indices[0]; k++) {
        const char *p = s, *fin = s + n, *t;
        size_t l = strlen(indices[k]);
        for (t = NULL; p + l <= fin; p++)
            if ((*p | 32) == (indices[k][0] | 32) && !strncmp(p, indices[k], l)) { t = p; break; }
        if (!t) continue;
        if (*t != '<') while (t > s && *t != '<') t--;   /* début de l'élément qui porte l'attribut */
        return t;
    }
    return NULL;
}

int web_html(WebDoc *d, const char *html, size_t n, const char *base, int mode)
{
    static Lecteur L;                                    /* 200 éléments : hors de la pile */
    char *conv = NULL;
    size_t i, m = n < 2048 ? n : 2048;
    const char *debut = html;
    /* jeu de caractères annoncé dans les 2 premiers Ko */
    for (i = 0; i + 10 < m; i++)
        if ((html[i] | 32) == 'c' && !strncmp(html + i, "charset=", 8)) {
            const char *c = html + i + 8;
            if (*c == '"' || *c == '\'') c++;
            if (!strncmp(c, "iso-8859-1", 10) || !strncmp(c, "ISO-8859-1", 10) || !strncmp(c, "windows-1252", 12) ||
                !strncmp(c, "Windows-1252", 12) || !strncmp(c, "latin1", 6)) {
                size_t on;
                conv = depuis_latin(html, n, &on);
                if (!conv) return -1;
                html = conv; n = on;
            }
            break;
        }
    if (!conv && !fmt_est_utf8((const unsigned char *)html, n)) {      /* ni l'un ni l'autre : Windows-1252 */
        size_t on;
        conv = depuis_latin(html, n, &on);
        if (!conv) return -1;
        html = conv; n = on;
    }
    memset(&L, 0, sizeof L);
    L.d = d;
    L.base = base;
    L.mode = mode;
    L.tete = -1;
    debut = html;
    if (mode & WEB_PAGE) {
        const char *t = NULL, *e;
        for (i = 0; i + 7 < n && i < 200000; i++)       /* titre de la page */
            if (html[i] == '<' && (html[i + 1] | 32) == 't' && !strncmp(html + i + 1, "title", 5) &&
                (html[i + 6] == '>' || html[i + 6] == ' ')) { t = html + i; break; }
        if (t && !d->titre[0]) {
            t = strchr(t, '>');
            if (t) {
                e = jusque_fermeture(t + 1, html + n, "title");
                decoder(t + 1, (size_t)(e - t - 1) < 600 ? (size_t)(e - t - 1) : 600, d->titre, sizeof d->titre);
            }
        }
        if (d->titre[0]) {
            char *z = d->titre;                          /* blancs réduits */
            size_t a = 0, b = 0;
            int bl = 1;
            for (; z[a]; a++) {
                if (z[a] == ' ' || z[a] == '\n' || z[a] == '\t' || z[a] == '\r') { if (!bl) z[b++] = ' '; bl = 1; }
                else { z[b++] = z[a]; bl = 0; }
            }
            while (b && z[b - 1] == ' ') b--;
            z[b] = 0;
            web_ligne(d, 2);
            web_texte(d, d->titre, ST_GRAND);
            web_ligne(d, 2);
        }
        t = conteneur(html, n);
        if (t) { debut = t; L.racine = 1; }
    }
    lire(&L, debut, n - (size_t)(debut - html));
    tete_vide(&L, 1);
    if (d->plein) { web_ligne(d, 2); web_texte(d, L("(Page coupée : trop longue pour Plume.)", "(Page cut: too long for Plume.)"), ST_AVIS); }
    while (d->n > 0 && (d->t[d->n - 1] == '\r' || d->t[d->n - 1] == ' ')) d->n--;
    d->lignes = 0;
    cv_mem_free(conv);
    return d->t || d->n == 0 ? 0 : -1;
}

/* --- Flux RSS ------------------------------------------------------------- */

/* Article k (0 = premier) : début et fin de son <item> */
static int item(const char *x, size_t n, int k, const char **a, const char **b)
{
    const char *p = x, *fin = x + n;
    int i = -1;
    while (p < fin) {
        const char *q = strstr(p, "<item");
        if (!q || q >= fin) return -1;
        if (q[5] == '>' || q[5] == ' ') {
            const char *e = strstr(q, "</item>");
            if (!e || e > fin) return -1;
            if (++i == k) { *a = q; *b = e; return 0; }
            p = e + 7;
        } else p = q + 5;
    }
    return -1;
}

/* Valeur d'un champ de l'article (CDATA ou texte avec entités), malloc UTF-8 */
static char *champ(const char *a, const char *b, const char *nom, int html);

int web_rss_nombre(const char *xml, size_t n)
{
    int k = 0;
    const char *a, *b;
    while (k < 100 && !item(xml, n, k, &a, &b)) k++;
    return k;
}

/* Valeur d'un champ de l'article (CDATA ou texte avec entités), malloc UTF-8 */
static char *champ(const char *a, const char *b, const char *nom, int html)
{
    char ouv[40], fer[40];
    const char *p, *e;
    char *o;
    size_t l;
    strcpy(ouv, "<"); strcat(ouv, nom);
    strcpy(fer, "</"); strcat(fer, nom); strcat(fer, ">");
    for (p = a; (p = strstr(p, ouv)) && p < b; p++) {
        char c = p[strlen(ouv)];
        if (c == '>' || c == ' ') break;
    }
    if (!p || p >= b) return NULL;
    p = strchr(p, '>');
    if (!p || p >= b) return NULL;
    p++;
    e = strstr(p, fer);
    if (!e || e > b) return NULL;
    while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    if (!strncmp(p, "<![CDATA[", 9)) {
        const char *f = strstr(p, "]]>");
        if (!f || f > e) f = e;
        p += 9;
        l = (size_t)(f - p);
        o = (char *)cv_mem_malloc(l + 1);
        if (!o) return NULL;
        memcpy(o, p, l);
        o[l] = 0;
        return o;
    }
    l = (size_t)(e - p);
    o = (char *)cv_mem_malloc(l * 2 + 8);
    if (!o) return NULL;
    decoder(p, l, o, l * 2 + 8);                         /* entités XML (et HTML) */
    (void)html;
    return o;
}

/* Adresse (link) de l'article k, dans out ; 0 si trouvée */
int web_rss_lien(const char *xml, size_t n, int k, char *out, size_t cap)
{
    const char *a, *b;
    char *li;
    if (item(xml, n, k, &a, &b) || !(li = champ(a, b, "link", 0))) return -1;
    if (!li[0] || strlen(li) >= cap) { cv_mem_free(li); return -1; }
    strcpy(out, li);
    cv_mem_free(li);
    return 0;
}

/* Rang de l'article dont l'adresse est lien, ou -1 (flux renouvelé depuis) */
int web_rss_trouver(const char *xml, size_t n, const char *lien)
{
    char u[1024];
    int k;
    for (k = 0; k < 100; k++) {
        const char *a, *b;
        if (item(xml, n, k, &a, &b)) return -1;
        if (!web_rss_lien(xml, n, k, u, sizeof u) && !strcmp(u, lien)) return k;
    }
    return -1;
}

/* Texte seul d'un morceau de HTML, d'une ligne */
static void texte_seul(WebDoc *d, const char *h, int style)
{
    WebDoc t;
    web_init(&t);
    if (h && !web_html(&t, h, strlen(h), NULL, WEB_FRAGMENT) && t.n) {
        char u[2048];
        long i;
        size_t m;
        for (i = 0; i < t.n; i++) if (t.t[i] == '\r') t.t[i] = ' ';
        m = mr_vers_utf8(t.t, (size_t)(t.n < 600 ? t.n : 600), u, sizeof u);
        u[m] = 0;
        web_texte(d, u, style);
    }
    web_liberer(&t);
}

int web_rss_liste(WebDoc *d, const char *xml, size_t n, const char *nom_site)
{
    int k;
    const char *a, *b;
    web_texte(d, nom_site, ST_GRAND);
    web_ligne(d, 2);
    for (k = 0; !item(xml, n, k, &a, &b); k++) {
        char *ti = champ(a, b, "title", 0), *da = champ(a, b, "pubDate", 0), *au = champ(a, b, "dc:creator", 0),
             *de = champ(a, b, "description", 1), cible[16];
        strcpy(cible, "sfn:");
        cible[4] = (char)('0' + k / 10); cible[5] = (char)('0' + k % 10); cible[6] = 0;
        web_lien_texte(d, ti ? ti : "?", cible);
        web_ligne(d, 1);
        if (da || au) {
            char m[200];
            m[0] = 0;
            if (da) { strncat(m, da, 31); if (strlen(m) > 6 && !strcmp(m + strlen(m) - 6, " +0000")) m[strlen(m) - 6] = 0; }
            if (au) { if (m[0]) strcat(m, " \xE2\x80\x94 "); strncat(m, au, 80); }
            web_texte(d, m, ST_AVIS);
            web_ligne(d, 1);
        }
        if (de) texte_seul(d, de, ST_TEXTE);
        web_ligne(d, 2);
        cv_mem_free(ti); cv_mem_free(da); cv_mem_free(au); cv_mem_free(de);
    }
    return k ? 0 : -1;
}

int web_rss_article(WebDoc *d, const char *xml, size_t n, int k)
{
    const char *a, *b;
    char *ti, *da, *au, *co, *li;
    int r;
    if (item(xml, n, k, &a, &b)) return -1;
    ti = champ(a, b, "title", 0); da = champ(a, b, "pubDate", 0); au = champ(a, b, "dc:creator", 0);
    li = champ(a, b, "link", 0);
    co = champ(a, b, "content:encoded", 1);
    if (!co) co = champ(a, b, "description", 1);
    web_lien_texte(d, L("\xE2\x80\xB9 Liste des articles", "\xE2\x80\xB9 Article list"), "sfn:liste");
    web_ligne(d, 2);
    if (ti) { web_texte(d, ti, ST_GRAND); web_ligne(d, 1); strncpy(d->titre, ti, sizeof d->titre - 1); }
    if (da || au) {
        char m[200];
        m[0] = 0;
        if (da) strncat(m, da, 31);
        if (au) { if (m[0]) strcat(m, " \xE2\x80\x94 "); strncat(m, au, 80); }
        web_texte(d, m, ST_AVIS);
    }
    web_ligne(d, 2);
    r = co ? web_html(d, co, strlen(co), li, WEB_FRAGMENT) : 0;
    if (li) { web_ligne(d, 2); web_lien_texte(d, L("Lire sur le site", "Read on the website"), li); }
    cv_mem_free(ti); cv_mem_free(da); cv_mem_free(au); cv_mem_free(co); cv_mem_free(li);
    return r;
}

/* --- JSON (RocketLaunch.Live, Wikipédia) ----------------------------------- */

static int jeton(const char *js, size_t n, jsmntok_t **t)
{
    jsmn_parser p;
    int nt;
    *t = NULL;
    jsmn_init(&p);
    nt = jsmn_parse(&p, js, n, NULL, 0);
    if (nt <= 0) return 0;
    *t = (jsmntok_t *)cv_mem_malloc((size_t)nt * sizeof(jsmntok_t));
    if (!*t) return 0;
    jsmn_init(&p);
    if (jsmn_parse(&p, js, n, *t, (unsigned int)nt) < 0 || (*t)[0].type != JSMN_OBJECT) { cv_mem_free(*t); *t = NULL; return 0; }
    return nt;
}

static char *texte_de(const char *js, const jsmntok_t *t, int nt, int obj, const char *cle)
{
    int x = obj >= 0 ? json_cle(js, t, nt, obj, cle) : -1;
    return x >= 0 && t[x].type == JSMN_STRING ? json_texte(js, &t[x]) : NULL;
}

int web_rll(WebDoc *d, const char *js, size_t n)
{
    jsmntok_t *t;
    int nt = jeton(js, n, &t), r, i, k;
    if (!nt) return -1;
    r = json_cle(js, t, nt, 0, "result");
    web_texte(d, L("Prochains lancements", "Upcoming launches"), ST_GRAND);
    web_ligne(d, 2);
    if (r < 0 || t[r].type != JSMN_ARRAY) { cv_mem_free(t); return -1; }
    for (k = 0, i = r + 1; k < t[r].size && i < nt; k++, i = json_sauter(t, i, nt)) {
        char *nom = texte_de(js, t, nt, i, "name"), *ds = texte_de(js, t, nt, i, "date_str"),
             *t0 = texte_de(js, t, nt, i, "t0"), *wo = texte_de(js, t, nt, i, "win_open"),
             *de = texte_de(js, t, nt, i, "launch_description");
        int pv = json_cle(js, t, nt, i, "provider"), ve = json_cle(js, t, nt, i, "vehicle"),
            pa = json_cle(js, t, nt, i, "pad"), mi = json_cle(js, t, nt, i, "missions");
        char *fo = pv >= 0 ? texte_de(js, t, nt, pv, "name") : NULL, *la = ve >= 0 ? texte_de(js, t, nt, ve, "name") : NULL;
        char *pn = pa >= 0 ? texte_de(js, t, nt, pa, "name") : NULL, *ln = NULL, *pays = NULL;
        int lo = pa >= 0 ? json_cle(js, t, nt, pa, "location") : -1;
        if (lo >= 0) { ln = texte_de(js, t, nt, lo, "name"); pays = texte_de(js, t, nt, lo, "country"); }
        {
            char m[300];
            strcpy(m, ds ? ds : "?");
            strcat(m, " \xE2\x80\x94 ");
            strncat(m, nom ? nom : "?", 200);
            web_texte(d, m, ST_TITRE);
            web_ligne(d, 1);
        }
        if (la || fo) {
            char m[300];
            strcpy(m, L("Lanceur : ", "Vehicle: "));
            strncat(m, la ? la : "?", 100);
            if (fo) { strcat(m, " ("); strncat(m, fo, 100); strcat(m, ")"); }
            web_texte(d, m, ST_TEXTE); web_ligne(d, 1);
        }
        if (pn || ln) {
            char m[400];
            strcpy(m, L("Site : ", "Site: "));
            if (pn) strncat(m, pn, 120);
            if (ln) { if (pn) strcat(m, ", "); strncat(m, ln, 120); }
            if (pays) { strcat(m, ", "); strncat(m, pays, 60); }
            web_texte(d, m, ST_TEXTE); web_ligne(d, 1);
        }
        if (t0 || wo) {
            char m[120];
            strcpy(m, L("Heure (UTC) : ", "Time (UTC): "));
            strncat(m, t0 ? t0 : wo, 40);
            web_texte(d, m, ST_TEXTE); web_ligne(d, 1);
        }
        if (mi >= 0 && t[mi].type == JSMN_ARRAY) {
            int j, q;
            for (j = 0, q = mi + 1; j < t[mi].size && q < nt; j++, q = json_sauter(t, q, nt)) {
                char *mn = texte_de(js, t, nt, q, "name"), *md = texte_de(js, t, nt, q, "description");
                if (mn) {
                    char m[300];
                    strcpy(m, L("Mission : ", "Mission: "));
                    strncat(m, mn, 200);
                    web_texte(d, m, ST_TEXTE); web_ligne(d, 1);
                }
                if (md) { web_texte(d, md, ST_TEXTE); web_ligne(d, 1); }
                cv_mem_free(mn); cv_mem_free(md);
            }
        }
        if (de) { web_texte(d, de, ST_AVIS); web_ligne(d, 1); }
        web_ligne(d, 2);
        cv_mem_free(nom); cv_mem_free(ds); cv_mem_free(t0); cv_mem_free(wo); cv_mem_free(de);
        cv_mem_free(fo); cv_mem_free(la); cv_mem_free(pn); cv_mem_free(ln); cv_mem_free(pays);
    }
    web_texte(d, "Data by RocketLaunch.Live", ST_AVIS);
    web_lien_texte(d, "rocketlaunch.live", "https://www.rocketlaunch.live/");
    strcpy(d->titre, "RocketLaunch.Live");
    cv_mem_free(t);
    return 0;
}

/* Adresse d'un article : https://hote/wiki/Titre_avec_soulignés */
static void adresse_article(char *o, size_t cap, const char *hote, const char *ti)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t k;
    if (strlen(hote) + 16 > cap) { o[0] = 0; return; }
    strcpy(o, "https://"); strcat(o, hote); strcat(o, "/wiki/");
    for (k = strlen(o); *ti && k + 4 < cap; ti++) {
        if (*ti == ' ') o[k++] = '_';
        else if (*ti == '?' || *ti == '%' || *ti == '#') { o[k++] = '%'; o[k++] = hex[(unsigned char)*ti >> 4]; o[k++] = hex[*ti & 15]; }
        else o[k++] = *ti;
    }
    o[k] = 0;
}

int web_wiki_article(WebDoc *d, const char *js, size_t n, int *manque, const char *autre)
{
    jsmntok_t *t;
    int nt = jeton(js, n, &t), p, e, r = -1;
    *manque = 0;
    if (!nt) return -1;
    e = json_cle(js, t, nt, 0, "error");
    if (e >= 0) {
        char *code = texte_de(js, t, nt, e, "code");
        *manque = code && (!strcmp(code, "missingtitle") || !strcmp(code, "invalidtitle"));
        cv_mem_free(code);
        cv_mem_free(t);
        return -1;
    }
    p = json_cle(js, t, nt, 0, "parse");
    if (p >= 0) {
        char *ti = texte_de(js, t, nt, p, "title"), *tx = texte_de(js, t, nt, p, "text");
        int ll = json_cle(js, t, nt, p, "langlinks"), i, k;
        if (ti) {
            strncpy(d->titre, ti, sizeof d->titre - 1);
            web_texte(d, ti, ST_GRAND);
            web_ligne(d, 2);
        }
        /* le même article dans l'autre langue (fr <-> en), s'il existe */
        for (k = 0, i = ll + 1; autre && ll >= 0 && t[ll].type == JSMN_ARRAY && k < t[ll].size && i < nt;
             k++, i = json_sauter(t, i, nt)) {
            char *lg = texte_de(js, t, nt, i, "lang"), *at, h[40], u[600];
            if (lg && !strcmp(lg, autre) && ((at = texte_de(js, t, nt, i, "title")) != NULL ||
                                             (at = texte_de(js, t, nt, i, "*")) != NULL)) {   /* formatversion 2, 1 */
                strncpy(h, autre, 8); h[8] = 0; strcat(h, ".wikipedia.org");
                adresse_article(u, sizeof u, h, at);
                web_texte(d, !strcmp(autre, "en") ? L("Version anglaise :", "English version:")
                                                  : L("Version fran\xC3\xA7" "aise :", "French version:"), ST_AVIS);
                web_lien_texte(d, at, u);
                web_ligne(d, 2);
                cv_mem_free(at);
                k = t[ll].size;
            }
            cv_mem_free(lg);
        }
        if (tx) r = web_html(d, tx, strlen(tx), NULL, WEB_FRAGMENT | WEB_WIKI);
        cv_mem_free(ti); cv_mem_free(tx);
    }
    cv_mem_free(t);
    return r;
}

int web_wiki_resultats(WebDoc *d, const char *js, size_t n, const char *cherche, const char *hote, const char *section)
{
    jsmntok_t *t;
    int nt = jeton(js, n, &t), q, s, i, k;
    char m[300];
    if (!nt) return -1;
    q = json_cle(js, t, nt, 0, "query");
    s = q >= 0 ? json_cle(js, t, nt, q, "search") : -1;
    strcpy(m, L("Recherche : ", "Search: "));
    strncat(m, cherche, 200);
    if (!d->n) { web_texte(d, m, ST_GRAND); web_ligne(d, 2); }
    if (section) { web_texte(d, section, ST_TITRE); web_ligne(d, 2); }
    if (s < 0 || t[s].type != JSMN_ARRAY || !t[s].size) {
        web_texte(d, L("Aucun article trouv\xC3\xA9.", "No article found."), ST_AVIS);
        cv_mem_free(t);
        return 0;
    }
    for (k = 0, i = s + 1; k < t[s].size && i < nt; k++, i = json_sauter(t, i, nt)) {
        char *ti = texte_de(js, t, nt, i, "title"), *sn = texte_de(js, t, nt, i, "snippet"), c[600];
        if (ti) {
            if (hote) adresse_article(c, sizeof c, hote, ti);      /* autre Wikipédia : adresse entière */
            else { strcpy(c, "wiki:"); strncat(c, ti, 280); }
            web_lien_texte(d, ti, c);
            web_ligne(d, 1);
        }
        if (sn) { texte_seul(d, sn, ST_AVIS); web_ligne(d, 1); }
        web_ligne(d, 2);
        cv_mem_free(ti); cv_mem_free(sn);
    }
    strcpy(d->titre, m);
    cv_mem_free(t);
    return 0;
}

/* --- Pages et liens ------------------------------------------------------- */

const char *web_lien(const WebDoc *d, long off)
{
    long i;
    for (i = 0; i < d->nl; i++)
        if (off >= d->liens[i].debut && off < d->liens[i].fin) return d->pool + d->liens[i].cible;
    return NULL;
}

long web_fin_page(const WebDoc *d, long a)
{
    long b = a + WEB_PAGE_MAX, i;
    if (b >= d->n) return d->n;
    for (i = b; i > a + WEB_PAGE_MAX / 2; i--)           /* après une ligne vide, sinon une fin de ligne */
        if (d->t[i - 1] == '\r' && d->t[i - 2] == '\r') return i;
    for (i = b; i > a + WEB_PAGE_MAX / 2; i--) if (d->t[i - 1] == '\r') return i;
    return b;
}

/* Ajoute [a, b) de s à la fin de v, liens et styles compris */
int web_ajouter(WebDoc *v, const WebDoc *s, long a, long b)
{
    long i, o = v->n, c, k;
    int st = ST_TEXTE;
    if (b > s->n) b = s->n;
    if (a < 0 || a > b) return -1;
    for (i = 0; i < s->nr && s->runs[i].debut <= a; i++) st = s->runs[i].style;
    poser_style(v, st);
    for (; i < s->nr && s->runs[i].debut < b; i++) {
        c = v->n - o;
        octets(v, s->t + a + c, s->runs[i].debut - a - c);
        poser_style(v, s->runs[i].style);
    }
    c = v->n - o;
    octets(v, s->t + a + c, b - a - c);
    for (i = 0; i < s->nl; i++)
        if (s->liens[i].fin > a && s->liens[i].debut < b)
            lien_ajout(v, (s->liens[i].debut > a ? s->liens[i].debut : a) - a + o,
                       (s->liens[i].fin < b ? s->liens[i].fin : b) - a + o, s->pool + s->liens[i].cible);
    if (!v->titre[0]) memcpy(v->titre, s->titre, sizeof v->titre);
    poser_style(v, ST_TEXTE);
    for (k = 0; k < v->n && k < 2 && v->t[v->n - 1 - k] == '\r'; k++) ;
    v->lignes = v->n ? (int)k : 2;
    v->blanc = 1;
    return v->plein ? -1 : 0;
}

int web_tranche(const WebDoc *s, long a, long b, WebDoc *v)
{
    web_init(v);
    return web_ajouter(v, s, a, b);
}

/* --- 1.0d19 : ressources d'une page (visite complète) ---------------------
 * Ce qu'un navigateur demanderait après le HTML : feuilles de style, polices,
 * icône, images de fond et images de la page. Rien n'est affiché : web.c
 * les demande puis les oublie (espacelollini.com, dont le serveur distingue
 * ainsi un lecteur d'un robot). */

/* Extension de u (avant ? et #) dans liste « |a|b| » ? */
static int ext_dans(const char *u, const char *liste)
{
    size_t n = strcspn(u, "?#"), d = n, i;
    char e[12];
    while (d > 0 && u[d - 1] != '.' && u[d - 1] != '/') d--;
    if (d == 0 || u[d - 1] != '.' || n == d || n - d > 8) return 0;
    e[0] = '|';
    for (i = 0; i < n - d; i++) e[1 + i] = (char)(u[d + i] >= 'A' && u[d + i] <= 'Z' ? u[d + i] + 32 : u[d + i]);
    e[1 + i] = '|';
    e[2 + i] = 0;
    return strstr(liste, e) != NULL;
}

#define EXT_IMAGES "|gif|jpg|jpeg|png|webp|ico|bmp|"
#define EXT_POLICES "|woff2|woff|ttf|otf|eot|"

/* url(a), url('a'), url("a") ou "a" : adresse brute dans o ; renvoie la fin */
static const char *css_adresse(const char *p, const char *fin, char *o, size_t cap)
{
    const char *d;
    size_t n;
    int url = 0;
    o[0] = 0;
    while (p < fin && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    if (fin - p > 4 && (p[0] | 32) == 'u' && (p[1] | 32) == 'r' && (p[2] | 32) == 'l' && p[3] == '(') { p += 4; url = 1; }
    while (p < fin && (*p == ' ' || *p == '\t')) p++;
    if (p < fin && (*p == '"' || *p == '\'')) {
        char q = *p++;
        d = p;
        while (p < fin && *p != q && *p != '\n') p++;
        n = (size_t)(p - d);
        if (p < fin) p++;
    } else if (url) {
        d = p;
        while (p < fin && *p != ')' && *p != ' ' && *p != '\n') p++;
        n = (size_t)(p - d);
    } else return p;
    if (url) { while (p < fin && *p != ')') p++; if (p < fin) p++; }
    if (n && n < cap) { memcpy(o, d, n); o[n] = 0; }
    return p;
}

static int donner(const char *base, const char *brute, char genre, WebRessource f, void *ctx)
{
    char u[1024];
    if (!brute[0] || web_absolu(base, brute, strlen(brute), u, sizeof u)) return 0;
    if (genre == 'i' && !ext_dans(u, EXT_IMAGES)) return 0;
    f(ctx, genre, u);
    return 1;
}

/* Police préférée d'un navigateur récent : woff2, puis woff, ttf/otf, eot */
static int rang_police(const char *u)
{
    return ext_dans(u, "|woff2|") ? 4 : ext_dans(u, "|woff|") ? 3 : ext_dans(u, "|ttf|otf|") ? 2 :
           ext_dans(u, "|eot|") ? 1 : 0;
}

int web_css(const char *css, size_t n, const char *base, WebRessource f, void *ctx)
{
    const char *p = css, *fin = css + n;
    int k = 0, bloc_police = 0, prof = 0, rang = 0;
    char a[1024], police[1024];
    while (p < fin) {
        if (p + 1 < fin && p[0] == '/' && p[1] == '*') {           /* commentaire */
            p += 2;
            while (p + 1 < fin && !(p[0] == '*' && p[1] == '/')) p++;
            p += 2;
            continue;
        }
        if (*p == '@') {
            if (fin - p > 7 && !strncmp(p, "@import", 7)) {
                p = css_adresse(p + 7, fin, a, sizeof a);
                k += donner(base, a, 'c', f, ctx);
                continue;
            }
            if (fin - p > 10 && !strncmp(p, "@font-face", 10)) { bloc_police = 1; rang = 0; police[0] = 0; p += 10; continue; }
        }
        if (*p == '{') prof++;
        if (*p == '}') {                                        /* fin d'un @font-face : une police demandée, */
            if (prof) prof--;                                   /* celle qu'un navigateur récent choisirait */
            if (!prof && bloc_police) { if (rang) k += donner(base, police, 'f', f, ctx); bloc_police = 0; }
        }
        if (bloc_police && fin - p > 4 && (p[0] | 32) == 'u' && (p[1] | 32) == 'r' && (p[2] | 32) == 'l' && p[3] == '(') {
            p = css_adresse(p, fin, a, sizeof a);
            if (rang_police(a) > rang) { rang = rang_police(a); strcpy(police, a); }
            continue;
        }
        if (!bloc_police && fin - p > 4 && (p[0] | 32) == 'u' && (p[1] | 32) == 'r' && (p[2] | 32) == 'l' && p[3] == '(') {
            p = css_adresse(p, fin, a, sizeof a);
            k += donner(base, a, 'i', f, ctx);
            continue;
        }
        p++;
    }
    return k;
}

int web_ressources(const char *html, size_t n, const char *base, WebRessource f, void *ctx)
{
    const char *p = html, *fin = html + n;
    int k = 0;
    while (p < fin) {
        const char *q;
        char nom[12];
        size_t l = 0;
        Attr a[16];
        int na, vide;
        if (*p != '<') { p++; continue; }
        q = p + 1;
        if (fin - q > 3 && !strncmp(q, "!--", 3)) {                 /* commentaire : sauté entier */
            for (q += 3; q + 2 < fin && !(q[0] == '-' && q[1] == '-' && q[2] == '>'); q++) ;
            p = q + 3;
            continue;
        }
        while (q < fin && l < sizeof nom - 1 && ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9'))) {
            nom[l++] = (char)(*q >= 'A' && *q <= 'Z' ? *q + 32 : *q);
            q++;
        }
        nom[l] = 0;
        if (!l) { p++; continue; }
        p = lire_attributs(q, fin, a, &na, &vide);
        if (!strcmp(nom, "script")) {                               /* son texte n'est pas du HTML */
            p = jusque_fermeture(p, fin, "script");
            continue;
        }
        if (!strcmp(nom, "style")) {
            const char *e = jusque_fermeture(p, fin, "style");
            k += web_css(p, (size_t)(e - p), base, f, ctx);
            p = e;
            continue;
        }
        if (!strcmp(nom, "link")) {
            const Attr *rel = attr(a, na, "rel"), *h = attr(a, na, "href");
            char r[64], b[1024];
            size_t i;
            if (!rel || !h || rel->vn >= sizeof r || h->vn >= sizeof b) continue;
            for (i = 0; i < rel->vn; i++) r[i] = (char)(rel->v[i] >= 'A' && rel->v[i] <= 'Z' ? rel->v[i] + 32 : rel->v[i]);
            r[i] = 0;
            memcpy(b, h->v, h->vn); b[h->vn] = 0;
            if (strstr(r, "stylesheet") && !strstr(r, "alternate")) k += donner(base, b, 'c', f, ctx);
            else if (strstr(r, "icon")) k += donner(base, b, 'i', f, ctx);
            continue;
        }
        {   /* images : <img src>, <input type=image src>, attribut background (tableaux anciens) */
            const Attr *s = NULL, *bg = attr(a, na, "background");
            char b[1024];
            if (!strcmp(nom, "img")) { s = attr(a, na, "data-src"); if (!s) s = attr(a, na, "src"); }
            else if (!strcmp(nom, "input")) { const Attr *t = attr(a, na, "type"); if (t && t->vn == 5 && !strncmp(t->v, "image", 5)) s = attr(a, na, "src"); }
            if (s && s->vn && s->vn < sizeof b) {
                memcpy(b, s->v, s->vn); b[s->vn] = 0;
                k += donner(base, b, 'g', f, ctx);
            }
            if (bg && bg->vn && bg->vn < sizeof b) {
                memcpy(b, bg->v, bg->vn); b[bg->vn] = 0;
                k += donner(base, b, 'i', f, ctx);
            }
        }
    }
    return k;
}
