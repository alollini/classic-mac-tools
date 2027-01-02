/* nav_page.c - voir nav_page.h */
#include <string.h>
#include <stdlib.h>
#include "nav_page.h"
#include "nav_ff.h"
#include "cv_core.h"
#include "../../plume/src/texte.h"

#define IMAGES_MAX (24UL * 1024 * 1024)      /* fichiers d'images gardés pour une page */
#define ATTENTE_STYLES 42                    /* 0,7 s : au-delà, le texte s'affiche sans attendre les styles */

static const char ACC_PAGE[] = "text/html,application/xhtml+xml,text/plain;q=0.8,image/*;q=0.5,*/*;q=0.3";
static const char ACC_IMG[] = "image/jpeg,image/png,image/gif,image/webp;q=0.8";     /* pas d'AVIF : rien ne le lit ici */

void nav_page_init(NavPage *p) { memset(p, 0, sizeof *p); }

static NavReq *req(const char *url, const char *origine, const char *accepte, size_t max)
{
    NavReq *r = (NavReq *)calloc(1, sizeof *r);
    if (!r) return NULL;
    r->liaison = -1;
    strncpy(r->url, url, sizeof r->url - 1);
    if (origine && !strncmp(origine, "http", 4)) { strncpy(r->origine, origine, sizeof r->origine - 1); r->origine[strcspn(r->origine, "#")] = 0; }
    r->accepte = accepte; r->max = max;
    r->noter = accepte == ACC_PAGE;      /* la page elle-même : ses temps vont au journal */
    return r;
}
static void lacher(NavReq **r) { if (*r) { nav_net_oublier(*r); free(*r); *r = NULL; } }

static void lacher_images(NavPage *p) { int k; for (k = 0; k < NAV_REQ_IMG; k++) lacher(&p->img[k]); for (k = 0; k < 2; k++) lacher(&p->extra[k]); }
static void lacher_styles(NavPage *p)
{
    int k;
    for (k = 0; k < NAV_FEUILLES; k++) { lacher(&p->feuille[k]); cv_mem_free(p->style[k]); p->style[k] = NULL; p->style_n[k] = 0; }
    p->nf = 0;
    cv_mem_free(p->interne_css); p->interne_css = NULL; p->interne_n = 0;
}

void nav_pix_rendre(NavPix *x);              /* nav_vue.c : rend la vue à l'écran */

static void rendre_pix(NavPage *p)
{
    long k;
    if (p->pix) for (k = 0; k < p->doc.ni; k++) { cv_mem_free(p->pix[k].b); nav_pix_rendre(&p->pix[k]); }
    cv_mem_free(p->pix); p->pix = NULL; p->octets = 0;
}

static void vider_contenu(NavPage *p)
{
    lacher_images(p); lacher_styles(p);
    rendre_pix(p);
    nav_mise_liberer(&p->mise); nav_doc_liberer(&p->doc); nav_css_liberer(p->css); p->css = NULL;
    cv_mem_free(p->html); p->html = NULL; p->html_n = 0;
    free(p->extras); p->extras = NULL;
    p->suite[0] = 0; p->complete = 0;
}

void nav_page_vider(NavPage *p)
{
    lacher(&p->page);
    vider_contenu(p);
    free(p->fichier);
    memset(p, 0, sizeof *p);
}

int nav_page_occupee(const NavPage *p)
{
    int k;
    if (p->page || p->suite[0]) return 1;
    for (k = 0; k < NAV_FEUILLES; k++) if (p->feuille[k]) return 1;
    for (k = 0; k < NAV_REQ_IMG; k++) if (p->img[k]) return 1;
    return p->extra[0] || p->extra[1] || p->extras;
}

void nav_page_arreter(NavPage *p)
{
    lacher(&p->page); lacher_images(p);
    free(p->extras); p->extras = NULL;
    p->suite[0] = 0; p->vers[0] = 0;
}

