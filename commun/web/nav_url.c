/* nav_url.c - voir nav_url.h */
#include <string.h>
#include <stdlib.h>
#include "nav_url.h"

static int prefixe(const char *s, const char *p) { return strlen(s) >= strlen(p) && nav_egal(s, (int)strlen(p), p); }

int nav_adresse(const char *u, NavAdresse *a)
{
    const char *p, *f;
    size_t n;
    long port = 0;
    memset(a, 0, sizeof *a);
    if (prefixe(u, "https://")) { a->schema = SCH_HTTPS; a->port = 443; p = u + 8; }
    else if (prefixe(u, "http://")) { a->schema = SCH_HTTP; a->port = 80; p = u + 7; }
    else if (prefixe(u, "plume:")) {
        a->schema = SCH_PLUME;
        if (strlen(u + 6) >= sizeof a->chemin) return -1;
        strcpy(a->chemin, u + 6);
        a->chemin[strcspn(a->chemin, "#")] = 0;
        return 0;
    } else return -1;
    f = p + strcspn(p, "/?#");
    {   /* « nom:motdepasse@hote » : on ne garde que l'hôte (et une adresse trompeuse se voit) */
        const char *q;
        for (q = f; q > p; q--) if (q[-1] == '@') { p = q; break; }
    }
    n = strcspn(p, ":/?#");
    if (!n || n >= sizeof a->hote) return -1;
    memcpy(a->hote, p, n); a->hote[n] = 0;
    { char *h; for (h = a->hote; *h; h++) { if (*h >= 'A' && *h <= 'Z') *h = (char)(*h + 32); if ((unsigned char)*h <= ' ' || (unsigned char)*h >= 0x7F) return -1; } }
    p += n;
    if (*p == ':') {
        for (p++; *p >= '0' && *p <= '9'; p++) port = port * 10 + (*p - '0');
        if (port < 1 || port > 65535) return -1;
        a->port = (unsigned short)port;
    }
    n = strcspn(f, "#");
    if (n + 2 >= sizeof a->chemin) return -1;
    if (*f != '/') a->chemin[0] = '/';
    memcpy(a->chemin + strlen(a->chemin), f, n);
    return 0;
}

/* Recopie en encodant ce qui n'a pas le droit d'être dans une adresse */
static int copier(char *o, size_t cap, size_t *k, const char *s, size_t n)
{
    static const char H[] = "0123456789ABCDEF";
    while (n--) {
        unsigned char c = (unsigned char)*s++;
        if (c == '\n' || c == '\r' || c == '\t') continue;
        if (*k + 4 >= cap) return -1;
        if (c <= ' ' || c >= 0x7F || c == '"' || c == '<' || c == '>' || c == '`' || c == '{' || c == '}' || c == '|' || c == '\\' || c == '^') {
            if (c == '\\') { o[(*k)++] = '/'; continue; }
            o[(*k)++] = '%'; o[(*k)++] = H[c >> 4]; o[(*k)++] = H[c & 15];
        } else o[(*k)++] = (char)c;
    }
    o[*k] = 0;
    return 0;
}

