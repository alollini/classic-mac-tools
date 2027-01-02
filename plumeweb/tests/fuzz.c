/* fuzz.c - entrées abîmées au hasard, sous ASAN et UBSAN : sur Mac OS 9 rien ne
 * protège la mémoire, une page malveillante ou cassée ne doit donc jamais faire
 * lire ou écrire hors des blocs.
 *   fuzz <secondes | nombre de tours suivi de t> <graine> <page.html | onglet | css | réponse d'un moteur...> ...
 * Avec des tours (« 60000t »), la même graine refait partout exactement les mêmes essais.
 * Quatre cibles : page entière (réduction, styles, document, mise en page, clics,
 * formulaires), onglet sur disque, réponse HTTP (morceaux, gzip ; du câble ou de
 * l'ordinateur hôte ; du Firefox de l'hôte : ses pages, relues sur place, et sa liste), adresses. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "reseau.h"
#include "nav_page.h"
#include "nav_ff.h"
#include "cv_core.h"
#include "ot_transport.h"
extern int g_langue;
void *cv_mem_malloc(size_t n) { return n > 200000000 ? NULL : malloc(n ? n : 1); }
void *cv_mem_calloc(size_t n, size_t m) { return calloc(n ? n : 1, m ? m : 1); }
void *cv_mem_realloc(void *p, size_t n) { return n > 200000000 ? NULL : realloc(p, n ? n : 1); }
void cv_mem_free(void *p) { free(p); }
void nav_pix_rendre(NavPix *x) { (void)x; }
void app_page_change(NavPage *p, int n) { (void)p; (void)n; }
void journal(const char *s) { (void)s; }
void journal_n(const char *s, long n) { (void)s; (void)n; }
void journal_detail_effacer(void) { }
void journal_detail_ecrire(void) { }
unsigned long journal_us(void) { return 0; }
const char *reseau_certificat(int b) { return b >= 32 && b <= 62 ? "Certificat refusé." : NULL; }
void reseau_etat(EtatReseau *r, int noter) { (void)noter; r->ip = 1; r->classic = 0; }
void nav_temoin(const NavReq *r) { (void)r; }
static unsigned long tic; unsigned long TickCount(void) { return tic += 1; } unsigned long nav_ticks(void) { return TickCount(); }
static unsigned long long g; static unsigned rnd(void) { g ^= g << 13; g ^= g >> 7; g ^= g << 17; return (unsigned)(g >> 11); }

/* --- câble : une réponse abîmée --- */
static const char *rep; static size_t rep_n, rep_p;
OTTransport *ot_transport_create(const char *h, uint16_t p) { OTTransport *t = calloc(1, sizeof *t); (void)h; (void)p; t->state = kOTTransport_Connected; return t; }
OTTransportState ot_transport_pump(OTTransport *t) { return t->state; }
int ot_transport_send(OTTransport *t, const void *d, size_t n) { (void)t; (void)d; return (int)(n > 300 ? 300 : n); }
int ot_transport_recv(OTTransport *t, void *b, size_t n) { size_t k = 1 + rnd() % 900; if (k > n) k = n; if (k > rep_n - rep_p) k = rep_n - rep_p; if (!k) { t->state = kOTTransport_Closed; return -1; } memcpy(b, rep + rep_p, k); rep_p += k; return (int)k; }
void ot_transport_close(OTTransport *t) { (void)t; }
void ot_transport_destroy(OTTransport *t) { free(t); }
#include "certainly.h"
MacTLS_Error MacTLS_Init(void) { return kMacTLS_OK; } void MacTLS_Shutdown(void) { } MacTLS_Context *MacTLS_Create(const char *h, uint16_t p) { (void)h; (void)p; return NULL; }
void MacTLS_ForceTLS12(MacTLS_Context *c) { (void)c; } MacTLS_State MacTLS_Pump(MacTLS_Context *c) { (void)c; return kMacTLS_Error; }
int MacTLS_Write(MacTLS_Context *c, const void *d, size_t n) { (void)c; (void)d; (void)n; return -1; } int MacTLS_Read(MacTLS_Context *c, void *b, size_t n) { (void)c; (void)b; (void)n; return 0; }
void MacTLS_Close(MacTLS_Context *c) { (void)c; } MacTLS_Error MacTLS_GetError(const MacTLS_Context *c) { (void)c; return kMacTLS_OK; }
OSStatus MacTLS_GetOTError(const MacTLS_Context *c) { (void)c; return 0; } int MacTLS_GetBearSSLError(const MacTLS_Context *c) { (void)c; return 0; } void MacTLS_ForgetSession(void) { }