/* (Re)lit la page réduite avec les règles connues ; les images déjà reçues sont gardées */
static int relire(NavPage *p)
{
    NavDoc d;
    NavPix *x = NULL;
    long k, i = 0;
    if (nav_doc_lire(&d, p->html, p->html_n, p->css)) { nav_doc_liberer(&d); return -1; }
    if (d.ni) {
        x = (NavPix *)cv_mem_malloc((size_t)d.ni * sizeof *x);
        if (!x) { nav_doc_liberer(&d); return -1; }
        memset(x, 0, (size_t)d.ni * sizeof *x);
    }
    for (k = 0; k < d.ni && p->pix; k++) {              /* même ordre : l'image suivante de même adresse */
        long j;
        for (j = i; j < p->doc.ni && j < i + 40; j++)
            if (p->pix[j].b && !strcmp(d.pool + d.img[k].src, p->doc.pool + p->doc.img[j].src)) {
                x[k] = p->pix[j]; p->pix[j].b = NULL; p->pix[j].vue = NULL;
                d.img[k].nw = p->doc.img[j].nw; d.img[k].nh = p->doc.img[j].nh; d.img[k].etat = p->doc.img[j].etat;
                i = j + 1;
                break;
            }
    }
    if (p->doc.nop) app_page_change(p, 0);
    if (d.nc == p->doc.nc) for (k = 0; k < d.nc; k++) {  /* déjà rempli pendant que les styles arrivaient : gardé */
        const NavChamp *c = &p->doc.ch[k];
        if (c->genre != d.ch[k].genre) break;
        d.ch[k].coche = c->coche; d.ch[k].choix = c->choix;
        if (c->valeur >= 0 && c->valeur != c->valeur0) { long a = nav_pool(&d, p->doc.pool + c->valeur, strlen(p->doc.pool + c->valeur)); d.ch[k].valeur = a; }
    }
    p->change++;
    lacher_images(p);                                   /* les demandes en cours visaient les anciens numéros */
    rendre_pix(p);
    nav_doc_liberer(&p->doc);
    p->doc = d; p->pix = x;
    for (k = 0; k < d.ni; k++) p->octets += x[k].n;
    return 0;
}

/* Feuilles qui ne contiennent que des polices ou des icônes : pas demandées */
static int feuille_utile(const char *u)
{
    static const char *const N[] = { "fonts.googleapis", "typekit", "fontawesome", "font-awesome", "fonts.bunny", "material-icons", "/fonts.css", "print.css", NULL };
    int k;
    for (k = 0; N[k]; k++) if (strstr(u, N[k])) return 0;
    return 1;
}

static void ajouter_feuille(NavPage *p, const char *base, const char *ref)
{
    char u[NAV_URL * 2];
    int k;
    if (p->nf >= NAV_FEUILLES || nav_absolue(base, ref, u, sizeof u) || !feuille_utile(u)) return;
    for (k = 0; k < p->nf; k++) if (p->feuille[k] && !strcmp(p->feuille[k]->url, u)) return;
    p->feuille[p->nf] = req(u, p->url, "text/css,*/*;q=0.1", 700UL * 1024);
    if (p->feuille[p->nf]) { nav_net_demander(p->feuille[p->nf]); p->nf++; }
}

typedef struct { NavPage *p; const char *base; } Importe;
static void importe(void *ctx, const char *url) { Importe *i = (Importe *)ctx; ajouter_feuille(i->p, i->base, url); }

/* Toutes les règles, dans l'ordre : feuilles liées, puis <style> de la page */
static void monter_styles(NavPage *p)
{
    NavCss *c = nav_css_creer();
    int k;
    if (!c) return;
    for (k = 0; k < p->nf; k++) if (p->style[k]) nav_css_lire(c, p->style[k], p->style_n[k], NULL, NULL);
    if (p->interne_css) nav_css_lire(c, p->interne_css, p->interne_n, NULL, NULL);
    nav_css_liberer(p->css);
    p->css = c;
}

/* Adresses url(...) d'une feuille : polices et fonds. Seulement pour une visite
 * complète d'espacelollini.com, qui prend pour un robot qui ne les demande pas. */
