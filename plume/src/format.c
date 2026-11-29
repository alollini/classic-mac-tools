/* format.c - voir format.h */
#include <stdlib.h>
#include <string.h>
#include "format.h"
#include "texte.h"

/* ------------------------------------------------------------------------ */
/* Contenu                                                                  */

int fmt_est_texte(const unsigned char *d, size_t n)
{
    size_t i, lim = n < 8192 ? n : 8192;
    for (i = 0; i < lim; i++) if (d[i] == 0) return 0;     /* binaire, UTF-16... */
    return 1;
}

int fmt_est_utf8(const unsigned char *d, size_t n)
{
    size_t i = 0, k, len;
    while (i < n) {
        unsigned char c = d[i];
        unsigned long cp, min;
        if (c < 0x80) { i++; continue; }
        if ((c & 0xE0) == 0xC0)      { len = 2; cp = c & 0x1F; min = 0x80; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; min = 0x800; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; min = 0x10000; }
        else return 0;
        if (i + len > n) return 0;
        for (k = 1; k < len; k++) {
            if ((d[i + k] & 0xC0) != 0x80) return 0;
            cp = (cp << 6) | (d[i + k] & 0x3F);
        }
        if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
        i += len;
    }
    return 1;
}

char *fmt_normaliser(const unsigned char *d, size_t n, size_t *out_n, int *change)
{
    size_t i, o = 0, debut = 0;
    char *out;
    *change = 0;
    if (n >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF) { debut = 3; *change = 1; }
    if (fmt_est_utf8(d + debut, n - debut)) {
        out = (char *)malloc(n - debut + 1);
        if (!out) return NULL;
        for (i = debut; i < n; i++) {
            if (d[i] == '\r') {                       /* CR et CRLF -> LF */
                out[o++] = '\n';
                if (i + 1 < n && d[i + 1] == '\n') i++;
                *change = 1;
            } else out[o++] = (char)d[i];
        }
    } else {                                          /* MacRoman (SimpleText...) */
        unsigned char *t = (unsigned char *)malloc(n - debut + 1);
        size_t tn = 0, cap;
        if (!t) return NULL;
        for (i = debut; i < n; i++) {                 /* fins de ligne -> CR */
            if (d[i] == '\r' && i + 1 < n && d[i + 1] == '\n') { t[tn++] = '\r'; i++; }
            else if (d[i] == '\n') t[tn++] = '\r';
            else t[tn++] = d[i];
        }
        cap = MR_VERS_UTF8_MAX(tn) + 1;
        out = (char *)malloc(cap);
        if (!out) { free(t); return NULL; }
        o = mr_vers_utf8(t, tn, out, cap);            /* CR -> LF */
        free(t);
        *change = 1;
    }
    out[o] = 0;
    *out_n = o;
    return out;
}

/* ------------------------------------------------------------------------ */
/* Noms                                                                     */

static int est_chiffre(unsigned char c) { return c >= '0' && c <= '9'; }
static int est_lettre(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

size_t fmt_racine(const unsigned char *nom, size_t n)
{
    size_t sl = n, k;
    long i, pt = -1;
    for (i = (long)n - 1; i > 0; i--) if (nom[i] == '.') { pt = i; break; }
    if (pt >= 1 && n - (size_t)pt - 1 >= 1 && n - (size_t)pt - 1 <= 5) {   /* « .txt », « .md »... */
        int lettre = 0, ok = 1;
        for (k = (size_t)pt + 1; k < n; k++) {
            if (est_lettre(nom[k])) lettre = 1;
            else if (!est_chiffre(nom[k])) ok = 0;
        }
        if (ok && lettre) sl = (size_t)pt;
    }
    if (n == 31) {                  /* Classic sous Tiger abrège : « Nom long#1A2F.txt » */
        size_t j = sl;
        while (j > 0 && (est_chiffre(nom[j - 1]) || (nom[j - 1] >= 'A' && nom[j - 1] <= 'F'))) j--;
        if (j > 0 && sl - j >= 3 && sl - j <= 8 && nom[j - 1] == '#') sl = j - 1;
    }
    return sl;
}

int fmt_suite(const unsigned char *r, size_t *sl)
{
    size_t j = *sl;
    if (j < 4 || !est_chiffre(r[j - 1]) || !est_chiffre(r[j - 2]) || r[j - 3] != '_') return 1;
    if (j >= 4 && est_chiffre(r[j - 4])) return 1;
    j = (size_t)((r[j - 2] - '0') * 10 + (r[j - 1] - '0'));
    if (j < 2) return 1;
    *sl -= 3;
    return (int)j;
}

static size_t ecrire_nombre(char *d, int v)
{
    char t[8];
    size_t k = 0, o = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 7);
    while (k) d[o++] = t[--k];
    return o;
}

