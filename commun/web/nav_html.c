/* nav_html.c - voir nav_html.h */
#include <string.h>
#include <stdlib.h>
#include "nav_html.h"
#include "nav_css.h"            /* nav_css_utile : propriétés gardées dans style="" */
#include "cv_core.h"            /* cv_mem_* : gros blocs en mémoire temporaire */

/* --- Balises connues ------------------------------------------------------ */

static const struct { const char *nom; unsigned char props; } BAL[T_NB] = {
    {"",0},{"a",0},{"abbr",0},{"address",1},{"area",2},{"article",1},{"aside",1},{"audio",0},{"b",0},
    {"base",2},{"big",0},{"blockquote",1},{"body",1},{"br",2},{"button",0},{"canvas",0},{"caption",1},
    {"center",1},{"cite",0},{"code",0},{"col",2},{"colgroup",0},{"dd",1},{"del",0},{"details",1},
    {"dfn",0},{"dialog",1},{"dir",1},{"div",1},{"dl",1},{"dt",1},{"em",0},{"embed",2},{"fieldset",1},
    {"figcaption",1},{"figure",1},{"font",0},{"footer",1},{"form",1},{"frame",2},{"frameset",1},
    {"h1",1},{"h2",1},{"h3",1},{"h4",1},{"h5",1},{"h6",1},{"head",0},{"header",1},{"hgroup",1},
    {"hr",3},{"html",1},{"i",0},{"iframe",4},{"img",2},{"input",2},{"ins",0},{"kbd",0},{"label",0},
    {"legend",1},{"li",1},{"link",2},{"main",1},{"map",0},{"mark",0},{"math",0},{"menu",1},{"meta",2},
    {"nav",1},{"nobr",0},{"noembed",4},{"noframes",0},{"noscript",0},{"object",0},{"ol",1},
    {"optgroup",0},{"option",0},{"p",1},{"param",2},{"picture",0},{"pre",1},{"q",0},{"s",0},{"samp",0},
    {"script",4},{"search",1},{"section",1},{"select",0},{"small",0},{"source",2},{"span",0},
    {"strike",0},{"strong",0},{"style",4},{"sub",0},{"summary",1},{"sup",0},{"svg",0},{"table",1},
    {"tbody",1},{"td",1},{"template",0},{"textarea",4},{"tfoot",1},{"th",1},{"thead",1},{"time",0},
    {"title",4},{"tr",1},{"track",2},{"tt",0},{"u",0},{"ul",1},{"var",0},{"video",0},{"wbr",2}
};

int nav_egal(const char *s, int n, const char *mot)
{
    int k;
    for (k = 0; k < n; k++) {
        char c = s[k];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (!mot[k] || c != mot[k]) return 0;
    }
    return mot[n] == 0;
}

int nav_balise(const char *nom, int n)
{
    /* la table est triée : on saute directement à la première lettre */
    static short debut[27];
    static int pret = 0;
    int c, k;
    if (!pret) {
        for (c = 0, k = 1; c < 26; c++) {
            while (k < T_NB && BAL[k].nom[0] < 'a' + c) k++;
            debut[c] = (short)k;
        }
        debut[26] = T_NB;
        pret = 1;
    }
    if (n <= 0 || n > 10) return T_AUTRE;
    c = nom[0] | 32;
    if (c < 'a' || c > 'z') return T_AUTRE;
    for (k = debut[c - 'a']; k < debut[c - 'a' + 1]; k++)
        if (nav_egal(nom, n, BAL[k].nom)) return k;
    return T_AUTRE;
}
int nav_balise_props(int t) { return BAL[t].props; }
const char *nav_balise_nom(int t) { return BAL[t].nom; }

unsigned long nav_empreinte(const char *s, size_t n)
{
    unsigned long h = 2166136261UL;
    while (n--) {
        unsigned char c = (unsigned char)*s++;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        h = ((h ^ c) * 16777619UL) & 0xFFFFFFFFUL;
    }
    return h ? h : 1;                             /* 0 veut dire « aucun » */
}

/* --- Entités -------------------------------------------------------------- */

static const char *const LATIN1[96] = {           /* U+00A0 à U+00FF, dans l'ordre */
    "nbsp","iexcl","cent","pound","curren","yen","brvbar","sect","uml","copy","ordf","laquo","not","shy","reg","macr",
    "deg","plusmn","sup2","sup3","acute","micro","para","middot","cedil","sup1","ordm","raquo","frac14","frac12","frac34","iquest",
    "Agrave","Aacute","Acirc","Atilde","Auml","Aring","AElig","Ccedil","Egrave","Eacute","Ecirc","Euml","Igrave","Iacute","Icirc","Iuml",
    "ETH","Ntilde","Ograve","Oacute","Ocirc","Otilde","Ouml","times","Oslash","Ugrave","Uacute","Ucirc","Uuml","Yacute","THORN","szlig",
    "agrave","aacute","acirc","atilde","auml","aring","aelig","ccedil","egrave","eacute","ecirc","euml","igrave","iacute","icirc","iuml",
    "eth","ntilde","ograve","oacute","ocirc","otilde","ouml","divide","oslash","ugrave","uacute","ucirc","uuml","yacute","thorn","yuml" };