static void noter_extras(NavPage *p, const char *base, const char *s, size_t n)
{
    const char *q = s, *fin = s + n;
    size_t l = p->extras ? strlen(p->extras) : 0;
    while (q + 5 < fin && l < 12000) {
        char v[NAV_URL], u[NAV_URL * 2]; size_t k = 0; char *t;
        if (memcmp(q, "url(", 4)) { q++; continue; }
        q += 4;
        while (q < fin && (*q == '"' || *q == '\'' || *q == ' ')) q++;
        while (q < fin && *q != ')' && *q != '"' && *q != '\'' && k < sizeof v - 1) v[k++] = *q++;
        v[k] = 0;
        if (nav_absolue(base, v, u, sizeof u)) continue;
        if (p->extras && strstr(p->extras, u)) continue;
        t = (char *)realloc(p->extras, l + strlen(u) + 2);
        if (!t) return;
        p->extras = t;
        strcpy(t + l, u); strcat(t, "\n"); l += strlen(u) + 1;
    }
}

int nav_page_poser(NavPage *p, const char *url, const char *html, size_t n, const char *jeu)
{
    NavReduit r;
    char base[NAV_URL * 2];
    NavAdresse a;
    int k;
    const long ff = !p->page ? 0 : p->page->onglet > 0 ? p->page->onglet : p->page->ff;
    const int garde = ff && ff == p->ff && p->page->relire && p->doc.nop && p->montree && nav_memes_pages(url, p->url);
    if (nav_reduire(&r, html, n, jeu)) { nav_reduit_liberer(&r); strcpy(p->erreur, L("Mémoire insuffisante pour cette page.", "Not enough memory for this page.")); return -1; }
    if (!strncmp(url, "http", 4) && r.lettres < 40 && r.script) {      /* page vide sans JavaScript : le dire */
        const char *m = L("<p><i>Cette page est fabriquée par du JavaScript : sans lui, il n'y a rien à lire ici.</i></p>",
                          "<p><i>This page is built by JavaScript: without it, there is nothing to read here.</i></p>");
        char *t = (char *)cv_mem_malloc(r.n + strlen(m) + 1);
        if (t) { strcpy(t, m); memcpy(t + strlen(m), r.t ? r.t : "", r.n); r.n += strlen(m); t[r.n] = 0; cv_mem_free(r.t); r.t = t; }
    }
    if (garde) {                                        /* relire() reprendra les images et les champs de l'ancienne */
        lacher_images(p); lacher_styles(p);
        cv_mem_free(p->html); p->html = NULL;
        free(p->extras); p->extras = NULL; p->suite[0] = 0;
    } else {
        if (p->doc.nop) app_page_change(p, 1);
        vider_contenu(p);
        p->defil = 0; p->montree = 0;
    }
    p->ff = ff; p->version = ff ? p->page->version : 0;
    p->change++;
    strncpy(p->url, url, sizeof p->url - 1); p->url[sizeof p->url - 1] = 0;
    nav_lisible(r.titre, p->titre, sizeof p->titre);
    p->html = r.t; p->html_n = r.n; r.t = NULL;
    p->interne_css = r.css; p->interne_n = r.css_n; r.css = NULL;
    p->erreur[0] = 0;
    if (!r.base[0] || nav_absolue(url, r.base, base, sizeof base)) strcpy(base, p->url);
    if (r.base[0]) {                                    /* <base> : gardée en tête de la page réduite */
        /* les liens sont résolus au clic d'après p->url ; une base différente est rare et courte */
        char *t = (char *)cv_mem_malloc(p->html_n + strlen(base) + 40);
        if (t) {
            strcpy(t, "<base href=\""); strcat(t, base); strcat(t, "\">");
            k = (int)strlen(t);
            memcpy(t + k, p->html, p->html_n + 1);
            cv_mem_free(p->html); p->html = t; p->html_n += (size_t)k;
        }
    }
    p->complete = !ff && !nav_adresse(p->url, &a) && strstr(a.hote, "espacelollini.com") != NULL;
    for (k = 0; k < r.nf; k++) ajouter_feuille(p, base, r.feuilles[k]);
    if (p->interne_css) { Importe i; NavCss *c = nav_css_creer(); i.p = p; i.base = base; if (c) { nav_css_lire(c, p->interne_css, p->interne_n, importe, &i); nav_css_liberer(c); } }
    if (p->complete && p->interne_css) noter_extras(p, base, p->interne_css, p->interne_n);
    if (r.suite_s >= 0 && r.suite_s <= 10 && p->redirs < 6 && !nav_absolue(base, r.suite, p->suite, sizeof p->suite)) {
        if (nav_memes_pages(p->suite, p->url)) p->suite[0] = 0;
        else p->suite_t = nav_ticks() + (unsigned long)r.suite_s * 60 + 30;
    }
    nav_reduit_liberer(&r);
    p->etat = PG_STYLES; p->t_styles = nav_ticks();
    return 0;
}