/* --- la porte de l'hôte : la même réponse abîmée, par morceaux au hasard ; il peut dire n'importe quoi --- */
static int par_hote;
static const char *const ENTETES[] = { "", "Content-Type: text/html; charset=\r\n", "Content-Length: 500\r\n", "Content-Length: 0\r\n", "Content-Length: -7\r\n", "Content-Encoding: gzip\r\n", "Transfer-Encoding: chunked\r\n", "Location: \r\nLocation: //\r\n", "Set-Cookie: \r\nSet-Cookie: =;=\r\n", "Content-Disposition: filename=\"\r\n" };
int reseau_par_hote(void) { return par_hote; }
long reseau_direct(void) { return rnd() % 50 ? 0 : -3200; }
int reseau_emule(void) { return 1; }
long reseau_hote_demander(int clair, const char *h, unsigned short p, const char *t, const void *c, size_t n) { (void)clair; (void)h; (void)p; (void)t; (void)c; (void)n; return rnd() % 20 ? 1 + (long)(rnd() % 8) : -(long)(rnd() % 18); }
long reseau_hote_etat(long no, long f[4])
{
    static const long S[] = { 200, 200, 200, 0, 204, 101, 302, 304, 404, 999 };
    (void)no;
    f[0] = S[rnd() % 10]; f[1] = (long)(rnd() % (unsigned)(rep_n - rep_p + 20)); f[2] = -1; f[3] = (long)(rnd() % 7) - 1;
    return rnd() % 6 ? 0 : rnd() % 3 ? 1 : -(long)(rnd() % 18);
}
long reseau_hote_lire(long no, void *b, long max) { size_t k = max > 0 ? rnd() % ((size_t)max + 1) : 0; (void)no; if (k > rep_n - rep_p) k = rep_n - rep_p; memcpy(b, rep + rep_p, k); rep_p += k; return rnd() % 30 ? (long)k : -(long)(rnd() % 18); }
char *reseau_hote_tete(long no, long s) { char *t = malloc(700); int k; (void)no; if (rnd() % 50 == 0) { free(t); return NULL; } sprintf(t, "HTTP/1.1 %03ld \r\n", s); for (k = (int)(rnd() % 5); k > 0; k--) strcat(t, ENTETES[rnd() % 10]); if (rnd() % 20) strcat(t, "\r\n"); return t; }
const char *reseau_hote_erreur(long no, long e) { (void)no; (void)e; return "Refus."; }
void reseau_hote_fermer(long no) { (void)no; }

typedef struct { char *b; size_t n; } Bloc;
static Bloc F[400]; static int nF;
static const char *const MOTS[] = { "<table>", "</table>", "<tr>", "<td colspan=99999>", "<td rowspan=\"-3\" width=1%>", "<div style=\"float:left;width:9999999px\">", "<div style='float:right'>", "</div>", "<ul>", "<li>", "<p>", "&#x110000;", "&#0;", "&", "&amp", "\xF0\x9F\x98\x80", "\xC3", "\xFF\xFE", "<img src=a width=30000 height=1>", "<img width=1 height=30000 src='b'>", "<img src=\"", "<input type=radio name=a>", "<select><option>", "<option selected>", "</select>", "<textarea>", "<form action=//x>", "<a href=\"javascript:x\">", "<a href='#a'>", "<h1>", "<pre>", "\t", "\r\n\r\n", "<!--", "-->", "<![CDATA[", "<script>", "</script>", "<style>", "@media (max-width:", "{", "}", ";", "display:none", "width:calc(100% - 2px)", "text-align:justify", "<br clear=all>", "<noscript>", "<frame src=x>", "<svg>", "<iframe src=y>", "<base href=", "%", "=\"\"", "srcset=\"a 1w,b 99999999999w,,\"", "<center>", "<blockquote>", "<nav>", "\0\0", "m=\"{&quot;murl&quot;:&quot;", "\\u00e9", "<meta http-equiv=refresh content='0;url=", "<td style=\"width:0\">",
    "<rss>", "<feed>", "<item>", "</item>", "<entry>", "</entry>", "<title>", "</title>", "<link href=\"", "<link/>", "<description>", "</description>", "]]>", "<pubDate>, T", "<updated>2026-", "&lt;b&gt;",
    "<label>", "<label for=a>", "</label>", "<input type=checkbox id=a name=b style=display:none>", "<input type=radio id=a name=c>", "<form method=\"POST\" action='//x?q=a b'>",
    "\"_flickrModelRegistry\":\"photo-lite-models\"", "\"sizes\":", "\"s\":{", "\"displayUrl\":\"\\/\\/a.fr\\/12_m.jpg\"", "/collection.json\"", "\"links\"", "\"href\":\"https://a.nasa.gov/b~orig.jpg\"", "~large.jpg",
    "\"contentType\":\"image\"", "\"thumbnail\"", "\"cta\"", "\"url\":\"https:\\/\\/a.fr\\/b.jpg?dl\"", "\"width\":", "\"index\":", "\"gsroffset\":", "read.php?a=http%3A%2F%2Fa", "'" };