int nav_absolue(const char *base, const char *ref, char *out, size_t cap)
{
    const char *r = ref, *hote, *fin_h, *fin_c, *q;
    size_t n = strlen(r), k = 0, racine;
    while (n && (unsigned char)*r <= ' ') { r++; n--; }
    while (n && (unsigned char)r[n - 1] <= ' ') n--;
    if (!cap) return -1;
    out[0] = 0;
    for (q = r; q < r + n && ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '+' || *q == '-' || *q == '.'); q++) ;
    if (q > r && q < r + n && *q == ':') {                    /* un schéma */
        if (prefixe(r, "https://") || prefixe(r, "http://") || prefixe(r, "plume:")) return copier(out, cap, &k, r, n);
        return -1;                                            /* javascript:, mailto:, data:, ftp:... */
    }
    if (n >= 2 && r[0] == '/' && r[1] == '/') {               /* même schéma que la page */
        if (copier(out, cap, &k, prefixe(base, "http://") ? "http:" : "https:", prefixe(base, "http://") ? 5 : 6)) return -1;
        return copier(out, cap, &k, r, n);
    }
    if (prefixe(base, "plume:")) { if (r[0] != '#') return -1; }
    hote = strstr(base, "://");
    hote = hote ? hote + 3 : base;
    fin_h = hote + strcspn(hote, "/?#");
    fin_c = hote + strcspn(hote, "?#");
    if (!n || r[0] == '#') { if (copier(out, cap, &k, base, strcspn(base, "#"))) return -1; return copier(out, cap, &k, r, n); }
    if (r[0] == '?') { if (copier(out, cap, &k, base, (size_t)(fin_c - base))) return -1; if (fin_c == fin_h && copier(out, cap, &k, "/", 1)) return -1; return copier(out, cap, &k, r, n); }
    if (copier(out, cap, &k, base, (size_t)(fin_h - base))) return -1;
    racine = k;
    if (r[0] != '/') {                                        /* relatif au dossier de la page */
        q = fin_c;
        while (q > fin_h && q[-1] != '/') q--;
        if (q == fin_h) { if (copier(out, cap, &k, "/", 1)) return -1; }
        else if (copier(out, cap, &k, fin_h, (size_t)(q - fin_h))) return -1;
    }
    {   /* « . » et « .. » */
        const char *f = r + n, *fc = r;
        while (fc < f && *fc != '?' && *fc != '#') fc++;
        while (r < fc) {
            const char *s = r;
            size_t l;
            while (r < fc && *r != '/') r++;
            l = (size_t)(r - s);
            if (r < fc) r++;                                  /* avec sa barre */
            if (l == 1 && s[0] == '.') continue;
            if (l == 2 && s[0] == '.' && s[1] == '.') {
                if (k > racine + 1) { k--; while (k > racine + 1 && out[k - 1] != '/') k--; out[k] = 0; }
                continue;
            }
            if (copier(out, cap, &k, s, (size_t)(r - s))) return -1;
        }
        return copier(out, cap, &k, fc, (size_t)(f - fc));
    }
}

int nav_memes_pages(const char *a, const char *b)
{
    size_t n = strcspn(a, "#"), m = strcspn(b, "#");
    return n == m && !strncmp(a, b, n);
}

/* --- Ce qui se montre ------------------------------------------------------------------ */

