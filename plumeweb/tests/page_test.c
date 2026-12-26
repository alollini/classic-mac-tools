/* page_test.c - le chargeur complet sous Linux : réseau, styles, images, onglet sur disque.
 * page_test adresse largeur hauteur polices.bin sortie.txt [hauteur à parcourir]
 * Affiche les étapes et les temps ; relit ensuite l'onglet écrit et compare. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "reseau.h"
#include "nav_page.h"
#include "cv_core.h"
extern int g_langue;
extern int hote_ouvertures;
void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void *cv_mem_calloc(size_t n, size_t m) { return calloc(n ? n : 1, m ? m : 1); }
void *cv_mem_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }
void cv_mem_free(void *p) { free(p); }
void nav_pix_rendre(NavPix *x) { (void)x; }
void app_page_change(NavPage *p, int n) { fprintf(stderr, "  change (%s) %.60s\n", n ? "nouvelle page" : "styles", p->url); }
/* Garde chaque réponse dans le dossier $TEMOIN, au format de tests/reseau_local.c */
void nav_temoin(const NavReq *r)
{
    const char *d = getenv("TEMOIN"); char n[300], u[NAV_URL * 2]; FILE *f;
    if (!d) return;
    strcpy(u, r->url); u[strcspn(u, "#")] = 0;
    snprintf(n, sizeof n, "%s/%08lx", d, nav_empreinte(u, strlen(u)) & 0xFFFFFFFFUL);
    f = fopen(n, "wb"); if (!f) return;
    fprintf(f, "%d\r%s\r%s\r%s\r%s\r", r->statut, r->type, r->jeu, r->lieu, r->nom); fwrite(r->recu, 1, r->recu_n, f); fclose(f);
}
static double t0; static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6 - t0; }
static int fio(void *f, void *p, long n) { return fwrite(p, 1, (size_t)n, f) == (size_t)n ? 0 : -1; }
static int fli(void *f, void *p, long n) { return fread(p, 1, (size_t)n, f) == (size_t)n ? 0 : -1; }

static void sortir(const NavPage *p, const char *nom)
{
    FILE *o = fopen(nom, "wb"); long i;
    fprintf(o, "%d %ld\n", p->mise.larg, p->mise.haut);
    for (i = 0; i < p->mise.ns; i++) {
        const NavSeg *s = &p->mise.s[i]; long q;
        fprintf(o, "%d %d %ld %d %d %d %d %d %d %d %d ", s->genre, s->x, s->y, s->l, s->h, s->base, s->police, s->style, s->lien, s->extra, s->reste);
        if (s->genre == SG_TEXTE) for (q = 0; q < s->n; q++) fprintf(o, "%02x", p->doc.t[s->a + q]);
        else if (s->genre == SG_IMAGE) fprintf(o, "%s%s", p->doc.img[s->a].etat == IE_RECUE ? "[ok] " : "", p->doc.pool + p->doc.img[s->a].src);
        else if (s->genre == SG_CHAMP) { const NavChamp *c = &p->doc.ch[s->a]; fprintf(o, "%d|%s", c->genre, c->genre == CH_LISTE ? p->doc.pool + c->options : c->indice > 0 ? p->doc.pool + c->indice : ""); }
        else fprintf(o, "%ld", s->a);
        fprintf(o, "\n");
    }
    fclose(o);
}

int main(int c, char **v)
{
    static NavPolices pol; static NavPage p, q;
    char e0[300] = "", e[300]; FILE *f; int larg = atoi(v[2]), hv = atoi(v[3]), b, fini = 0; long parcours = c > 6 ? atol(v[6]) : 0;
    struct timespec t; NavFlux x;
    (void)c;
    f = fopen(v[4], "rb"); if (!f || fread(&pol, sizeof pol, 1, f) != 1) return 2; fclose(f);
    clock_gettime(CLOCK_MONOTONIC, &t); t0 = t.tv_sec * 1e3 + t.tv_nsec / 1e6;
    if (reseau_ouvrir()) return 2;
    nav_page_init(&p);
    nav_page_aller(&p, v[1], getenv("POST") ? strdup(getenv("POST")) : NULL, NULL);
    while (ms() < 40000) {
        int ev = nav_page_pomper(&p, hv, &b);
        nav_page_etape(&p, e, sizeof e);
        if (strcmp(e, e0)) { if (strncmp(e, "Récep", 5) || strncmp(e0, "Récep", 5)) fprintf(stderr, "%6.0f ms  %s\n", ms(), e); strcpy(e0, e); }
        if (ev & (NP_CONTENU | NP_TAILLES)) { double a = ms(); nav_mise(&p.mise, &p.doc, &pol, larg, hv); if (ev & NP_CONTENU) fprintf(stderr, "%6.0f ms  *** %s : « %s » %ld instructions, %ld images, %ld px (mise %.2f ms)\n", ms(), ev & NP_NOUVELLE ? "page affichée" : "styles appliqués", p.titre, p.doc.nop, p.doc.ni, p.mise.haut, ms() - a); }
        if (ev & NP_ERREUR) { fprintf(stderr, "%6.0f ms  ERREUR : %s (%s)\n", ms(), p.erreur, p.vers); break; }
        if (ev & NP_FICHIER) { fprintf(stderr, "%6.0f ms  FICHIER : %s, %s, %zu octets\n", ms(), p.nom_fichier, p.type_fichier, p.fichier_n); break; }
        if (!nav_page_occupee(&p) && p.etat == PG_PRETE) {
            if (++fini > 3) { if (p.defil < parcours && p.defil < p.mise.haut) { p.defil += hv; fini = 0; } else break; }
        } else fini = 0;
        if (!b) usleep(1000);
    }
    { long k, ok = 0, ko = 0; for (k = 0; k < p.doc.ni; k++) { ok += p.doc.img[k].etat == IE_RECUE; ko += p.doc.img[k].etat == IE_ECHEC; }
      fprintf(stderr, "%6.0f ms  fini : %s ; %ld images reçues, %ld en échec, %zu Ko ; %d liaisons ouvertes ; Tx %lu Rx %lu ; %d cookies\n", ms(), p.url, ok, ko, p.octets / 1024, hote_ouvertures, nav_tx, nav_rx, nav_cookies_nombre()); }
    sortir(&p, v[5]);
    if (p.doc.nop) {        /* onglet : écrit, relu, identique ? */
        char n1[] = "/tmp/onglet1", n2[] = "/tmp/onglet2", cmd[80];
        f = fopen(n1, "wb"); x.io = fio; x.ctx = f; if (nav_onglet_ecrire(&p, &x)) return 4; fclose(f);
        f = fopen(n1, "rb"); x.io = fli; x.ctx = f; nav_page_init(&q); b = nav_onglet_lire(&q, &x); fclose(f);
        if (b) { fprintf(stderr, "onglet illisible : %d\n", b); return 5; }
        nav_mise(&q.mise, &q.doc, &pol, larg, hv);
        f = fopen(n2, "wb"); x.io = fio; x.ctx = f; nav_onglet_ecrire(&q, &x); fclose(f);
        sprintf(cmd, "cmp %s %s", n1, n2);
        fprintf(stderr, "onglet : relecture %s, mise en page %s\n", system(cmd) ? "DIFFERENTE" : "identique", q.mise.ns == p.mise.ns && q.mise.haut == p.mise.haut ? "identique" : "DIFFERENTE");
        nav_page_vider(&q);
    }
    nav_page_vider(&p); nav_net_fermer(); nav_cookies_oublier();
    return 0;
}
