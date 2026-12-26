/* nav_onglet.c - un onglet sur le disque.
 *
 * Un seul fichier, qu'un humain peut ouvrir : la première ligne est l'adresse,
 * la deuxième le titre, puis viennent la page réduite (du HTML), les règles de
 * disposition (du CSS), les champs remplis, et les images telles que reçues.
 * Relu, il redonne exactement la même page, sans réseau.
 *
 *   https://www.esa.int/ CR
 *   Homepage CR
 *   Plume Browser 1 CR
 *   puis des blocs : 4 lettres, longueur (4 octets), contenu
 *     'DEFI' (défilement) 'HTML' 'CSS ' 'CHAM' (champs) 'IMAG' (numéro, taille, fichier) 'FIN.' */
#include <string.h>
#include <stdlib.h>
#include "nav_page.h"
#include "cv_core.h"

static int ecr(const NavFlux *f, const void *p, long n) { return n ? f->io(f->ctx, (void *)p, n) : 0; }
static void m32(unsigned char *o, unsigned long v) { o[0] = (unsigned char)(v >> 24); o[1] = (unsigned char)(v >> 16); o[2] = (unsigned char)(v >> 8); o[3] = (unsigned char)v; }
static unsigned long l32(const unsigned char *o) { return (unsigned long)o[0] << 24 | (unsigned long)o[1] << 16 | (unsigned long)o[2] << 8 | o[3]; }
static int bloc(const NavFlux *f, const char *nom, const void *p, unsigned long n)
{
    unsigned char t[8];
    memcpy(t, nom, 4); m32(t + 4, n);
    return ecr(f, t, 8) || ecr(f, p, (long)n);
}

int nav_onglet_ecrire(const NavPage *p, const NavFlux *f)
{
    unsigned char t[24];
    size_t n;
    long k;
    const char *css = nav_css_reduit(p->css, &n);
    if (ecr(f, p->url, (long)strlen(p->url)) || ecr(f, "\r", 1) || ecr(f, p->titre, (long)strlen(p->titre)) || ecr(f, "\rPlume Browser 1\r", 17)) return -1;
    m32(t, (unsigned long)p->defil);
    if (bloc(f, "DEFI", t, 4)) return -1;               /* en tête : se corrige sans tout réécrire (nav_onglet_defil) */
    if (p->html_n && bloc(f, "HTML", p->html, p->html_n)) return -1;
    if (n && bloc(f, "CSS ", css, n)) return -1;
    for (k = 0; k < p->doc.nc; k++) {                   /* champs changés par l'utilisateur */
        const NavChamp *c = &p->doc.ch[k];
        const char *v = c->valeur > 0 ? p->doc.pool + c->valeur : "";
        if (c->genre == CH_SECRET || (c->valeur == c->valeur0 && c->coche == c->coche0 && c->choix == c->choix0)) continue;   /* un mot de passe ne va jamais sur le disque */
        memcpy(t, "CHAM", 4); m32(t + 4, 8 + strlen(v)); m32(t + 8, (unsigned long)k); m32(t + 12, (unsigned long)c->coche << 16 | (unsigned short)c->choix);
        if (ecr(f, t, 16) || ecr(f, v, (long)strlen(v))) return -1;
    }
    for (k = 0; k < p->doc.ni; k++) if (p->pix) {
        const NavImg *im = &p->doc.img[k];
        if (!p->pix[k].b) {                             /* image écartée (icône, échec) : le noter, la mise en page en dépend */
            if (im->etat != IE_INUTILE && im->etat != IE_ECHEC) continue;
            memcpy(t, "IMAG", 4); m32(t + 4, 12); m32(t + 8, (unsigned long)k); m32(t + 12, im->etat); m32(t + 16, 0);
            if (ecr(f, t, 20)) return -1;
            continue;
        }
        memcpy(t, "IMAG", 4); m32(t + 4, 12 + p->pix[k].n); m32(t + 8, (unsigned long)k);
        m32(t + 12, (unsigned long)(unsigned short)im->nw << 16 | (unsigned short)im->nh); m32(t + 16, (unsigned long)p->pix[k].type);
        if (ecr(f, t, 20) || ecr(f, p->pix[k].b, (long)p->pix[k].n)) return -1;
    }
    return bloc(f, "FIN.", "", 0);
}

long nav_onglet_defil(const NavPage *p, unsigned char o[4]) { m32(o, (unsigned long)p->defil); return (long)(strlen(p->url) + strlen(p->titre)) + 1 + 17 + 8; }

/* Une ligne finie par CR ; -1 si elle est trop longue ou absente */
static int ligne(const NavFlux *f, char *o, size_t cap)
{
    size_t k = 0;
    char c;
    for (;;) {
        if (f->io(f->ctx, &c, 1)) return -1;
        if (c == '\r') break;
        if (k + 1 >= cap) return -1;
        o[k++] = c;
    }
    o[k] = 0;
    return 0;
}

int nav_onglet_entete(const NavFlux *f, char *url, size_t cu, char *titre, size_t ct)
{
    char v[32];
    NavAdresse a;
    if (ligne(f, url, cu) || ligne(f, titre, ct) || ligne(f, v, sizeof v) || strcmp(v, "Plume Browser 1")) return -1;
    return url[0] && nav_adresse(url, &a) ? -1 : 0;
}