size_t fmt_nom31(const unsigned char *r, size_t sl, int suite, int doublon, unsigned char out[32])
{
    char suf[20];
    size_t sn = 0, max, i = 0, o = 0;
    if (suite >= 2) {
        suf[sn++] = '_';
        if (suite < 10) suf[sn++] = '0';
        sn += ecrire_nombre(suf + sn, suite);
    }
    if (doublon >= 2) { suf[sn++] = '-'; sn += ecrire_nombre(suf + sn, doublon); }
    max = 31 - sn - 4;                                  /* 4 = « .txt » */
    while (i < sl && (r[i] == ' ' || r[i] == 0xCA)) i++;
    for (; i < sl && o < max; i++) {
        unsigned char c = r[i];
        if (c == ':' || c == '/') c = '-';              /* séparateurs Mac et Unix */
        else if (c < 0x20 || c == 0x7F) c = '_';
        if (o == 0 && c == '.') c = '_';                /* pas de fichier caché */
        out[o++] = c;
    }
    while (o > 0 && (out[o - 1] == ' ' || out[o - 1] == '.' || out[o - 1] == 0xCA)) o--;
    if (o == 0) { memcpy(out, "Conversation", 12); o = 12; }
    memcpy(out + o, suf, sn); o += sn;
    memcpy(out + o, ".txt", 4); o += 4;
    out[o] = 0;
    return o;
}

size_t fmt_titre(const unsigned char *m, size_t n, unsigned char *out, size_t cap)
{
    unsigned char t[64];
    size_t i = 0, o = 0, k;
    int espace = 0;
    if (cap > 27) cap = 27;
    /* première ligne non vide, sans marques de début (#, -, >, `) */
    while (i < n && (m[i] == ' ' || m[i] == '\r' || m[i] == '\n' || m[i] == '\t' || m[i] == '#' ||
                     m[i] == '-' || m[i] == '*' || m[i] == '>' || m[i] == '`' || m[i] == 0xCA)) i++;
    for (; i < n && m[i] != '\r' && m[i] != '\n' && o < sizeof t - 1; i++) {
        unsigned char c = m[i];
        if (c == ' ' || c == '\t' || c == 0xCA) { espace = 1; continue; }
        if (c == '*' || c == '`' || c < 0x20 || c == 0x7F) continue;
        if (c == ':' || c == '/') c = '-';
        if (espace && o > 0) t[o++] = ' ';
        espace = 0;
        if (o < sizeof t - 1) t[o++] = c;
    }
    if (o > cap) {                                      /* coupe à un espace si possible */
        k = cap;
        while (k > 12 && t[k] != ' ') k--;
        o = (t[k] == ' ' && k > 12) ? k : cap;
    }
    while (o > 0 && (t[o - 1] == ' ' || t[o - 1] == '.' || t[o - 1] == ',' || t[o - 1] == ';' ||
                     t[o - 1] == '!' || t[o - 1] == '?' || t[o - 1] == '-' || t[o - 1] == '\'')) o--;
    if (o == 0) { memcpy(t, "Conversation", 12); o = 12; }
    memcpy(out, t, o);
    return o;
}

int fmt_entete(const char *l, size_t n, const char *nom)
{
    size_t k;
    while (n > 0 && (l[n - 1] == ' ' || l[n - 1] == '\t' || l[n - 1] == '\r')) n--;
    if (n < 4 || l[0] != '#' || l[1] != '#' || l[2] != ' ') return 0;
    l += 3; n -= 3;
    while (n && *l == ' ') { l++; n--; }
    if (n == 6 && !memcmp(l, "Claude", 6)) return 2;
    k = nom ? strlen(nom) : 0;
    if (k && n == k && !memcmp(l, nom, k)) return 1;
    return 0;
}

/* ------------------------------------------------------------------------ */
/* Mise en forme pour TextEdit                                              */

typedef struct { FmtRendu *r; size_t cap; long cap_runs; int err; } Sortie;

static void style(Sortie *s, int st)
{
    FmtRendu *r = s->r;
    if (r->nruns > 0 && r->runs[r->nruns - 1].style == st) return;
    if (r->nruns > 0 && r->runs[r->nruns - 1].debut == r->n) {      /* run vide : remplacé */
        r->runs[r->nruns - 1].style = st;
        if (r->nruns > 1 && r->runs[r->nruns - 2].style == st) r->nruns--;
        return;
    }
    if (r->nruns >= s->cap_runs) {
        FmtRun *q = (FmtRun *)realloc(r->runs, (size_t)s->cap_runs * 2 * sizeof(FmtRun));
        if (!q) { s->err = 1; return; }
        r->runs = q; s->cap_runs *= 2;
    }
    r->runs[r->nruns].debut = r->n;
    r->runs[r->nruns].style = st;
    r->nruns++;
}