/* Base des adresses de la page : son adresse, ou <base href> */
static const char *base_de(const NavPage *p, char *t, size_t cap)
{
    if (p->html && !strncmp(p->html, "<base href=\"", 12)) {
        size_t n = strcspn(p->html + 12, "\"");
        if (n < cap) { memcpy(t, p->html + 12, n); t[n] = 0; return t; }
    }
    return p->url;
}

int nav_page_lien(const NavPage *p, const char *ref, char *out, size_t cap)      /* adresse d'un lien de la page */
{
    char t[NAV_URL * 2];
    return nav_absolue(base_de(p, t, sizeof t), ref, out, cap);
}

void nav_page_aller(NavPage *p, const char *url, char *corps, const char *origine)
{
    char u[NAV_URL * 2], vers[NAV_URL * 2];
    nav_page_arreter(p);
    p->redirs = 0; p->essai_http = 0; p->erreur[0] = 0;
    strncpy(u, url, sizeof u - 1); u[sizeof u - 1] = 0;
    if (!strncmp(u, "https://frogfind.com", 20) || !strncmp(u, "https://www.frogfind.com", 24))
        memmove(u + 4, u + 5, strlen(u + 5) + 1);       /* fait pour être lu en http : son certificat ne vaut rien */
    if (!strncmp(u, "plume:", 6)) {                     /* page interne : tout de suite */
        char *h;
        free(corps);
        vers[0] = 0;
        h = nav_interne(u + 6, vers, sizeof vers);
        if (h) { nav_page_poser(p, u, h, strlen(h), "utf-8"); free(h); return; }
        if (!vers[0]) strcpy(vers, "plume:recherche");
        if (strncmp(vers, "plume:", 6) || strcmp(vers, u)) nav_page_aller(p, vers, NULL, NULL);
        return;
    }
    strcpy(p->vers, u);
    p->page = req(u, origine, ACC_PAGE, 0);
    if (!p->page) { free(corps); strcpy(p->erreur, L("Mémoire insuffisante.", "Not enough memory.")); return; }
    if (corps) { p->page->corps = corps; p->page->corps_n = strlen(corps); }
    nav_net_demander(p->page);
}

void nav_page_ff(NavPage *p, long id, const char *op, const char *reste, char *corps, const char *vers, int relire)
{
    char u[NAV_URL * 2];
    nav_page_arreter(p);
    p->redirs = 0; p->essai_http = 0; p->erreur[0] = 0;
    if (vers != p->vers) { strncpy(p->vers, vers, sizeof p->vers - 1); p->vers[sizeof p->vers - 1] = 0; }
    p->page = ff_adresse(u, sizeof u, op, id > 0 ? id : 0, reste) ? NULL : req(u, NULL, ACC_PAGE, 0);
    if (!p->page) { free(corps); strcpy(p->erreur, L("Mémoire insuffisante.", "Not enough memory.")); return; }
    p->page->direct = 1; p->page->ff = id; p->page->relire = (char)relire;
    if (corps) { p->page->corps = corps; p->page->corps_n = strlen(corps); }
    nav_net_demander(p->page);
}

static int est_type(const char *t, const char *d) { return !strncmp(t, d, strlen(d)); }