static int hexa(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

/* « %C3%A9 » -> les deux octets de « é » ; un « % » qui n'annonce rien reste tel quel */
static size_t octets(const char *s, size_t n, char *o, size_t cap)
{
    size_t i, k = 0;
    for (i = 0; i < n && k + 1 < cap; i++) {
        int a = s[i] == '%' && i + 2 < n ? hexa((unsigned char)s[i + 1]) : -1, b = a >= 0 ? hexa((unsigned char)s[i + 2]) : -1;
        if (b >= 0) { o[k++] = (char)(a * 16 + b); i += 2; } else o[k++] = s[i];
    }
    o[k] = 0;
    return k;
}

/* Octets -> UTF-8 à montrer : ce qui n'en est pas est lu en latin-1 (vieux sites), rien
 * d'invisible, une espace au plus de suite, pas de caractère coupé au bout */
static void propre(const char *s, size_t n, char *o, size_t cap)
{
    const unsigned char *p = (const unsigned char *)s, *f = p + n;
    size_t k = 0;
    while (p < f) {
        unsigned long cp = *p;
        int i, l = cp < 0x80 ? 1 : (cp & 0xE0) == 0xC0 ? 2 : (cp & 0xF0) == 0xE0 ? 3 : (cp & 0xF8) == 0xF0 ? 4 : 1;
        if (l > 1) {
            unsigned long v = cp & (unsigned long)(0xFF >> (l + 1));
            for (i = 1; i < l && p + i < f && (p[i] & 0xC0) == 0x80; i++) v = v << 6 | (p[i] & 63);
            if (i == l) cp = v; else l = 1;
        }
        p += l;
        if (cp <= ' ' || cp == 0x7F || cp == 0xA0 || cp == 0x2028 || cp == 0x2029) { if (k && o[k - 1] != ' ' && k + 1 < cap) o[k++] = ' '; continue; }
        if ((cp >= 0x80 && cp < 0xA0) || cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2060 && cp <= 0x206F) || cp == 0xFEFF || cp == 0xFFFD) continue;
        if (k + 5 > cap) break;
        k += (size_t)nav_utf8(cp, o + k);
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}

void nav_lisible(const char *s, char *o, size_t cap)
{
    char t[NAV_URL * 2 + 4], u[NAV_URL * 2 + 4];
    size_t n = strlen(s);
    if (!cap) return;
    if (n >= sizeof t) n = sizeof t - 1;
    if (prefixe(s, "http://") || prefixe(s, "https://")) {
        s = strstr(s, "://") + 3;
        if (prefixe(s, "www.")) s += 4;
        n = strcspn(s, "?#");
        if (n >= sizeof t) n = sizeof t - 1;
        while (n && s[n - 1] == '/') n--;
        n = octets(s, n, t, sizeof t);
        propre(t, n, o, cap);
        return;
    }
    n = nav_decoder(s, n, t, sizeof t);                       /* « &amp;#039; » : écrit deux fois par le site */
    if (strstr(t, "%20") || !strchr(t, ' ')) { n = octets(t, n, u, sizeof u); propre(u, n, o, cap); }     /* « -50%de » reste tel quel */
    else propre(t, n, o, cap);
}

void nav_nom_fichier(const char *url, char *o, size_t cap)
{
    char t[NAV_URL * 2 + 4];
    const char *p = strstr(url, "://"), *b;
    size_t n;
    if (!cap) return;
    p = p ? p + 3 : url;
    n = strcspn(p, "?#");
    for (b = p + n; b > p && b[-1] != '/'; b--) ;
    if (b == p && p != url) { o[0] = 0; return; }             /* le nom du site n'est pas un nom de fichier */
    n = octets(b, (size_t)(p + n - b), t, sizeof t);
    propre(t, n, o, cap);
}

void nav_nom_image(const char *url, const char *alt, char *o, size_t cap)
{
    const char *p;
    size_t n, i, lettres = 0, chiffres = 0, dit = 0;
    nav_nom_fichier(url, o, cap);
    p = strrchr(o, '.');
    n = p ? (size_t)(p - o) : strlen(o);
    if (strcspn(o, "~") < n) n = strcspn(o, "~");             /* « GRC-2012-C-01689~orig.jpg » */
    for (i = 0; i < n; i++) { if (o[i] >= '0' && o[i] <= '9') chiffres++; else if ((o[i] | 32) >= 'a' && (o[i] | 32) <= 'z') lettres++; }
    for (p = alt; *p; p++) if ((*p | 32) >= 'a' && (*p | 32) <= 'z') dit++;
    if (dit >= 3 && (n < 3 || chiffres > lettres)) nav_lisible(alt, o, cap);
}

void nav_url_ajout(char *out, size_t cap, const char *s)
{
    static const char H[] = "0123456789ABCDEF";
    size_t k = strlen(out);
    for (; *s && k + 4 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.' || c == '*') out[k++] = (char)c;
        else if (c == ' ') out[k++] = '+';
        else { out[k++] = '%'; out[k++] = H[c >> 4]; out[k++] = H[c & 15]; }
    }
    out[k] = 0;
}

int nav_saisie(const char *u, char *out, size_t cap)
{
    const char *p;
    size_t n;
    while (*u == ' ') u++;
    n = strlen(u);
    while (n && (u[n - 1] == ' ' || u[n - 1] == '\r' || u[n - 1] == '\n')) n--;
    if (n + 10 > cap || !n) return 0;
    if (prefixe(u, "http://") || prefixe(u, "https://") || prefixe(u, "plume:")) { memcpy(out, u, n); out[n] = 0; return 1; }
    for (p = u; p < u + n && *p != ' '; p++) ;
    if (p < u + n) return 0;                                  /* un blanc : des mots */
    {   /* « site.fr », « site.fr/page », « 192.168.1.20 » : un point dans l'hôte, au moins 2 signes après */
        size_t h = strcspn(u, "/?#"), k;
        if (h > n) h = n;
        for (k = h; k > 1; k--) if (u[k - 1] == '.') {
            if (h - k < 1 || u[k] == ':') return 0;
            strcpy(out, "https://"); memcpy(out + 8, u, n); out[8 + n] = 0;
            return 1;
        }
    }
    return 0;
}

/* --- Formulaires --------------------------------------------------------------- */

char *nav_form_donnees(const NavDoc *d, int form, long bouton)
{
    size_t cap = 256;
    long k;
    char *o;
    for (k = 0; k < d->nc; k++) if (d->ch[k].form == form) {   /* au pire, trois signes par octet */
        const NavChamp *c = &d->ch[k];
        cap += strlen(d->pool + c->nom) * 3 + 8;
        if (c->genre == CH_LISTE) cap += 1800; else if (c->valeur > 0) cap += strlen(d->pool + c->valeur) * 3;
    }
    o = (char *)malloc(cap);
    if (!o) return NULL;
    o[0] = 0;
    for (k = 0; k < d->nc; k++) {
        const NavChamp *c = &d->ch[k];
        const char *v = c->valeur >= 0 ? d->pool + c->valeur : "";
        if (c->form != form || c->inactif || !d->pool[c->nom]) continue;
        switch (c->genre) {
        case CH_BOUTON: if (k != bouton) continue; break;
        case CH_EFFACE: continue;
        case CH_CASE: case CH_RADIO: if (!c->coche) continue; if (c->valeur < 0) v = "on"; break;
        case CH_LISTE: {
            const char *p = d->pool + c->options; int i;
            if (!c->nopt) continue;
            for (i = 0; i < c->choix; i++) { p += strlen(p) + 1; p += strlen(p) + 1; }
            v = p + strlen(p) + 1;
            break;
        }
        }
        if (o[0]) strcat(o, "&");
        nav_url_ajout(o, cap, d->pool + c->nom);
        strcat(o, "=");
        nav_url_ajout(o, cap, v);
    }
    return o;
}

/* --- Cookies ---------------------------------------------------------------------- */

#define COOKIES 80
typedef struct { char *t; short nom, val, dom, che; char seul, sur; } Cookie;   /* t : « nom\0valeur\0domaine\0chemin\0 » */
static Cookie pot[COOKIES];
static int nb = 0;

static void oter(int k) { free(pot[k].t); nb--; if (k < nb) memmove(&pot[k], &pot[k + 1], (size_t)(nb - k) * sizeof pot[0]); }
void nav_cookies_oublier(void) { while (nb) oter(nb - 1); }
int nav_cookies_nombre(void) { return nb; }

static int domaine_ok(const char *hote, const char *dom)      /* hote = dom, ou finit par « .dom » */
{
    size_t h = strlen(hote), d = strlen(dom);
    return h == d ? !strcmp(hote, dom) : h > d && !strcmp(hote + h - d, dom) && hote[h - d - 1] == '.';
}

void nav_cookie_recu(const NavAdresse *a, const char *s)
{
    char dom[200], che[200];
    size_t n = strcspn(s, ";"), e, k;
    const char *p = s + n;
    int seul = 1, sur = 0, mort = 0, i;
    Cookie c;
    while (n && s[n - 1] == ' ') n--;
    for (e = 0; e < n && s[e] != '='; e++) ;
    if (e == 0 || e >= n + 1 || n > 3000 || e == n) return;
    strcpy(dom, a->hote);
    strcpy(che, "/");
    while (*p) {                                              /* attributs */
        size_t l, q;
        const char *v;
        while (*p == ';' || *p == ' ') p++;
        l = strcspn(p, ";");
        for (q = 0; q < l && p[q] != '='; q++) ;
        v = q < l ? p + q + 1 : p + l;
        if (nav_egal(p, (int)q, "secure")) sur = 1;
        else if (nav_egal(p, (int)q, "max-age")) { if (*v == '0' || *v == '-') mort = 1; }
        else if (nav_egal(p, (int)q, "expires")) {
            const char *z = v;                                /* une date passée efface : l'année suffit */
            for (; z + 4 <= p + l; z++) if ((z == v || z[-1] == ' ' || z[-1] == '-') && z[0] >= '1' && z[0] <= '2' && z[1] >= '0' && z[1] <= '9' && z[2] >= '0' && z[2] <= '9' && z[3] >= '0' && z[3] <= '9' && atoi(z) < 2020) mort = 1;
        } else if (nav_egal(p, (int)q, "path") && l - q - 1 < sizeof che && *v == '/') { k = (size_t)(p + l - v); if (k < sizeof che) { memcpy(che, v, k); che[k] = 0; } }
        else if (nav_egal(p, (int)q, "domain") && *v) {
            if (*v == '.') v++;
            k = (size_t)(p + l - v);
            if (k && k < sizeof dom) {
                char t[200]; size_t z; int points = 0;
                for (z = 0; z < k; z++) { t[z] = (char)(v[z] >= 'A' && v[z] <= 'Z' ? v[z] + 32 : v[z]); if (t[z] == '.') points++; }
                t[k] = 0;
                /* jamais pour un domaine entier (« .fr », « .co.uk ») ni pour un autre site */
                if (!points || !domaine_ok(a->hote, t) || (points == 1 && k <= 6 && strcmp(t, a->hote))) return;
                strcpy(dom, t); seul = 0;
            }
        }
        p += l;
    }
    if (sur && a->schema != SCH_HTTPS) return;
    for (i = 0; i < nb; i++)
        if (strlen(pot[i].t + pot[i].nom) == e && !strncmp(pot[i].t + pot[i].nom, s, e) && !strcmp(pot[i].t + pot[i].dom, dom) && !strcmp(pot[i].t + pot[i].che, che)) { oter(i); break; }
    if (mort) return;
    if (nb == COOKIES) oter(0);
    memset(&c, 0, sizeof c);
    c.t = (char *)malloc(n + strlen(dom) + strlen(che) + 4);
    if (!c.t) return;
    memcpy(c.t, s, e); c.t[e] = 0;
    c.val = (short)(e + 1);
    memcpy(c.t + c.val, s + e + 1, n - e - 1); c.t[n] = 0;
    c.dom = (short)(n + 1); strcpy(c.t + c.dom, dom);
    c.che = (short)(c.dom + (short)strlen(dom) + 1); strcpy(c.t + c.che, che);
    c.seul = (char)seul; c.sur = (char)sur;
    pot[nb++] = c;
}

void nav_cookies(const NavAdresse *a, char *out, size_t cap)
{
    int i;
    size_t k = 0;
    out[0] = 0;
    for (i = 0; i < nb; i++) {
        const Cookie *c = &pot[i];
        const char *n = c->t, *v = c->t + c->val, *ch = c->t + c->che;
        size_t l = strlen(ch), b = strlen(n) + strlen(v) + 4;
        if (c->sur && a->schema != SCH_HTTPS) continue;
        if (c->seul ? strcmp(a->hote, c->t + c->dom) != 0 : !domaine_ok(a->hote, c->t + c->dom)) continue;
        if (strncmp(a->chemin, ch, l) || (l && ch[l - 1] != '/' && a->chemin[l] && a->chemin[l] != '/' && a->chemin[l] != '?')) continue;
        if (k + b >= cap) break;
        if (k) { strcpy(out + k, "; "); k += 2; }
        strcpy(out + k, n); k += strlen(n);
        out[k++] = '=';
        strcpy(out + k, v); k += strlen(v);
    }
}