/* Ajoute du texte UTF-8 (converti en MacRoman) dans le style donné. */
static void emettre(Sortie *s, int st, const char *u, size_t n)
{
    FmtRendu *r = s->r;
    if (!n || s->err) return;
    if ((size_t)r->n + n + 2 > s->cap) {
        size_t cap = s->cap * 2 + n;
        unsigned char *q = (unsigned char *)realloc(r->texte, cap);
        if (!q) { s->err = 1; return; }
        r->texte = q; s->cap = cap;
    }
    style(s, st);
    if (s->err) return;
    r->n += (long)utf8_vers_mr(u, n, r->texte + r->n, n + 1);
}

/* Fin de ligne, dans le style en cours (évite un run par ligne) */
static void fin_ligne(Sortie *s)
{
    int st = s->r->nruns ? s->r->runs[s->r->nruns - 1].style : ST_TEXTE;
    emettre(s, st, "\n", 1);
}

static int finit_par_ligne_vide(Sortie *s)
{
    FmtRendu *r = s->r;
    return r->n == 0 || (r->n >= 2 && r->texte[r->n - 1] == '\r' && r->texte[r->n - 2] == '\r');
}

static int mot(unsigned char c)
{
    return est_chiffre(c) || est_lettre(c) || c >= 0x80;
}

/* Marques dans une ligne : `code`, **gras**, *italique*, _italique_ */
static void en_ligne(Sortie *s, const char *l, size_t n, int base)
{
    size_t i = 0, d = 0, j;
    while (i < n) {
        char c = l[i];
        if (c == '`') {
            j = i + 1;
            while (j < n && l[j] != '`') j++;
            if (j < n && j > i + 1) {
                emettre(s, base, l + d, i - d);
                emettre(s, ST_CODE, l + i + 1, j - i - 1);
                i = d = j + 1;
                continue;
            }
        } else if (c == '*' && i + 1 < n && l[i + 1] == '*') {
            j = i + 3;
            if (i + 2 < n && l[i + 2] != ' ') {
                while (j + 1 < n && !(l[j] == '*' && l[j + 1] == '*' && l[j - 1] != ' ')) j++;
                if (j + 1 < n) {
                    emettre(s, base, l + d, i - d);
                    en_ligne(s, l + i + 2, j - i - 2, ST_GRAS);
                    i = d = j + 2;
                    continue;
                }
            }
        } else if ((c == '*' || c == '_') && (i == 0 || !mot((unsigned char)l[i - 1])) &&
                   i + 1 < n && l[i + 1] != ' ' && l[i + 1] != c) {
            j = i + 2;
            while (j < n && !(l[j] == c && l[j - 1] != ' ' &&
                              (j + 1 >= n || !mot((unsigned char)l[j + 1])))) j++;
            if (j < n) {
                emettre(s, base, l + d, i - d);
                emettre(s, base == ST_TITRE ? ST_TITRE : ST_ITALIQUE, l + i + 1, j - i - 1);
                i = d = j + 1;
                continue;
            }
        }
        i++;
    }
    emettre(s, base, l + d, n - d);
}

static void ligne(Sortie *s, const char *l, size_t n, const char *nom, int *bloc)
{
    size_t k = 0, h = 0;
    int qui;
    while (k < n && k < 3 && l[k] == ' ') k++;
    if (n - k >= 3 && !memcmp(l + k, "```", 3)) { *bloc = !*bloc; return; }   /* ligne de clôture : masquée */
    if (*bloc) { emettre(s, ST_BLOC, l, n); emettre(s, ST_BLOC, "\n", 1); return; }

    qui = fmt_entete(l, n, nom);
    if (qui) {                                       /* tour de parole : ligne vide avant, nom en gras */
        if (s->r->n > 0) {
            if (s->r->texte[s->r->n - 1] != '\r') emettre(s, ST_TEXTE, "\n", 1);
            if (!finit_par_ligne_vide(s)) emettre(s, ST_TEXTE, "\n", 1);
        }
        s->r->debut_dernier = s->r->n;
        if (qui == 2) emettre(s, ST_NOM, "Claude", 6);
        else emettre(s, ST_NOM, nom, strlen(nom));
        emettre(s, ST_NOM, "\n", 1);
        return;
    }
    k = 0;
    while (k < n && (l[k] == ' ' || l[k] == '\t')) k++;
    if (k == n) {                                    /* ligne vide : une seule à la suite */
        if (!finit_par_ligne_vide(s)) fin_ligne(s);
        return;
    }
    if (n - k == 3 && (!memcmp(l + k, "---", 3) || !memcmp(l + k, "***", 3) || !memcmp(l + k, "___", 3))) {
        if (!finit_par_ligne_vide(s)) fin_ligne(s);  /* séparateur : ligne vide */
        return;
    }
    while (h < n && h < 7 && l[h] == '#') h++;
    if (h >= 1 && h <= 6 && h < n && l[h] == ' ') {  /* titre */
        en_ligne(s, l + h + 1, n - h - 1, ST_TITRE);
        fin_ligne(s);
        return;
    }
    if (l[0] == '|') {                               /* tableau : police fixe */
        emettre(s, ST_BLOC, l, n);
        emettre(s, ST_BLOC, "\n", 1);
        return;
    }
    if (k + 1 < n && (l[k] == '-' || l[k] == '*' || l[k] == '+') && l[k + 1] == ' ') {
        emettre(s, ST_TEXTE, l, k);                  /* retrait conservé */
        emettre(s, ST_TEXTE, "\xE2\x80\xA2 ", 4);    /* puce */
        en_ligne(s, l + k + 2, n - k - 2, ST_TEXTE);
        fin_ligne(s);
        return;
    }
    en_ligne(s, l, n, ST_TEXTE);
    fin_ligne(s);
}