static const struct { const char *nom; unsigned short cp; } AUTRES[] = {
    {"amp",38},{"lt",60},{"gt",62},{"quot",34},{"apos",39},{"AMP",38},{"LT",60},{"GT",62},{"QUOT",34},
    {"ndash",0x2013},{"mdash",0x2014},{"lsquo",0x2018},{"rsquo",0x2019},{"sbquo",0x201A},{"ldquo",0x201C},
    {"rdquo",0x201D},{"bdquo",0x201E},{"hellip",0x2026},{"bull",0x2022},{"euro",0x20AC},{"trade",0x2122},
    {"OElig",0x152},{"oelig",0x153},{"Scaron",0x160},{"scaron",0x161},{"Yuml",0x178},{"fnof",0x192},
    {"ensp",0x2002},{"emsp",0x2003},{"thinsp",0x2009},{"zwnj",0x200C},{"zwj",0x200D},{"dagger",0x2020},
    {"Dagger",0x2021},{"permil",0x2030},{"lsaquo",0x2039},{"rsaquo",0x203A},{"larr",0x2190},{"rarr",0x2192},
    {"uarr",0x2191},{"darr",0x2193},{"rArr",0x21D2},{"lArr",0x21D0},{"harr",0x2194},{"minus",0x2212},
    {"infin",0x221E},{"asymp",0x2248},{"ne",0x2260},{"le",0x2264},{"ge",0x2265},{"sum",0x2211},{"prod",0x220F},
    {"radic",0x221A},{"int",0x222B},{"part",0x2202},{"pi",0x3C0},{"Omega",0x3A9},{"alpha",0x3B1},{"beta",0x3B2},
    {"gamma",0x3B3},{"delta",0x3B4},{"mu",0x3BC},{"sigma",0x3C3},{"lambda",0x3BB},{"prime",0x2032},{"Prime",0x2033},
    {"tilde",0x2DC},{"circ",0x2C6},{"loz",0x25CA},{"middot",0xB7},{"colon",58},{"comma",44},{"period",46},
    {"lpar",40},{"rpar",41},{"num",35},{"nbsp",0xA0},{"check",0x2713},{"star",0x2606},{"starf",0x2605},
    {"hyphen",0x2010},{"horbar",0x2015},{"sol",47},{"lowbar",95},{"excl",33},{"quest",63},{"semi",59},
    {"commat",64},{"lsqb",91},{"rsqb",93},{"verbar",124},{"vert",124},{"dollar",36},{"percnt",37},{"plus",43},
    {"equals",61},{"ast",42},{"NewLine",10},{"Tab",9},{"zwsp",0x200B},{"rang",0x27E9},{"lang",0x27E8} };

/* Windows-1252, 0x80 à 0x9F : les vieux sites écrivent « &#146; » pour ’ */
static const unsigned short CP1252[32] = {
    0x20AC,0,0x201A,0x192,0x201E,0x2026,0x2020,0x2021,0x2C6,0x2030,0x160,0x2039,0x152,0,0x17D,0,
    0,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x2DC,0x2122,0x161,0x203A,0x153,0,0x17E,0x178 };

int nav_utf8(unsigned long v, char *o)
{
    if (v < 0x80) { o[0] = (char)v; return 1; }
    if (v < 0x800) { o[0] = (char)(0xC0 | (v >> 6)); o[1] = (char)(0x80 | (v & 63)); return 2; }
    if (v < 0x10000) {
        o[0] = (char)(0xE0 | (v >> 12)); o[1] = (char)(0x80 | ((v >> 6) & 63)); o[2] = (char)(0x80 | (v & 63));
        return 3;
    }
    o[0] = (char)(0xF0 | ((v >> 18) & 7)); o[1] = (char)(0x80 | ((v >> 12) & 63));
    o[2] = (char)(0x80 | ((v >> 6) & 63)); o[3] = (char)(0x80 | (v & 63));
    return 4;
}

int nav_entite(const char *p, const char *fin, unsigned long *cp)
{
    const char *q = p + 1;
    int k, n;
    if (q >= fin || *p != '&') return 0;
    if (*q == '#') {
        unsigned long v = 0;
        int hexa = 0, ch = 0;
        q++;
        if (q < fin && (*q == 'x' || *q == 'X')) { hexa = 1; q++; }
        while (q < fin && ch < 9) {
            int c = *q, d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (hexa && (c | 32) >= 'a' && (c | 32) <= 'f') d = (c | 32) - 'a' + 10;
            else break;
            v = v * (hexa ? 16 : 10) + (unsigned long)d;
            if (v > 0x10FFFF) v = 0xFFFD;
            q++; ch++;
        }
        if (!ch) return 0;
        if (v >= 0x80 && v < 0xA0) v = CP1252[v - 0x80] ? CP1252[v - 0x80] : ' ';
        if (v == 0 || (v >= 0xD800 && v < 0xE000)) v = 0xFFFD;
        *cp = v;
        if (q < fin && *q == ';') q++;
        return (int)(q - p);
    }
    for (n = 0; q + n < fin && n < 9 && ((q[n] | 32) >= 'a' && (q[n] | 32) <= 'z' ? 1 : (n && q[n] >= '0' && q[n] <= '9')); n++) ;
    if (n < 2) return 0;
    for (; n >= 2; n--) {                          /* « &copy2026 » : le plus long nom connu */
        int pv = q + n < fin && q[n] == ';';
        for (k = 0; k < (int)(sizeof AUTRES / sizeof AUTRES[0]); k++)
            if (!strncmp(AUTRES[k].nom, q, (size_t)n) && !AUTRES[k].nom[n]) {
                if (!pv && AUTRES[k].cp > 62) break;        /* sans « ; » : seulement les anciennes */
                *cp = AUTRES[k].cp; return n + 1 + pv;
            }
        for (k = 0; k < 96; k++)
            if (!strncmp(LATIN1[k], q, (size_t)n) && !LATIN1[k][n]) { *cp = 0xA0 + (unsigned)k; return n + 1 + pv; }
        if (pv) break;                              /* nom fermé par « ; » et inconnu */
    }
    return 0;
}

size_t nav_decoder(const char *s, size_t n, char *o, size_t cap)
{
    const char *fin = s + n;
    size_t k = 0;
    while (s < fin && k + 1 < cap) {                    /* b4 : une réserve de 5 octets coupait « post » en « pos » : formulaires partis en GET */
        unsigned long cp;
        int e;
        if (*s == '&' && (e = nav_entite(s, fin, &cp)) > 0) { if (k + 5 > cap) break; k += (size_t)nav_utf8(cp, o + k); s += e; }
        else o[k++] = *s++;
    }
    if (cap) o[k] = 0;
    return k;
}

/* --- Lecteur de balises --------------------------------------------------- */