/* Texte brut -> <pre> */
static char *en_pre(const char *s, size_t n, size_t *on)
{
    size_t k, o = 0, plus = 0;
    char *t;
    for (k = 0; k < n; k++) if (s[k] == '<' || s[k] == '&') plus += 4;
    t = (char *)cv_mem_malloc(n + plus + 32);
    if (!t) return NULL;
    strcpy(t, "<pre>\n"); o = 6;
    for (k = 0; k < n; k++) {
        if (s[k] == '<') { memcpy(t + o, "&lt;", 4); o += 4; }
        else if (s[k] == '&') { memcpy(t + o, "&amp;", 5); o += 5; }
        else t[o++] = s[k];
    }
    t[o] = 0; *on = o;
    return t;
}

static int page_recue(NavPage *p)
{
    NavReq *r = p->page;
    char u[NAV_URL * 2];
    const char *t = r->type;
    int ev = NP_ERREUR;
    if (r->statut >= 300 && r->statut < 400 && r->lieu[0]) {        /* redirection */
        NavReq *q;
        const char *f = strchr(p->vers, '#');
        if (++p->redirs > 10 || nav_absolue(r->url, r->lieu, u, sizeof u)) { strcpy(p->erreur, L("Trop de redirections.", "Too many redirects.")); lacher(&p->page); return ev; }
        if (f && !strchr(u, '#') && strlen(u) + strlen(f) < sizeof u) strcat(u, f);
        q = req(u, r->origine, ACC_PAGE, 0);
        if (q && r->corps && (r->statut == 307 || r->statut == 308)) { q->corps = r->corps; q->corps_n = r->corps_n; r->corps = NULL; }
        lacher(&p->page);
        if (!q) return ev;
        p->page = q; strcpy(p->vers, u);
        nav_net_demander(q);
        return 0;
    }
    if (r->ff && r->statut != 200) {
        strcpy(p->erreur, L("Cet onglet n'est plus dans Firefox, ou sa page lui est réservée.", "This tab is no longer in Firefox, or its page is private to it."));
        lacher(&p->page);
        return ev;
    }
    strcpy(u, r->ff && r->lieu[0] ? r->lieu : p->vers);              /* de Firefox : la vraie adresse, celle où il est arrivé */
    p->vers[0] = 0;
    if (r->statut >= 400 && r->recu_n < 20) {                       /* erreur sans explication */
        char n[12]; int k = 11, v = r->statut;
        n[11] = 0; do { n[--k] = (char)('0' + v % 10); v /= 10; } while (v && k);
        strcpy(p->erreur, L("Le site répond : erreur ", "The site answers: error ")); strcat(p->erreur, n + k); strcat(p->erreur, ".");
        strcpy(p->vers, u);
        lacher(&p->page);
        return ev;
    }
    {   /* type absent ou vague : le contenu décide */
        const char *s = r->recu; size_t k = 0;
        while (k < r->recu_n && k < 200 && (unsigned char)s[k] <= ' ') k++;
        if ((!t[0] || est_type(t, "text/plain") || est_type(t, "application/octet-stream")) && k + 5 < r->recu_n &&
            (nav_egal(s + k, 5, "<!doc") || nav_egal(s + k, 5, "<html"))) t = "text/html";
        else if (cv_detect((unsigned char *)r->recu, r->recu_n) >= CV_WEBP && cv_detect((unsigned char *)r->recu, r->recu_n) <= CV_GIF) t = "image/";
        else if (!t[0]) t = "text/plain";
    }
    if (est_type(t, "text/html") || est_type(t, "application/xhtml") || est_type(t, "text/xml") || est_type(t, "application/xml") || est_type(t, "application/rss") || est_type(t, "application/atom")) {
        const char *jeu = r->jeu;
        char *h = r->ff ? NULL : nav_resultats(u, r->recu, r->recu_n, &jeu);       /* recherche d'images : une planche ; flux RSS : une liste */
        ev = nav_page_poser(p, u, h ? h : r->recu, h ? strlen(h) : r->recu_n, jeu) ? NP_ERREUR : 0;
        free(h);
    } else if (est_type(t, "application/json")) {
        const char *jeu = r->jeu;
        char *h = nav_resultats(u, r->recu, r->recu_n, &jeu);
        size_t n = 0;
        char *q = h ? NULL : en_pre(r->recu, r->recu_n, &n);
        if (h || q) ev = nav_page_poser(p, u, h ? h : q, h ? strlen(h) : n, "utf-8") ? NP_ERREUR : 0;
        free(h); cv_mem_free(q);
    } else if (est_type(t, "text/") || est_type(t, "application/javascript")) {
        size_t n; char *h = en_pre(r->recu, r->recu_n, &n);
        if (h) { ev = nav_page_poser(p, u, h, n, r->jeu[0] ? r->jeu : NULL) ? NP_ERREUR : 0; cv_mem_free(h); }
    } else if (est_type(t, "image/") && !strstr(t, "svg")) {
        char h[NAV_URL * 2 + 60];
        strcpy(h, "<center><img src=\""); strcat(h, u); strcat(h, "\"></center>");
        ev = nav_page_poser(p, u, h, strlen(h), "utf-8") ? NP_ERREUR : 0;
        nav_nom_fichier(u, p->titre, sizeof p->titre);
    } else {                                                        /* fichier à enregistrer */
        nav_nom_fichier(r->nom[0] ? r->nom : u, p->nom_fichier, sizeof p->nom_fichier);      /* « Mon%20archive.sit » -> « Mon archive.sit » */
        strcpy(p->type_fichier, r->type);
        cv_mem_free(p->fichier);
        p->fichier = r->recu; p->fichier_n = r->recu_n; r->recu = NULL;
        ev = NP_FICHIER;
    }
    if (ev == NP_ERREUR && !p->erreur[0]) strcpy(p->erreur, L("Mémoire insuffisante pour cette page.", "Not enough memory for this page."));
    lacher(&p->page);
    return ev;
}