/* une adresse sur quatre : un moteur, dont la réponse devient une planche ou des liens directs */
static const char *const MOTEURS[] = { "https://www.flickr.com/search/?text=a%2", "https://commons.wikimedia.org/w/api.php?gsrsearch=x&gsroffset=40", "https://images-api.nasa.gov/search?q=a&page=9",
    "https://www.esa.int/api/search?q=%", "http://frogfind.com/?q=a" };

static Bloc abimer(const Bloc *s)                      /* copie abîmée ; exactement n octets + un zéro, pour qu'ASAN voie tout dépassement */
{
    Bloc o; int k, m = 1 + (int)(rnd() % 12); size_t d = 0, n = s->n;
    if (n > 60000 && rnd() % 4) { d = rnd() % (n - 50000); n = 10000 + rnd() % 40000; }
    o.b = malloc(n + 4096); memcpy(o.b, s->b + d, n); o.n = n;
    for (k = 0; k < m && o.n > 2; k++) {
        size_t p = rnd() % o.n;
        switch (rnd() % 7) {
        case 0: o.b[p] = (char)rnd(); break;
        case 1: { size_t l = 1 + rnd() % 200; if (l > o.n - p) l = o.n - p; memmove(o.b + p, o.b + p + l, o.n - p - l); o.n -= l; break; }
        case 2: case 3: case 4: { const char *w = MOTS[rnd() % (sizeof MOTS / sizeof *MOTS)]; size_t l = strlen(w); int r = rnd() % 5 ? 1 : 1 + (int)(rnd() % 30); while (r-- && o.n + l < n + 4000) { memmove(o.b + p + l, o.b + p, o.n - p); memcpy(o.b + p, w, l); o.n += l; } break; }
        case 5: o.n = p; break;
        case 6: { size_t q = rnd() % o.n, l = 1 + rnd() % 60; if (l > o.n - p) l = o.n - p; if (l > o.n - q) l = o.n - q; memmove(o.b + p, o.b + q, l); break; }
        }
    }
    { char *x = malloc(o.n + 1); memcpy(x, o.b, o.n); x[o.n] = 0; free(o.b); o.b = x; }
    return o;
}