static int blanc(int c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f'; }
static int lettre(int c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }

void nav_jetons(NavJeton *j, const char *s, size_t n)
{
    memset(j, 0, sizeof *j);
    j->p = s; j->fin = s + n;
}

/* « </nom » en p ? */
static int fermeture_de(const char *p, const char *fin, int tag)
{
    const char *nom = BAL[tag].nom;
    int n = (int)strlen(nom);
    if (fin - p < n + 2 || p[0] != '<' || p[1] != '/' || !nav_egal(p + 2, n, nom)) return 0;
    return p + 2 + n >= fin || blanc(p[2 + n]) || p[2 + n] == '>' || p[2 + n] == '/';
}

int nav_jeton(NavJeton *j)
{
    const char *p = j->p, *fin = j->fin;
    if (j->brut) {                                  /* contenu d'un <script>, <style>... */
        const char *q = p;
        while (q < fin) {
            q = (const char *)memchr(q, '<', (size_t)(fin - q));
            if (!q) { q = fin; break; }
            if (fermeture_de(q, fin, j->brut)) break;
            q++;
        }
        j->brut = 0;
        if (q > p) { j->txt = p; j->txt_fin = q; j->p = q; return j->genre = NJ_TEXTE; }
    }
    for (;;) {
        const char *q;
        if (p >= fin) { j->p = p; return j->genre = NJ_FIN; }
        if (*p != '<') {
            q = (const char *)memchr(p, '<', (size_t)(fin - p));
            if (!q) q = fin;
            j->txt = p; j->txt_fin = q; j->p = q;
            return j->genre = NJ_TEXTE;
        }
        if (p + 1 >= fin) { j->p = fin; return j->genre = NJ_FIN; }
        if (p[1] == '!') {                          /* commentaire, <!DOCTYPE>, <![CDATA[ */
            if (fin - p >= 4 && p[2] == '-' && p[3] == '-') {
                q = p + 4;
                if (q < fin && *q == '>') { p = q + 1; continue; }
                while (q + 2 < fin && !(q[0] == '-' && q[1] == '-' && q[2] == '>')) q++;
                p = q + 2 < fin ? q + 3 : fin;
            } else {
                q = (const char *)memchr(p, '>', (size_t)(fin - p));
                p = q ? q + 1 : fin;
            }
            continue;
        }
        if (p[1] == '?') {
            q = (const char *)memchr(p, '>', (size_t)(fin - p));
            p = q ? q + 1 : fin;
            continue;
        }
        if (lettre(p[1]) || (p[1] == '/' && p + 2 < fin && lettre(p[2]))) {
            int ferme = p[1] == '/', gui = 0;
            q = p + 1 + ferme;
            j->nom = q;
            while (q < fin && !blanc(*q) && *q != '>' && *q != '/') q++;
            j->nom_n = (int)(q - j->nom);
            j->tag = nav_balise(j->nom, j->nom_n);
            j->att = q;
            /* fin de la balise : un « > » entre guillemets d'une valeur ne compte pas */
            while (q < fin) {
                if (gui) { if (*q == gui) gui = 0; }
                else if (*q == '>') break;
                else if ((*q == '"' || *q == '\'')) {
                    const char *r = q;
                    while (r > j->att && blanc(r[-1])) r--;
                    if (r > j->att && r[-1] == '=') gui = *q;
                }
                q++;
            }
            if (gui) {                              /* guillemet jamais refermé : jusqu'au premier « > » */
                q = (const char *)memchr(j->att, '>', (size_t)(fin - j->att));
                if (!q) q = fin;
            }
            j->att_fin = q;
            j->p = q < fin ? q + 1 : fin;
            j->genre = ferme ? NJ_FERME : NJ_OUVRE;
            if (!ferme && (BAL[j->tag].props & TB_BRUT) &&
                !(j->tag == T_IFRAME && j->att_fin > j->att && j->att_fin[-1] == '/')) j->brut = j->tag;
            return j->genre;
        }
        if (p[1] == '/') {                          /* « </> » ou « </ » */
            q = (const char *)memchr(p, '>', (size_t)(fin - p));
            p = q ? q + 1 : fin;
            continue;
        }
        /* « < » isolé : du texte */
        q = (const char *)memchr(p + 1, '<', (size_t)(fin - p - 1));
        if (!q) q = fin;
        j->txt = p; j->txt_fin = q; j->p = q;
        return j->genre = NJ_TEXTE;
    }
}

int nav_att_suivant(const char **pp, const char *fin, const char **nom, int *nn, const char **val, int *vn)
{
    const char *p = *pp;
    while (p < fin && (blanc(*p) || *p == '/')) p++;
    if (p >= fin) { *pp = p; return 0; }
    *nom = p;
    while (p < fin && !blanc(*p) && *p != '=' && *p != '/') p++;
    if (p == *nom) p++;                             /* « = » isolé : on avance quand même */
    *nn = (int)(p - *nom);
    *val = p; *vn = 0;
    {
        const char *q = p;
        while (q < fin && blanc(*q)) q++;
        if (q < fin && *q == '=') {
            q++;
            while (q < fin && blanc(*q)) q++;
            if (q < fin && (*q == '"' || *q == '\'')) {
                char g = *q++;
                *val = q;
                while (q < fin && *q != g) q++;
                *vn = (int)(q - *val);
                p = q < fin ? q + 1 : fin;
            } else {
                *val = q;
                while (q < fin && !blanc(*q)) q++;
                *vn = (int)(q - *val);
                p = q;
            }
        }
    }
    *pp = p;
    return 1;
}

int nav_att(const char *a, const char *fin, const char *cherche, char *out, size_t cap)
{
    const char *nom, *val;
    int nn, vn;
    while (nav_att_suivant(&a, fin, &nom, &nn, &val, &vn))
        if (nav_egal(nom, nn, cherche)) {
            size_t k;
            while (vn && blanc(*val)) { val++; vn--; }
            while (vn && blanc(val[vn - 1])) vn--;
            if (!cap) return vn;
            k = nav_decoder(val, (size_t)vn, out, cap);
            return (int)k;
        }
    return -1;
}

int nav_att_nombre(const char *a, const char *fin, const char *nom, int *pourcent)
{
    char t[24];
    int k, v = 0;
    if (pourcent) *pourcent = 0;
    if (nav_att(a, fin, nom, t, sizeof t) < 1) return -1;
    if (t[0] < '0' || t[0] > '9') return -1;
    for (k = 0; t[k] >= '0' && t[k] <= '9' && v < 100000; k++) v = v * 10 + (t[k] - '0');
    if (pourcent && strchr(t + k, '%')) *pourcent = 1;
    return v;
}

/* --- Jeux de caractères --------------------------------------------------- */

int nav_est_utf8(const char *s, size_t n)
{
    const unsigned char *p = (const unsigned char *)s, *fin = p + n;
    while (p < fin) {
        int k, l = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 0;
        if (!l) return 0;
        for (k = 1; k < l && p + k < fin; k++) if ((p[k] & 0xC0) != 0x80) return 0;
        p += l;
    }
    return 1;
}

char *nav_latin(const char *s, size_t n, size_t *on)
{
    size_t i, k = 0, plus = 0;
    char *o;
    for (i = 0; i < n; i++) if ((unsigned char)s[i] >= 0x80) plus += 2;
    o = (char *)cv_mem_malloc(n + plus + 1);
    if (!o) return NULL;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        unsigned long cp = c >= 0x80 && c < 0xA0 ? (CP1252[c - 0x80] ? CP1252[c - 0x80] : ' ') : c;
        k += (size_t)nav_utf8(cp, o + k);
    }
    o[k] = 0;
    *on = k;
    return o;
}