/* Une image arrivée : gardée telle quelle ; sa taille réelle est lue dans son en-tête */
static int image_recue(NavPage *p, int k)
{
    NavReq *r = p->img[k];
    long i = p->img_no[k];
    int ev = 0;
    if (i < p->doc.ni) {
        NavImg *im = &p->doc.img[i];
        NavPix *x = &p->pix[i];
        int w = 0, h = 0, ty = r->etat == NR_FINIE && r->statut == 200 ? cv_detect((unsigned char *)r->recu, r->recu_n) : CV_NONE;
        cv_infos inf;
        if (ty == CV_WEBP) { if (!cv_webp_infos((unsigned char *)r->recu, r->recu_n, &inf)) { w = inf.w; h = inf.h; } }
        else if (ty == CV_JPEG || ty == CV_PNG || ty == CV_GIF) cv_dimensions((unsigned char *)r->recu, r->recu_n, &w, &h);
        if (w <= 0 || h <= 0 || w > 30000 || h > 30000) { im->etat = IE_ECHEC; if (!im->w || !im->h) ev = NP_TAILLES; }
        else if (w < 40 && h < 40 && !im->w) { im->etat = IE_INUTILE; ev = NP_TAILLES; }      /* icône : inutile à la lecture */
        else {
            int w0, h0, w1, h1, place = IM_CENTRE;
            long o;
            for (o = 0; o < p->doc.nop; o++) if (p->doc.op[o].op == NO_IMAGE && p->doc.op[o].x == i) { place = p->doc.op[o].a; break; }
            nav_taille_image(im, place, p->mise.larg, 600, 12, &w0, &h0);
            x->b = (unsigned char *)r->recu; x->n = r->recu_n; x->type = (short)ty; r->recu = NULL;
            p->change++;
            p->octets += x->n;
            im->nw = (short)w; im->nh = (short)h; im->etat = IE_RECUE;
            nav_taille_image(im, place, p->mise.larg, 600, 12, &w1, &h1);
            p->image_venue = i;
            ev = w0 == w1 && h0 == h1 ? NP_IMAGE : NP_TAILLES;     /* la place était juste : rien ne bouge */
        }
    }
    lacher(&p->img[k]);
    return ev;
}