/* Le fichier peut être abîmé ou étranger : chaque longueur est vérifiée, rien n'est cru */
int nav_onglet_lire(NavPage *p, const NavFlux *f)
{
    NavPage q;
    unsigned char t[20];
    nav_page_init(&q);
    if (nav_onglet_entete(f, q.url, sizeof q.url, q.titre, sizeof q.titre)) return -1;
    for (;;) {
        unsigned long n;
        if (f->io(f->ctx, t, 8)) break;                 /* fichier coupé : ce qui est lu est gardé */
        n = l32(t + 4);
        if (!memcmp(t, "FIN.", 4)) break;
        if (n > 32UL * 1024 * 1024) break;
        if (!memcmp(t, "HTML", 4) && !q.html) {
            q.html = (char *)cv_mem_malloc(n + 1);
            if (!q.html || f->io(f->ctx, q.html, (long)n)) goto echec;
            q.html[n] = 0; q.html_n = n;
        } else if (!memcmp(t, "CSS ", 4) && !q.css) {
            char *s = (char *)cv_mem_malloc(n + 1);
            if (!s || f->io(f->ctx, s, (long)n)) { cv_mem_free(s); goto echec; }
            s[n] = 0;
            q.css = nav_css_creer();
            if (q.css) nav_css_lire(q.css, s, n, NULL, NULL);
            cv_mem_free(s);
        } else {
            if (q.html && !q.doc.np) {                   /* page et styles lus : le document, avant ses champs et images */
                if (nav_doc_lire(&q.doc, q.html, q.html_n, q.css)) goto echec;
                if (q.doc.ni) {
                    q.pix = (NavPix *)cv_mem_malloc((size_t)q.doc.ni * sizeof *q.pix);
                    if (!q.pix) goto echec;
                    memset(q.pix, 0, (size_t)q.doc.ni * sizeof *q.pix);
                }
            }
            if (!memcmp(t, "DEFI", 4) && n == 4) { if (f->io(f->ctx, t, 4)) break; q.defil = (long)(l32(t) & 0x7FFFFFFF); }
            else if (!memcmp(t, "CHAM", 4) && n >= 8 && n < 70000) {
                unsigned long k, v;
                char *s;
                if (f->io(f->ctx, t, 8)) break;
                k = l32(t); v = l32(t + 4);
                s = (char *)malloc(n - 8 + 1);
                if (!s) goto echec;
                if (n > 8 && f->io(f->ctx, s, (long)(n - 8))) { free(s); break; }
                s[n - 8] = 0;
                if (k < (unsigned long)q.doc.nc) {
                    NavChamp *c = &q.doc.ch[k];
                    c->coche = (unsigned char)((v >> 16) & 1);
                    if ((short)(v & 0xFFFF) >= 0 && (short)(v & 0xFFFF) < c->nopt) c->choix = (short)(v & 0xFFFF);
                    if (c->genre == CH_TEXTE || c->genre == CH_ZONE) { long a = nav_pool(&q.doc, s, strlen(s)); q.doc.ch[k].valeur = a; }
                }
                free(s);
            } else if (!memcmp(t, "IMAG", 4) && n >= 12) {
                unsigned long k, wh, ty;
                unsigned char *b;
                if (f->io(f->ctx, t, 12)) break;
                k = l32(t); wh = l32(t + 4); ty = l32(t + 8);
                if (n == 12) { if (k < (unsigned long)q.doc.ni && (wh == IE_INUTILE || wh == IE_ECHEC)) q.doc.img[k].etat = (unsigned char)wh; continue; }
                b = (unsigned char *)cv_mem_malloc(n - 12);
                if (b && f->io(f->ctx, b, (long)(n - 12))) { cv_mem_free(b); break; }
                if (!b) goto echec;
                if (k < (unsigned long)q.doc.ni && !q.pix[k].b && (short)(wh >> 16) > 0 && (short)(wh & 0xFFFF) > 0 && ty >= CV_WEBP && ty <= CV_GIF) {
                    q.pix[k].b = b; q.pix[k].n = n - 12; q.pix[k].type = (short)ty; q.octets += n - 12;
                    q.doc.img[k].nw = (short)(wh >> 16); q.doc.img[k].nh = (short)(wh & 0xFFFF); q.doc.img[k].etat = IE_RECUE;
                } else cv_mem_free(b);
            } else {                                     /* bloc inconnu : sauté */
                char v[512];
                while (n) { unsigned long k = n > sizeof v ? sizeof v : n; if (f->io(f->ctx, v, (long)k)) goto fini; n -= k; }
            }
        }
    }
fini:
    if (q.html && !q.doc.np) {
        if (nav_doc_lire(&q.doc, q.html, q.html_n, q.css)) goto echec;
        if (q.doc.ni) { q.pix = (NavPix *)cv_mem_malloc((size_t)q.doc.ni * sizeof *q.pix); if (!q.pix) goto echec; memset(q.pix, 0, (size_t)q.doc.ni * sizeof *q.pix); }
    }
    q.etat = q.html ? PG_PRETE : PG_VIDE;
    q.montree = 1;
    nav_page_vider(p);
    *p = q;
    return 0;
echec:
    nav_page_vider(&q);
    return -2;
}