/* Le début de la page annonce-t-il un jeu latin ? 1 latin, 0 UTF-8, -1 rien */
static int jeu_annonce(const char *s, size_t n)
{
    size_t i;
    if (n > 4096) n = 4096;
    for (i = 0; i + 8 < n; i++)
        if ((s[i] | 32) == 'c' && nav_egal(s + i, 7, "charset")) {
            size_t k = i + 7;
            while (k < n && (blanc(s[k]) || s[k] == '=' || s[k] == '"' || s[k] == '\'')) k++;
            if (k + 5 < n && nav_egal(s + k, 3, "utf")) return 0;
            if (k + 8 < n && (nav_egal(s + k, 7, "windows") || nav_egal(s + k, 8, "iso-8859") ||
                              nav_egal(s + k, 5, "latin") || nav_egal(s + k, 8, "us-ascii"))) return 1;
        }
    return -1;
}

/* --- Réduction ------------------------------------------------------------ */

static int place(NavReduit *r, size_t plus)
{
    size_t cap;
    char *q;
    if (r->memoire) return 0;
    if (r->n + plus + 1 <= r->cap) return 1;
    cap = r->cap ? r->cap : 32768;
    while (cap < r->n + plus + 1) cap += cap / 2 + 16384;
    q = (char *)cv_mem_realloc(r->t, cap);
    if (!q) { r->memoire = 1; return 0; }
    r->t = q; r->cap = cap;
    return 1;
}
static void ecr(NavReduit *r, const char *s, size_t n)
{
    if (!place(r, n)) return;
    memcpy(r->t + r->n, s, n);
    r->n += n;
}
static void ecrs(NavReduit *r, const char *s) { ecr(r, s, strlen(s)); }

/* « nom="valeur" », guillemets protégés */
static void ecr_att(NavReduit *r, const char *nom, const char *v, size_t n)
{
    size_t i, d = 0;
    ecrs(r, " "); ecrs(r, nom); ecrs(r, "=\"");
    for (i = 0; i < n; i++)
        if (v[i] == '"') { ecr(r, v + d, i - d); ecrs(r, "&quot;"); d = i + 1; }
    ecr(r, v + d, n - d);
    ecrs(r, "\"");
}

/* style="" : seulement les propriétés qui touchent à la disposition */
static void ecr_style(NavReduit *r, const char *v, size_t n)
{
    size_t i = 0, d;
    char o[256];
    size_t k = 0;
    while (i < n) {
        size_t nom, nf, vf;
        while (i < n && (blanc(v[i]) || v[i] == ';')) i++;
        nom = i;
        while (i < n && v[i] != ':' && v[i] != ';') i++;
        nf = i;
        while (nf > nom && blanc(v[nf - 1])) nf--;
        if (i >= n || v[i] == ';') continue;
        while (i < n && v[i] != ';') {
            if (v[i] == '(') while (i < n && v[i] != ')') i++;     /* url(data:...;...) */
            if (i < n) i++;
        }
        vf = i;
        d = vf - nom;
        if (nav_css_utile(v + nom, (int)(nf - nom)) && d < 80 && k + d + 2 < sizeof o) {
            memcpy(o + k, v + nom, d); k += d; o[k++] = ';';
        }
    }
    if (k) ecr_att(r, "style", o, k);
}

/* Meilleure image d'un srcset : la plus petite d'au moins 800 px de large (assez
 * pour l'écran), et la plus grande (gardée pour l'enregistrement en pleine taille) */
typedef struct { const char *u; int n; long poids; } Cand;
static void srcset(const char *s, int n, Cand *bon, Cand *grand)
{
    const char *p = s, *fin = s + n;
    bon->u = grand->u = NULL; bon->n = grand->n = 0; bon->poids = grand->poids = 0;
    while (p < fin) {
        const char *u, *uf;
        long poids = 1000;                          /* sans descripteur : « 1x » */
        while (p < fin && (blanc(*p) || *p == ',')) p++;
        u = p;
        while (p < fin && !blanc(*p)) p++;
        uf = p;
        if (uf > u && uf[-1] == ',') { uf--; p = uf; }              /* « a.jpg, b.jpg 2x » */
        while (p < fin && blanc(*p)) p++;
        if (p < fin && *p >= '0' && *p <= '9') {
            long v = 0, f = 0; int d = 0;
            while (p < fin && *p >= '0' && *p <= '9' && v < 100000) v = v * 10 + (*p++ - '0');
            if (p < fin && *p == '.') { p++; while (p < fin && *p >= '0' && *p <= '9') { if (d < 1) f = *p - '0'; d++; p++; } }
            if (p < fin && *p == 'x') poids = v * 1000 + f * 100;   /* 1x = 1000 : au moins 800, donc bon */
            else if (p < fin && *p == 'w') poids = v;
        }
        while (p < fin && *p != ',') p++;
        if (uf > u) {
            Cand c;
            c.u = u; c.n = (int)(uf - u); c.poids = poids;
            if (!grand->u || poids > grand->poids) *grand = c;
            if (!bon->u || (bon->poids < 800 ? poids > bon->poids : (poids >= 800 && poids < bon->poids))) *bon = c;
        }
    }
}