/* Demande les images dont la place est proche de l'écran */
static void demander_images(NavPage *p, int hvue)
{
    long a, b, k, y0 = p->defil - hvue, y1 = p->defil + 3L * hvue;
    int libre;
    if (p->octets > IMAGES_MAX) return;
    if (p->complete) { y0 = 0; y1 = p->mise.haut + 1; }
    nav_mise_entre(&p->mise, y0, y1, &a, &b);
    for (k = a; k < b; k++) {
        const NavSeg *s = &p->mise.s[k];
        NavImg *im;
        char t[NAV_URL * 2], u[NAV_URL * 2];
        if (s->genre != SG_IMAGE || s->y >= y1) continue;
        im = &p->doc.img[s->a];
        if (im->etat != IE_RIEN) continue;
        for (libre = 0; libre < NAV_REQ_IMG && p->img[libre]; libre++) ;
        if (libre == NAV_REQ_IMG) return;
        if (nav_absolue(base_de(p, t, sizeof t), p->doc.pool + im->src, u, sizeof u)) { im->etat = IE_ECHEC; continue; }
        if (p->ff) {                                    /* par Firefox : ses droits, son cache, et du JPEG à la place d'AVIF */
            if (ff_adresse(t, sizeof t, "image", p->ff, u)) { im->etat = IE_ECHEC; continue; }
            strcpy(u, t);
        }
        p->img[libre] = req(u, p->ff ? NULL : p->url, ACC_IMG, 8UL * 1024 * 1024);
        if (!p->img[libre]) return;
        p->img[libre]->direct = p->ff != 0;
        p->img_no[libre] = s->a;
        im->etat = IE_DEMANDEE;
        nav_net_demander(p->img[libre]);
    }
}

int nav_page_pomper(NavPage *p, int hvue, int *bouge)
{
    int ev = 0, k;
    *bouge = nav_net_pomper();
    if (p->page) {
        if (p->page->etat == NR_FINIE) { ev |= page_recue(p); *bouge = 1; }
        else if (p->page->etat == NR_ERREUR) {
            if (p->essai_http && !p->page->certif && !strncmp(p->vers, "https://", 8)) {     /* adresse tapée sans http(s) : l'autre essai ; jamais en clair après un certificat refusé */
                char u[NAV_URL * 2];
                p->essai_http = 0;
                strcpy(u, "http://"); strcat(u, p->vers + 8);
                lacher(&p->page);
                strcpy(p->vers, u);
                p->page = req(u, NULL, ACC_PAGE, 0);
                if (p->page) nav_net_demander(p->page);
                return ev;
            }
            strcpy(p->erreur, p->page->erreur);
            lacher(&p->page);
            return ev | NP_ERREUR;
        }
    }
    if (p->etat == PG_STYLES) {
        int reste = 0;
        char u[NAV_URL * 2];
        for (k = 0; k < p->nf; k++) {
            NavReq *r = p->feuille[k];
            if (!r) continue;
            if (r->etat == NR_FINIE || r->etat == NR_ERREUR) {
                if (r->etat == NR_FINIE && r->statut == 200) {
                    Importe i; NavCss *c;
                    p->style[k] = r->recu; p->style_n[k] = r->recu_n; r->recu = NULL;
                    strcpy(u, r->url);
                    i.p = p; i.base = u;
                    if (p->style_n[k] && strstr(p->style[k], "@import") && (c = nav_css_creer()) != NULL) { nav_css_lire(c, p->style[k], p->style_n[k], importe, &i); nav_css_liberer(c); }
                    if (p->complete) noter_extras(p, u, p->style[k], p->style_n[k]);
                }
                lacher(&p->feuille[k]);
            } else reste++;
        }
        if (!reste || nav_ticks() - p->t_styles > 12 * 60) {         /* tous là (ou trop lents) : version définitive */
            monter_styles(p);
            lacher_styles(p);
            if (relire(p)) { strcpy(p->erreur, L("Mémoire insuffisante pour cette page.", "Not enough memory for this page.")); ev |= NP_ERREUR; }
            p->etat = PG_PRETE;
            ev |= p->montree ? NP_CONTENU : NP_CONTENU | NP_NOUVELLE;
            p->montree = 1;
            return ev;
        }
        if (!p->montree && nav_ticks() - p->t_styles > ATTENTE_STYLES) {   /* styles en retard : le texte d'abord */
            monter_styles(p);
            relire(p);
            p->montree = 1;
            return ev | NP_CONTENU | NP_NOUVELLE;
        }
        return ev;
    }
    for (k = 0; k < NAV_REQ_IMG; k++)
        if (p->img[k] && (p->img[k]->etat == NR_FINIE || p->img[k]->etat == NR_ERREUR)) {
            k = image_recue(p, k);
            if (k & NP_IMAGE) return ev | k;                          /* une à la fois : image_venue la désigne */
            ev |= k;
            break;
        }
    if (p->etat == PG_PRETE && p->mise.ns) demander_images(p, hvue);
    for (k = 0; k < 2; k++) {                                         /* visite complète : demandés, puis oubliés */
        if (p->extra[k] && (p->extra[k]->etat == NR_FINIE || p->extra[k]->etat == NR_ERREUR)) lacher(&p->extra[k]);
        if (!p->extra[k] && p->extras) {
            char *u = p->extras, *f = strchr(u, '\n');
            if (!f) { free(p->extras); p->extras = NULL; break; }
            *f = 0;
            p->extra[k] = req(u, p->url, "*/*", 2UL * 1024 * 1024);
            if (p->extra[k]) nav_net_demander(p->extra[k]);
            memmove(u, f + 1, strlen(f + 1) + 1);
        }
    }
    if (p->suite[0] && !p->page && nav_ticks() > p->suite_t) {        /* <meta http-equiv=refresh> */
        char u[NAV_URL * 2]; int n = p->redirs + 1;
        strcpy(u, p->suite); p->suite[0] = 0;
        nav_page_aller(p, u, NULL, p->url);
        p->redirs = n;
    }
    return ev;
}