static NavPolices pol;
static long tours;
/* Une incohérence : dite, avec la page en cause. (abort() seul mourait sans un mot : ASAN ne le raconte pas.) */
static void faute(const NavPage *p, const char *quoi)
{
    FILE *f = fopen("/tmp/fuzz_faute.html", "wb");
    if (f) { fwrite(p->html, 1, p->html_n, f); fclose(f); }
    printf("FAUTE au tour %ld : %s. Page reduite : /tmp/fuzz_faute.html\n", tours, quoi); fflush(stdout);
    abort();
}
static void parcourir(NavPage *p)
{
    int l = 40 + (int)(rnd() % 1200); long k, a, b;
    pol.taille = (short)((int[]){ 9, 10, 12, 14 }[rnd() % 4]);
    for (k = 0; k < p->doc.ni; k++) if (rnd() % 3) { p->doc.img[k].nw = (short)(1 + rnd() % 30000); p->doc.img[k].nh = (short)(1 + rnd() % 30000); p->doc.img[k].etat = (unsigned char)(rnd() % 5); }
    if (nav_mise(&p->mise, &p->doc, &pol, l, 100 + (int)(rnd() % 900))) return;
    for (k = 0; k < 6; k++) {
        long y = (long)(rnd() % (unsigned)(p->mise.haut + 200)) - 100, s = nav_mise_sous(&p->mise, (int)(rnd() % 1300) - 50, y), c;
        nav_mise_entre(&p->mise, y, y + 600, &a, &b);
        if (a < 0 || b > p->mise.ns || a > b) faute(p, "tranche visible");
        c = nav_mise_car(&p->mise, &p->doc, &pol, (int)(rnd() % 1300) - 50, y);
        if (c > p->doc.n) faute(p, "lettre sous la souris");
        if (s >= 0 && p->mise.s[s].genre == SG_TEXTE && p->mise.s[s].n) nav_mise_x(&p->mise.s[s], &p->doc, &pol, (long)(rnd() % (unsigned)(p->mise.s[s].n + 1)));
    }
    if (p->doc.nop) nav_mise_op(&p->mise, &p->doc, (long)(rnd() % (unsigned)p->doc.nop));
    for (k = 0; k < p->doc.ne; k++) { const NavEtiq *z = &p->doc.etiq[k]; if (z->ch < 0 || z->ch >= p->doc.nc || z->t0 > z->t1 || z->t1 > p->doc.n || z->i0 > z->i1 || z->i1 > p->doc.ni) faute(p, "label"); }
    for (k = 0; k < p->doc.nf && k < 3; k++) free(nav_form_donnees(&p->doc, (int)k, p->doc.nc ? (long)(rnd() % (unsigned)p->doc.nc) : -1));
    for (k = 0; k < p->mise.ns; k++) { const NavSeg *s = &p->mise.s[k]; if (s->genre == SG_TEXTE && (s->a < 0 || s->a + s->n > p->doc.n)) faute(p, "texte d'un segment"); if (s->lien < 0 || s->lien >= (p->doc.nl ? p->doc.nl : 1)) faute(p, "lien d'un segment"); }
}

typedef struct { const char *b; size_t n, p; } Lec;
static int lit(void *c, void *p, long n) { Lec *l = c; if (n < 0 || (size_t)n > l->n - l->p) return -1; memcpy(p, l->b + l->p, (size_t)n); l->p += (size_t)n; return 0; }
typedef struct { char *b; size_t n; } Ecr;
static int ecr(void *c, void *p, long n) { Ecr *e = c; e->b = realloc(e->b, e->n + (size_t)n + 1); memcpy(e->b + e->n, p, (size_t)n); e->n += (size_t)n; return 0; }

static char *coller(const char *t, const Bloc *x, size_t *n)
{
    size_t l = strlen(t); char *z = malloc(l + x->n + 1);
    memcpy(z, t, l); memcpy(z + l, x->b, x->n); z[l + x->n] = 0; *n = l + x->n;
    if (rnd() % 4 == 0) z[rnd() % l] = (char)rnd();
    return z;
}
static void firefox(NavPage *p, const Bloc *x)
{
    int k, i, b;
    long j, somme = 0;
    char *z;
    for (k = 0; k < 2; k++) {                              /* la même page, puis relue : images et champs passent de l'ancienne à la nouvelle */
        Bloc y = abimer(x);
        z = coller("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nETag: 7\r\nX-Onglet: 9\r\nContent-Location: http://exemple.fr/a?b\r\n\r\n", &y, &rep_n);
        rep = z; rep_p = 0;
        nav_page_ff(p, rnd() & 1 ? 3 : -1, "page", rnd() & 1 ? "12" : NULL, rnd() & 1 ? strdup("n=1") : NULL, "http://exemple.fr/a?b", 1);
        for (i = 0; i < 400 && (p->page || p->etat == PG_STYLES); i++) { if (!p->page) rep_n = rep_p; nav_page_pomper(p, 500, &b); }
        for (j = 0; j < p->doc.ni && j < 5; j++) if (p->pix && !p->pix[j].b) { p->pix[j].b = cv_mem_malloc(50); memset(p->pix[j].b, 1, 50); p->pix[j].n = 50; p->pix[j].type = CV_JPEG; }
        for (j = 0; j < p->doc.nc; j++) p->doc.ch[j].coche ^= 1;
        if (p->doc.nop) parcourir(p);
        free(y.b); free(z);
    }
    nav_page_vider(p);
    z = coller(rnd() & 1 ? "HTTP/1.1 200 OK\r\n\r\nPlume 1\t99\n3\t1\t7\thttp://a.fr/\tTitre\n4\t0\t0\thttps://b.fr/" : "HTTP/1.1 200 OK\r\n\r\nPlume 2\t99\n0\t5\tGroupe\n3\t1\t7\t5\thttp://a.fr/\tTitre\n4\t0\t0\t0\t\tEndormi", x, &rep_n);
    rep = z; rep_p = 0; ff_vite();
    for (i = 0; i < 300; i++) if (ff_pomper(3, 1) & FF_LISTE) break; else nav_net_pomper();
    for (i = 0; i < ff_n; i++) somme += (long)strlen(ff_liste[i].url) + (long)strlen(ff_liste[i].titre) + ff_liste[i].id;
    if (ff_n < 0 || ff_n > 1000000 || somme < 0) faute(p, "liste de Firefox");
    if (rnd() % 4 == 0) { ff_poster("fermer", 3, ""); rep_p = 0; for (i = 0; i < 60; i++) { nav_net_pomper(); ff_pomper(0, 0); } }
    ff_fermer(); nav_net_fermer();
    rep = ""; rep_n = rep_p = 0; free(z);
}