typedef struct { const char *v; int n; } Val;
static int est_data(Val v) { return v.n >= 5 && nav_egal(v.v, 5, "data:"); }

/* <img> (ou <source> d'un <picture> sans autre adresse) : src, data-src, srcset...
 * ramenés à src (à montrer) et data-g (la plus grande) */
static void image(NavReduit *r, const char *a, const char *fin, Val hors_src)
{
    const char *nom, *val;
    int nn, vn;
    Val src = {0,0}, ds = {0,0}, set = {0,0}, dset = {0,0}, alt = {0,0}, cls = {0,0}, id = {0,0}, st = {0,0},
        w = {0,0}, h = {0,0}, al = {0,0}, role = {0,0}, g = {0,0};
    Cand bon, grand;
    while (nav_att_suivant(&a, fin, &nom, &nn, &val, &vn)) {
        Val v; v.v = val; v.n = vn;
        if (nav_egal(nom, nn, "src")) src = v;
        else if (nav_egal(nom, nn, "srcset")) set = v;
        else if (nav_egal(nom, nn, "data-srcset") || nav_egal(nom, nn, "data-lazy-srcset")) dset = v;
        else if (nav_egal(nom, nn, "data-src") || nav_egal(nom, nn, "data-lazy-src") || nav_egal(nom, nn, "data-original") ||
                 nav_egal(nom, nn, "data-lazy") || nav_egal(nom, nn, "data-image")) { if (!ds.n) ds = v; }
        else if (nav_egal(nom, nn, "data-g")) g = v;               /* page déjà réduite */
        else if (nav_egal(nom, nn, "alt")) alt = v;
        else if (nav_egal(nom, nn, "class")) cls = v;
        else if (nav_egal(nom, nn, "id")) id = v;
        else if (nav_egal(nom, nn, "style")) st = v;
        else if (nav_egal(nom, nn, "width")) w = v;
        else if (nav_egal(nom, nn, "height")) h = v;
        else if (nav_egal(nom, nn, "align")) al = v;
        else if (nav_egal(nom, nn, "role")) role = v;
    }
    (void)role;
    if (ds.n && !est_data(ds)) src = ds;                            /* image différée : la vraie adresse */
    if (dset.n) set = dset;
    if ((!src.n || est_data(src)) && hors_src.n) set = hors_src;
    srcset(set.v, set.n, &bon, &grand);
    if (bon.u && !(bon.n >= 5 && nav_egal(bon.u, 5, "data:"))) { src.v = bon.u; src.n = bon.n; }
    if (!src.n || est_data(src)) { if (!alt.n) return; src.n = 0; }
    ecrs(r, "<img");
    if (src.n) ecr_att(r, "src", src.v, (size_t)src.n);
    if (grand.u && grand.u != bon.u) ecr_att(r, "data-g", grand.u, (size_t)grand.n);
    else if (g.n) ecr_att(r, "data-g", g.v, (size_t)g.n);
    if (alt.n) ecr_att(r, "alt", alt.v, alt.n > 200 ? 200 : (size_t)alt.n);
    if (cls.n) ecr_att(r, "class", cls.v, cls.n > 400 ? 400 : (size_t)cls.n);
    if (id.n) ecr_att(r, "id", id.v, (size_t)id.n);
    if (w.n) ecr_att(r, "width", w.v, (size_t)w.n);
    if (h.n) ecr_att(r, "height", h.v, (size_t)h.n);
    if (al.n) ecr_att(r, "align", al.v, (size_t)al.n);
    if (st.n) ecr_style(r, st.v, (size_t)st.n);
    ecrs(r, ">");
}

/* Texte réduit à un signe de bouton (croix, trois barres...) */
static int croix(const char *p, const char *f)
{
    char o[32]; const char *q = o; size_t n;
    while (p < f && blanc(*p)) p++;
    while (f > p && blanc(f[-1])) f--;
    if (p == f) return 0;
    n = nav_decoder(p, (size_t)(f - p), o, sizeof o);
    if (n < 2 || n > 6) return 0;
    if (n == 2) return !strcmp(q, "\xC3\x97");                         /* x de multiplication */
    if (!memcmp(o + n - 3, "\xEF\xB8\x8E", 3) || !memcmp(o + n - 3, "\xEF\xB8\x8F", 3)) { n -= 3; o[n] = 0; }
    return !strcmp(q, "\xE2\x9C\x95") || !strcmp(q, "\xE2\x9C\x96") || !strcmp(q, "\xE2\x98\xB0") || !strcmp(q, "\xE2\x89\xA1") || !strcmp(q, "\xE2\x9C\xA8");
}