/* --- Ligne d'état ------------------------------------------------------------------------- */

static void ajoute(char *o, size_t cap, const char *s) { size_t k = strlen(o); if (k + strlen(s) + 1 < cap) strcpy(o + k, s); }
static void nombre(char *o, size_t cap, unsigned long v) { char t[12]; int k = 11; t[11] = 0; do { t[--k] = (char)('0' + v % 10); v /= 10; } while (v); ajoute(o, cap, t + k); }

void nav_page_etape(const NavPage *p, char *o, size_t cap)
{
    int k, n = 0;
    o[0] = 0;
    if (p->page) {
        const NavReq *r = p->page;
        const char *t = "";
        switch (r->etape) {
        case NE_LIAISON: t = L("Connexion à ", "Connecting to "); break;
        case NE_CHIFFRE: t = L("Chiffrement avec ", "Securing with "); break;
        case NE_ENVOI:   t = L("Demande à ", "Asking "); break;
        case NE_ATTEND:  t = L("Attente de ", "Waiting for "); break;
        case NE_RECOIT:  t = L("Réception de ", "Receiving from "); break;
        default:         t = L("Recherche de ", "Looking up "); break;
        }
        ajoute(o, cap, t); ajoute(o, cap, r->a.hote);
        if (r->etape == NE_RECOIT) {
            ajoute(o, cap, ", "); nombre(o, cap, (unsigned long)r->recu_n / 1024);
            if (r->annonce > 0) { ajoute(o, cap, L(" sur ", " of ")); nombre(o, cap, (unsigned long)r->annonce / 1024); }
            ajoute(o, cap, L(" Ko", " KB"));
        }
        return;
    }
    if (p->etat == PG_STYLES) { ajoute(o, cap, L("Lecture des styles de la page", "Reading the page's styles")); return; }
    for (k = 0; k < NAV_REQ_IMG; k++) if (p->img[k]) n++;
    if (n) {
        long recues = 0, i;
        for (i = 0; i < p->doc.ni; i++) if (p->doc.img[i].etat >= IE_RECUE) recues++;
        ajoute(o, cap, "Images : "); nombre(o, cap, (unsigned long)recues);
        ajoute(o, cap, L(" sur ", " of ")); nombre(o, cap, (unsigned long)p->doc.ni);
        return;
    }
    if (p->extras) ajoute(o, cap, L("Fin de la visite", "Finishing the visit"));
}