/* Trop long pour TextEdit : on garde la fin, à partir d'un début de tour. */
static int couper(FmtRendu *r, long max, const char *avis)
{
    long c = r->n - max, debut = -1, k, an, reste, nr = 0;
    unsigned char a[400], *t;
    FmtRun *runs;
    int st = ST_TEXTE;
    for (k = 0; k < r->nruns; k++)
        if (r->runs[k].style == ST_NOM && r->runs[k].debut >= c) { debut = r->runs[k].debut; break; }
    if (debut < 0) {
        debut = c;
        while (debut < r->n && r->texte[debut] != '\r') debut++;
        if (debut < r->n) debut++;
    }
    an = (long)utf8_vers_mr(avis ? avis : "", avis ? strlen(avis) : 0, a, sizeof a - 2);
    a[an++] = '\r'; a[an++] = '\r';
    reste = r->n - debut;
    t = (unsigned char *)malloc((size_t)(an + reste + 1));
    runs = (FmtRun *)malloc((size_t)(r->nruns + 2) * sizeof(FmtRun));
    if (!t || !runs) { free(t); free(runs); return -1; }
    memcpy(t, a, (size_t)an);
    memcpy(t + an, r->texte + debut, (size_t)reste);
    runs[nr].debut = 0; runs[nr].style = ST_AVIS; nr++;
    for (k = 0; k < r->nruns && r->runs[k].debut <= debut; k++) st = r->runs[k].style;
    runs[nr].debut = an; runs[nr].style = st; nr++;
    for (; k < r->nruns; k++) {
        runs[nr].debut = r->runs[k].debut - debut + an;
        runs[nr].style = r->runs[k].style;
        nr++;
    }
    free(r->texte); free(r->runs);
    r->texte = t; r->n = an + reste;
    r->runs = runs; r->nruns = nr;
    r->debut_dernier = (r->debut_dernier >= debut) ? r->debut_dernier - debut + an : -1;
    return 0;
}

int fmt_rendre(const char *u, size_t n, const char *nom, long max_aff,
               const char *avis, FmtRendu *r)
{
    Sortie s;
    size_t i = 0;
    int bloc = 0;
    memset(r, 0, sizeof *r);
    r->debut_dernier = -1;
    s.r = r; s.cap = n + n / 4 + 256; s.cap_runs = 64; s.err = 0;
    r->texte = (unsigned char *)malloc(s.cap);
    r->runs = (FmtRun *)malloc((size_t)s.cap_runs * sizeof(FmtRun));
    if (!r->texte || !r->runs) { fmt_liberer(r); return -1; }
    if (!nom) nom = "";
    while (i < n && !s.err) {
        size_t e = i, ln;
        while (e < n && u[e] != '\n') e++;
        ln = e - i;
        if (ln && u[i + ln - 1] == '\r') ln--;
        ligne(&s, u + i, ln, nom, &bloc);
        i = e + 1;
    }
    if (s.err) { fmt_liberer(r); return -1; }
    while (r->n > 0 && r->texte[r->n - 1] == '\r') r->n--;
    while (r->nruns > 0 && r->runs[r->nruns - 1].debut >= r->n) r->nruns--;
    if (r->debut_dernier >= r->n) r->debut_dernier = -1;
    if (max_aff > 0 && r->n > max_aff && couper(r, max_aff, avis)) { fmt_liberer(r); return -1; }
    return 0;
}

void fmt_liberer(FmtRendu *r)
{
    free(r->texte); free(r->runs);
    r->texte = NULL; r->runs = NULL;
    r->n = r->nruns = 0;
}