/* Attributs gardés : partout, et propres à certaines balises */
static int garde(int tag, const char *n, int nn)
{
    static const char *const FORM[] = { "type","name","value","checked","disabled","selected","placeholder","size",
        "maxlength","rows","cols","multiple","action","method","label","for","alt","src","form","accept-charset", NULL };
    static const char *const TABLE[] = { "colspan","rowspan","width","border","align","valign","bgcolor", NULL };
    const char *const *l = NULL;
    if (nav_egal(n, nn, "id") || nav_egal(n, nn, "align") || nav_egal(n, nn, "role") || nav_egal(n, nn, "hidden") ||
        nav_egal(n, nn, "aria-hidden") || nav_egal(n, nn, "aria-label") || nav_egal(n, nn, "title")) return 1;
    switch (tag) {
    case T_A: case T_AREA: return nav_egal(n, nn, "href") || nav_egal(n, nn, "name") || (tag == T_AREA && nav_egal(n, nn, "alt"));
    case T_BR: return nav_egal(n, nn, "clear");
    case T_FORM: case T_INPUT: case T_BUTTON: case T_SELECT: case T_OPTION: case T_OPTGROUP: case T_TEXTAREA:
    case T_LABEL: l = FORM; break;
    case T_TABLE: case T_TD: case T_TH: case T_TR: case T_COL: l = TABLE; break;
    case T_OL: case T_UL: case T_LI: return nav_egal(n, nn, "start") || nav_egal(n, nn, "type") || nav_egal(n, nn, "value");
    case T_FONT: return nav_egal(n, nn, "size") || nav_egal(n, nn, "color");
    case T_BODY: return nav_egal(n, nn, "bgcolor") || nav_egal(n, nn, "text") || nav_egal(n, nn, "data-ff");
    case T_DIV: return nav_egal(n, nn, "bgcolor") || nav_egal(n, nn, "data-b");
    case T_DIALOG: return nav_egal(n, nn, "open");
    }
    if (l) for (; *l; l++) if (nav_egal(n, nn, *l)) return 1;
    return 0;
}

static void balise(NavReduit *r, const NavJeton *j)
{
    const char *a = j->att, *nom, *val;
    int nn, vn, k;
    ecrs(r, "<");
    if (j->tag) ecrs(r, BAL[j->tag].nom);
    else for (k = 0; k < j->nom_n && k < 40; k++) {                  /* balise maison : <site-header> */
        char c = j->nom[k];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        ecr(r, &c, 1);
    }
    while (nav_att_suivant(&a, j->att_fin, &nom, &nn, &val, &vn)) {
        char m[20];
        if (nav_egal(nom, nn, "class")) { if (vn) ecr_att(r, "class", val, vn > 600 ? 600 : (size_t)vn); }
        else if (nav_egal(nom, nn, "style")) ecr_style(r, val, (size_t)vn);
        else if (nn < (int)sizeof m && garde(j->tag, nom, nn) && vn < 4000) {
            for (k = 0; k < nn; k++) m[k] = (char)(nom[k] >= 'A' && nom[k] <= 'Z' ? nom[k] + 32 : nom[k]);
            m[nn] = 0;
            ecr_att(r, m, val, (size_t)vn);
        }
    }
    ecrs(r, ">");
}

/* Texte utile caché dans les données d'une page faite pour JavaScript :
 * « articleBody », « description »... des blocs JSON-LD (schema.org), que les
 * sites publient pour les moteurs de recherche. Rien n'est exécuté : on lit. */
static void json_texte(NavReduit *r, const char *s, size_t n)
{
    static const struct { const char *cle; const char *bal; } CLES[] = {
        {"\"headline\"","h1"}, {"\"articleBody\"","p"}, {"\"description\"","p"}, {"\"text\"","p"} };
    int c;
    for (c = 0; c < 4; c++) {
        const char *p = s, *fin = s + n;
        size_t lc = strlen(CLES[c].cle);
        int faits = 0;
        while (p + lc < fin && faits < 12) {
            const char *q;
            if (*p != '"' || memcmp(p, CLES[c].cle, lc)) { p++; continue; }
            p += lc;
            while (p < fin && (blanc(*p) || *p == ':')) p++;
            if (p >= fin || *p != '"') continue;
            q = ++p;
            while (q < fin && *q != '"') q += (*q == '\\') ? 2 : 1;
            if (q > fin) q = fin;
            if (q - p > 20) {
                ecrs(r, "<"); ecrs(r, CLES[c].bal); ecrs(r, ">");
                while (p < q) {
                    if (*p == '\\' && p + 1 < q) {
                        if (p[1] == 'n') { ecrs(r, "<br>"); p += 2; }
                        else if (p[1] == 'u' && p + 5 < q) {
                            char o[4]; unsigned long v = 0; int k;
                            for (k = 2; k < 6; k++) { int h = p[k] | 32; v = v * 16 + (unsigned long)(h >= 'a' ? h - 'a' + 10 : p[k] - '0'); }
                            v &= 0xFFFF;
                            if (v == '<') ecrs(r, "&lt;");
                            else if (v < 0xD800 || v > 0xDFFF) { k = nav_utf8(v, o); ecr(r, o, (size_t)k); }
                            p += 6;
                        } else { ecr(r, p + 1, 1); p += 2; }
                    } else if (*p == '<') { ecrs(r, "&lt;"); p++; }
                    else ecr(r, p++, 1);
                }
                ecrs(r, "</"); ecrs(r, CLES[c].bal); ecrs(r, ">\n");
                faits++;
            }
            p = q;
        }
    }
}

/* Balises retirées avec tout leur contenu */
static int a_jeter(int t)
{
    return t == T_SVG || t == T_TEMPLATE || t == T_MATH || t == T_CANVAS || t == T_OBJECT || t == T_EMBED || t == T_AUDIO;
}

static void css_ajout(NavReduit *r, const char *s, size_t n)
{
    char *q;
    if (r->css_n + n + 2 > 400000) return;
    if (r->css_n + n + 2 > r->css_cap) {
        size_t cap = r->css_n + n + 2 + 16384;
        q = (char *)cv_mem_realloc(r->css, cap);
        if (!q) return;
        r->css = q; r->css_cap = cap;
    }
    memcpy(r->css + r->css_n, s, n);
    r->css_n += n;
    r->css[r->css_n++] = '\n';
}