int main(int c, char **v)
{
    long maxi = strchr(v[1], 't') ? atol(v[1]) : 0; time_t fin = time(NULL) + (maxi ? 100000 : atoi(v[1])); int k, i, ev, b;
    static NavPage p, q; Bloc ong = { NULL, 0 };
    g = (unsigned long long)atoll(v[2]) * 2654435761u + 88172645463325252ULL;
    for (k = 0; k < NAV_POLICES; k++) { for (i = 0; i < 256; i++) pol.p[k].l[i] = (unsigned char)(i < 32 ? 0 : 3 + (i * 7 + k) % 9); pol.p[k].asc = 10; pol.p[k].desc = 3; pol.p[k].inter = 1; }
    for (k = 3; k < c && nF < 400; k++) { FILE *f = fopen(v[k], "rb"); long n; if (!f) continue; fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); if (n > 1500000) { fclose(f); continue; } F[nF].b = malloc((size_t)n + 1); F[nF].n = fread(F[nF].b, 1, (size_t)n, f); fclose(f); nF++; }
    nav_page_init(&p);
    while (time(NULL) < fin && (!maxi || tours < maxi)) {
        Bloc x = abimer(&F[rnd() % (unsigned)nF]);
        const char *u = rnd() % 4 ? "http://exemple.fr/a/b?c=d" : MOTEURS[rnd() % 5];
        tours++;
        g_langue = rnd() & 1;
        if (tours % 12 == 3) firefox(&p, &x);
        else if (tours % 4 == 3) {                         /* réponse HTTP */
            static const char *const T[] = { "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: text/html; charset=iso-8859-1\r\n\r\n4\r\nabcd\r\n", "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: 500\r\n\r\n\x1f\x8b\x08\0\0\0\0\0\0\3", "HTTP/1.1 302 Found\r\nLocation: /x\r\nSet-Cookie: a=b; Domain=.fr; Path=/\r\n\r\n", "HTTP/1.1 100 Continue\r\n\r\nHTTP/1.0 200\r\nContent-Length: 99999999999\r\n\r\n", "" };
            const char *t = T[rnd() % 6]; size_t l = strlen(t); char *z;
            if (t == T[2]) l += 7;
            z = malloc(l + x.n + 1); memcpy(z, t, l); memcpy(z + l, x.b, x.n); z[l + x.n] = 0;
            if (rnd() % 3 == 0 && l) z[rnd() % l] = (char)rnd();
            rep = z; rep_n = l + x.n; rep_p = 0; par_hote = (int)(rnd() & 1);
            nav_page_aller(&p, u[4] == 's' ? "http://www.flickr.com/search/?text=a" : u, rnd() % 5 ? NULL : strdup("a=b"), rnd() & 1 ? "http://exemple.fr/" : "https://exemple.fr:8443/x?y=z");
            for (i = 0; i < 400 && p.page; i++) { ev = nav_page_pomper(&p, 500, &b); if (ev & NP_FICHIER) { cv_mem_free(p.fichier); p.fichier = NULL; } if (p.redirs) break; rep_p = rep_p >= rep_n && !p.page ? 0 : rep_p; }
            if (p.doc.nop) parcourir(&p);
            nav_page_vider(&p);
            free(z);
        } else if (tours % 4 == 2 && ong.n) {              /* onglet sur disque */
            Bloc y = abimer(&ong); Lec l; NavFlux f; NavPage *o = &q; char s1[300], s2[100];
            if (rnd() % 3 == 0 && y.n > 60) { size_t w = rnd() % (y.n - 4); y.b[w] = 0; y.b[w + 1] = (char)(rnd() % 3); y.b[w + 2] = (char)rnd(); y.b[w + 3] = (char)rnd(); }
            f.io = lit; f.ctx = &l; l.b = y.b; l.n = y.n; l.p = 0;
            nav_onglet_entete(&f, s1, sizeof s1, s2, sizeof s2);
            l.p = 0; nav_page_init(o);
            if (!nav_onglet_lire(o, &f)) parcourir(o);
            nav_page_vider(o);
            free(y.b);
        } else {                                           /* page */
            const char *jeu = rnd() % 6 ? NULL : "iso-8859-1";
            char *h = nav_resultats(u, x.b, x.n, &jeu);
            if (!nav_page_poser(&p, u, h ? h : x.b, h ? strlen(h) : x.n, jeu)) {
                for (i = 0; i < NAV_FEUILLES; i++) if (p.feuille[i]) { nav_net_oublier(p.feuille[i]); p.feuille[i]->etat = NR_FINIE; p.feuille[i]->statut = 200; { Bloc s = abimer(&F[rnd() % (unsigned)nF]); p.feuille[i]->recu = s.b; p.feuille[i]->recu_n = s.n; } }
                for (i = 0; i < 6; i++) { ev = nav_page_pomper(&p, 500, &b); if (ev & NP_CONTENU) break; for (k = 0; k < NAV_FEUILLES; k++) if (p.feuille[k] && p.feuille[k]->etat != NR_FINIE) { nav_net_oublier(p.feuille[k]); p.feuille[k]->etat = NR_ERREUR; } }
                parcourir(&p); parcourir(&p);
                if (rnd() % 10 == 0 && p.doc.nop) { Ecr e = { NULL, 0 }; NavFlux f; long j; f.io = ecr; f.ctx = &e;
                    for (j = 0; j < p.doc.ni && j < 5; j++) { p.pix[j].b = cv_mem_malloc(50); memset(p.pix[j].b, (int)j, 50); p.pix[j].n = 50; p.pix[j].type = CV_JPEG; p.doc.img[j].nw = p.doc.img[j].nh = 10; }
                    for (j = 0; j < p.doc.nc; j++) p.doc.ch[j].coche ^= 1;
                    if (!nav_onglet_ecrire(&p, &f)) { free(ong.b); ong.b = e.b; ong.n = e.n; } else free(e.b); }
                { char r[NAV_URL * 2]; long j; for (j = 1; j < p.doc.nl && j < 30; j++) nav_page_lien(&p, p.doc.pool + p.doc.lien[j], r, sizeof r); }
            }
            free(h);
            nav_page_vider(&p);
        }
        if (x.n < 3000) { char r[NAV_URL]; NavAdresse a; char *m = nav_interne(x.b, r, sizeof r); free(m); nav_saisie(x.b, r, sizeof r); nav_adresse(x.b, &a); nav_absolue("http://a.fr/b/c", x.b, r, sizeof r); nav_recherche(x.b, r, sizeof r);
            strcpy(a.hote, "www.exemple.fr"); strcpy(a.chemin, "/a/b"); a.schema = SCH_HTTPS; nav_cookie_recu(&a, x.b); { char *z = malloc(x.n + 40); sprintf(z, "a=b; Domain=%s", x.b); nav_cookie_recu(&a, z); sprintf(z, "%.20s=c; path=/%s", x.b, x.b); nav_cookie_recu(&a, z); free(z); } nav_cookies(&a, r, sizeof r); if (rnd() % 50 == 0) nav_cookies_oublier(); }
        free(x.b);
    }
    free(ong.b); nav_cookies_oublier();
    printf("%ld essais sans faute\n", tours);
    return 0;
}