static void lien_ou_meta(NavReduit *r, const NavJeton *j)
{
    char v[NAV_URL], u[NAV_URL];
    if (j->tag == T_BASE) { if (!r->base[0]) nav_att(j->att, j->att_fin, "href", r->base, sizeof r->base); return; }
    if (j->tag == T_LINK) {
        if (nav_att(j->att, j->att_fin, "rel", v, sizeof v) < 0) return;
        if (!strstr(v, "stylesheet") && !strstr(v, "STYLESHEET") && !strstr(v, "StyleSheet")) return;
        if (strstr(v, "alternate")) return;
        if (nav_att(j->att, j->att_fin, "media", v, sizeof v) > 0 && !nav_css_media(v, strlen(v))) return;
        if (r->nf < NAV_FEUILLES && nav_att(j->att, j->att_fin, "href", u, sizeof u) > 0) strcpy(r->feuilles[r->nf++], u);
        return;
    }
    if (nav_att(j->att, j->att_fin, "http-equiv", v, 40) > 0 && nav_egal(v, (int)strlen(v), "refresh") && r->suite_s < 0 &&
        nav_att(j->att, j->att_fin, "content", v, sizeof v) > 0) {
        char *p = v;
        int s = 0;
        while (*p >= '0' && *p <= '9' && s < 1000) s = s * 10 + (*p++ - '0');
        while (*p && !((*p | 32) == 'u' && nav_egal(p, 3, "url"))) p++;
        if (*p) {
            p += 3;
            while (*p == ' ' || *p == '=' || *p == '\'' || *p == '"') p++;
            p[strcspn(p, "'\"")] = 0;
            if (*p) { strcpy(r->suite, p); r->suite_s = s; }
        }
    }
}

int nav_reduire(NavReduit *r, const char *html, size_t n, const char *jeu)
{
    NavJeton j;
    char *conv = NULL;
    int g, saut = 0, prof = 0, pre = 0, titre = 0, latin, dans_tete = 0, dernier_blanc = 1, ld = 0;
    const char *ld_s[8]; size_t ld_n[8];
    Val source = {0,0};

    memset(r, 0, sizeof *r);
    r->suite_s = -1;
    if (n >= 3 && !memcmp(html, "\xEF\xBB\xBF", 3)) { html += 3; n -= 3; latin = 0; }
    else {
        latin = jeu && *jeu ? (nav_egal(jeu, 3, "utf") ? 0 : 1) : jeu_annonce(html, n);
        /* annonce fausse, ou pas d'annonce : le contenu décide (un texte latin
         * accentué n'est presque jamais de l'UTF-8 valable) */
        if (latin != 1 && !nav_est_utf8(html, n > 200000 ? 200000 : n)) latin = 1;
        else if (latin == 1 && nav_est_utf8(html, n)) latin = 0;
    }
    if (latin == 1) {
        conv = nav_latin(html, n, &n);
        if (!conv) { r->memoire = 1; return -1; }
        html = conv;
    }
    if (!place(r, n / 6 + 4096)) { cv_mem_free(conv); return -1; }

    nav_jetons(&j, html, n);
    while (!r->memoire && (g = nav_jeton(&j)) != NJ_FIN) {
        if (saut) {                                 /* dans un élément retiré : on compte les emboîtements */
            if (j.tag == saut) {
                if (g == NJ_OUVRE && !(j.att_fin > j.att && j.att_fin[-1] == '/')) prof++;
                else if (g == NJ_FERME && --prof == 0) saut = 0;
            }
            continue;
        }
        if (g == NJ_TEXTE) {
            const char *p = j.txt, *f = j.txt_fin, *d;
            if (f - p < 24 && !titre && !pre && croix(p, f)) continue;      /* « x » qui ferme, menu à trois barres : sans effet ici */
            if (titre) {
                if (!r->titre[0]) {
                    char brut[512]; size_t k = (size_t)(f - p), i, o = 0;
                    k = nav_decoder(p, k > 500 ? 500 : k, brut, sizeof brut);
                    for (i = 0; i < k && o < sizeof r->titre - 1; i++) {
                        char c = blanc(brut[i]) ? ' ' : brut[i];
                        if (c == ' ' && (o == 0 || r->titre[o - 1] == ' ')) continue;
                        r->titre[o++] = c;
                    }
                    while (o && (r->titre[o - 1] == ' ' || (o == sizeof r->titre - 1 && (r->titre[o - 1] & 0x80)))) o--;
                    r->titre[o] = 0;
                }
                titre = 0;
                continue;
            }
            if (dans_tete) { for (d = p; d < f && blanc(*d); d++) ; if (d == f) continue; dans_tete = 0; }
            if (pre) { ecr(r, p, (size_t)(f - p)); r->lettres += f - p; dernier_blanc = 0; continue; }
            while (p < f) {                         /* blancs réunis en un seul */
                if (blanc(*p)) {
                    while (p < f && blanc(*p)) p++;
                    if (!dernier_blanc) { ecr(r, " ", 1); dernier_blanc = 1; }
                    continue;
                }
                d = p;
                while (p < f && !blanc(*p)) p++;
                ecr(r, d, (size_t)(p - d));
                r->lettres += p - d;
                dernier_blanc = 0;
            }
            continue;
        }
        /* --- balises --- */
        if (g == NJ_OUVRE) {
            switch (j.tag) {
            case T_HEAD: dans_tete = 1; continue;
            case T_HTML: case T_BODY: dans_tete = 0; break;
            case T_META: case T_LINK: case T_BASE: lien_ou_meta(r, &j); continue;
            case T_TITLE: titre = 1; continue;
            case T_STYLE: {
                char m[80];
                int ok = nav_att(j.att, j.att_fin, "media", m, sizeof m) <= 0 || nav_css_media(m, strlen(m));
                g = nav_jeton(&j);
                if (g == NJ_TEXTE) { if (ok) css_ajout(r, j.txt, (size_t)(j.txt_fin - j.txt)); }
                continue;
            }
            case T_SCRIPT: {
                char ty[40];
                int est_ld = nav_att(j.att, j.att_fin, "type", ty, sizeof ty) > 0 && strstr(ty, "ld+json") != NULL;
                r->script = 1;
                g = nav_jeton(&j);
                if (g == NJ_TEXTE && est_ld && ld < 8) { ld_s[ld] = j.txt; ld_n[ld++] = (size_t)(j.txt_fin - j.txt); }
                continue;
            }
            case T_NOSCRIPT: {                      /* pas de JavaScript ici : son contenu est lu... */
                const char *p = j.p, *f = p + 3000 < j.fin ? p + 3000 : j.fin, *q;
                int js = 0;
                for (q = p; q + 11 < f && !(q[0] == '<' && q[1] == '/' && nav_egal(q + 2, 8, "noscript")); q++)
                    if ((*q == 'a' || *q == 'A') && nav_egal(q, 9, "avascript")) js = 1;
                if (js && q + 11 < f) { saut = T_NOSCRIPT; prof = 1; }      /* ... sauf « activez JavaScript » */
                continue;
            }
            case T_HGROUP: case T_COLGROUP: case T_COL: case T_TRACK: case T_PARAM: case T_NOFRAMES: continue;
            case T_FRAME: {                         /* site à cadres : un lien vers chacun, le premier grand cadre d'abord vu */
                char u[NAV_URL], nom[80];
                if (nav_att(j.att, j.att_fin, "src", u, sizeof u) <= 0 || !strncmp(u, "about:", 6)) continue;
                if (nav_att(j.att, j.att_fin, "name", nom, sizeof nom) <= 0) { strncpy(nom, u, sizeof nom - 1); nom[sizeof nom - 1] = 0; }
                ecrs(r, "<p>[<a"); ecr_att(r, "href", u, strlen(u)); ecrs(r, ">Cadre : "); ecrs(r, nom); ecrs(r, "</a>]</p>");
                r->lettres += 40;
                continue;
            }
            case T_PICTURE: source.n = 0; continue;
            case T_SOURCE: {                        /* <picture> : première source qui n'est pas de l'AVIF */
                char ty[40];
                const char *a = j.att, *nom, *val; int nn, vn;
                if (nav_att(j.att, j.att_fin, "type", ty, sizeof ty) > 0 && (strstr(ty, "avif") || strstr(ty, "jxl") || strstr(ty, "video") || strstr(ty, "audio"))) continue;
                if (!source.n) while (nav_att_suivant(&a, j.att_fin, &nom, &nn, &val, &vn))
                    if (nav_egal(nom, nn, "srcset") || nav_egal(nom, nn, "data-srcset")) { source.v = val; source.n = vn; }
                continue;
            }
            case T_IMG: image(r, j.att, j.att_fin, source); source.n = 0; dernier_blanc = 0; continue;
            case T_IFRAME: case T_VIDEO: {          /* lecteur ou cadre : un lien, pas plus */
                char u[NAV_URL], ti[120], po[NAV_URL];
                int tag = j.tag;
                if (nav_att(j.att, j.att_fin, "src", u, sizeof u) <= 0) u[0] = 0;
                if (nav_att(j.att, j.att_fin, "title", ti, sizeof ti) <= 0) strcpy(ti, tag == T_VIDEO ? "video" : "cadre");
                if (tag == T_VIDEO && nav_att(j.att, j.att_fin, "poster", po, sizeof po) > 0) {
                    ecrs(r, "<img"); ecr_att(r, "src", po, strlen(po)); ecrs(r, ">");
                }
                if (u[0] && strncmp(u, "about:", 6) && strncmp(u, "data:", 5) && !strstr(u, "googletagmanager") && !strstr(u, "recaptcha")) {
                    ecrs(r, "<p>[<a"); ecr_att(r, "href", u, strlen(u)); ecrs(r, ">");
                    ecrs(r, ti); ecrs(r, "</a>]</p>");
                }
                if (tag == T_VIDEO) { saut = T_VIDEO; prof = 1; }
                else if (j.brut) { g = nav_jeton(&j); if (g != NJ_TEXTE) { /* </iframe> : ignorée */ } }
                dernier_blanc = 0;
                continue;
            }
            case T_TEXTAREA: {
                balise(r, &j);
                g = nav_jeton(&j);
                if (g == NJ_TEXTE) ecr(r, j.txt, (size_t)(j.txt_fin - j.txt));
                ecrs(r, "</textarea>");
                dernier_blanc = 0;
                continue;
            }
            }
            if (a_jeter(j.tag)) {
                if (!(j.att_fin > j.att && j.att_fin[-1] == '/')) { saut = j.tag; prof = 1; }
                continue;
            }
            if (j.tag == T_DIALOG && nav_att(j.att, j.att_fin, "open", NULL, 0) < 0) { saut = T_DIALOG; prof = 1; continue; }
            if (j.tag == T_PRE) pre++;
            balise(r, &j);
            if (BAL[j.tag].props & TB_BLOC) dernier_blanc = 1;       /* pas de blanc en tête de paragraphe */
        } else {
            switch (j.tag) {
            case T_HEAD: dans_tete = 0; continue;
            case T_NOSCRIPT: case T_HGROUP: case T_COLGROUP: case T_PICTURE: case T_TITLE: case T_STYLE: case T_SCRIPT:
            case T_IFRAME: case T_TEXTAREA: case T_NOFRAMES: case T_NOEMBED: case T_VIDEO: continue;
            }
            if (a_jeter(j.tag) || (BAL[j.tag].props & TB_VIDE)) {
                if (j.tag == T_BR) ecrs(r, "<br>");                  /* « </br> » : comme <br> */
                continue;
            }
            if (j.tag == T_PRE && pre) pre--;
            ecrs(r, "</");
            if (j.tag) ecrs(r, BAL[j.tag].nom);
            else {
                int k;
                for (k = 0; k < j.nom_n && k < 40; k++) { char c = j.nom[k]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); ecr(r, &c, 1); }
            }
            ecrs(r, ">");
            if (BAL[j.tag].props & TB_BLOC) dernier_blanc = 1;
        }
    }
    if (r->lettres < 400)                           /* page vide sans JavaScript : texte des données publiées */
        for (g = 0; g < ld; g++) json_texte(r, ld_s[g], ld_n[g]);
    cv_mem_free(conv);
    if (r->memoire) return -1;
    r->t[r->n] = 0;
    return 0;
}

void nav_reduit_liberer(NavReduit *r)
{
    cv_mem_free(r->t); cv_mem_free(r->css);
    r->t = r->css = NULL; r->n = r->cap = r->css_n = r->css_cap = 0;
}
