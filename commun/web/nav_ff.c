/* nav_ff.c - voir nav_ff.h */
#include <string.h>
#include <stdlib.h>
#include "nav_ff.h"
#include "cv_core.h"
#include "../reseau.h"
#include "../../plume/src/journal.h"

unsigned long nav_ticks(void);
FfOnglet *ff_liste;
long ff_n;
int ff_la;
char ff_hote[64] = "10.0.2.2:7070";

static NavReq gR, gP[4];                                          /* la liste ; les actions */
static char *gTexte;                                              /* la dernière liste, découpée sur place */
static unsigned long gQuand, gEmpreinte;
static int gEchecs, gInutile;                                     /* gInutile : ce Mac n'est pas dans un émulateur */

static void nombre(char *o, size_t cap, unsigned long v) { char t[24]; int k = 23; t[23] = 0; do { t[--k] = (char)('0' + v % 10); v /= 10; } while (v); if (strlen(o) + strlen(t + k) < cap) strcat(o, t + k); }

int ff_adresse(char *o, size_t cap, const char *op, long id, const char *reste)
{
    strcpy(o, "http://"); strcat(o, ff_hote); strcat(o, "/"); strcat(o, op);
    if (id) { strcat(o, "/"); nombre(o, cap, (unsigned long)id); }
    if (reste) { strcat(o, "/"); nav_url_ajout(o, cap, reste); }
    return strlen(o) + 5 < cap ? 0 : -1;
}

void ff_vite(void) { gQuand = 0; }

void ff_poster(const char *op, long id, const char *corps)
{
    int k;
    for (k = 0; k < 4 && gP[k].etat != NR_LIBRE; k++) ;
    if (k == 4 || ff_adresse(gP[k].url, sizeof gP[k].url, op, id, NULL)) return;
    if (!(gP[k].corps = (char *)malloc(strlen(corps) + 1))) return;
    strcpy(gP[k].corps, corps); gP[k].corps_n = strlen(corps);
    gP[k].accepte = "text/plain"; gP[k].max = 4000; gP[k].direct = gP[k].muet = 1;
    nav_net_demander(&gP[k]);
}

static char *champ(char **p, char fin)
{
    char *d = *p, *f = strchr(d, fin);
    if (f) { *f = 0; *p = f + 1; } else *p = d + strlen(d);
    return d;
}

/* « Plume 2 \t empreinte », puis « numéro \t actif \t version \t groupe \t adresse \t titre » par onglet,
 * « 0 \t groupe \t nom » par groupe. « Plume 1 » (extension 0.1) : sans les groupes */
static int lire_liste(void)
{
    char *p = gR.recu, *l;
    long n = 1;
    int neuve;
    FfOnglet *q;
    if (!p || (strncmp(p, "Plume 2\t", 8) && strncmp(p, "Plume 1\t", 8))) return 0;
    neuve = p[6] == '2';
    for (l = p; *l; l++) n += *l == '\n';
    if (!(q = (FfOnglet *)cv_mem_malloc((size_t)n * sizeof *q))) return 0;
    cv_mem_free(ff_liste); ff_liste = q;
    cv_mem_free(gTexte); gTexte = gR.recu; gR.recu = NULL;
    l = champ(&p, '\n');
    gEmpreinte = strtoul(l + 8, NULL, 10);
    for (ff_n = 0; *p && ff_n < n; ) {
        FfOnglet *o = &ff_liste[ff_n];
        memset(o, 0, sizeof *o);
        l = champ(&p, '\n');
        o->id = atol(champ(&l, '\t'));
        if (!o->id && neuve) { o->groupe = atol(champ(&l, '\t')); o->url = ""; o->titre = l; if (o->groupe > 0) ff_n++; continue; }
        o->actif = atoi(champ(&l, '\t')); o->version = atol(champ(&l, '\t'));
        if (neuve) o->groupe = atol(champ(&l, '\t'));
        o->url = champ(&l, '\t'); o->titre = l;
        if (o->id > 0 && (!strncmp(o->url, "http", 4) || (!o->url[0] && o->titre[0]))) ff_n++;      /* sans adresse : endormi dans une vue scindée */
    }
    return 1;
}

int ff_pomper(long montre, int devant)
{
    unsigned long t = nav_ticks();
    int k, ev = 0;
    for (k = 0; k < 4; k++) if (gP[k].etat == NR_FINIE || gP[k].etat == NR_ERREUR) { nav_net_oublier(&gP[k]); ff_vite(); }
    switch (gR.etat) {
    case NR_LIBRE:
        if (gInutile || !ff_hote[0] || t < gQuand) return 0;
        if (ff_adresse(gR.url, sizeof gR.url - 40, "onglets", 0, NULL)) return 0;
        strcat(gR.url, "?g=2&v="); nombre(gR.url, sizeof gR.url, gEmpreinte);
        strcat(gR.url, "&t="); nombre(gR.url, sizeof gR.url, (unsigned long)montre);
        gR.accepte = "text/plain"; gR.max = 4000000; gR.direct = gR.muet = 1;
        nav_net_demander(&gR);
        return 0;
    case NR_FINIE:
        if ((gR.statut == 200 && lire_liste()) || gR.statut == 204) {
            if (!ff_la) { journal_n("Firefox répond, onglets et groupes :", ff_n); ff_la = 1; ev = FF_LISTE; }
            if (gR.statut == 200) ev = FF_LISTE;
            gEchecs = 0; gQuand = t + (devant ? 90 : 600);
            nav_net_oublier(&gR);
            return ev;
        }
        /* fallthrough : quelqu'un d'autre écoute sur ce port, ou une extension d'un autre âge */
    case NR_ERREUR:
        if (!gEchecs && !reseau_emule()) gInutile = 1;            /* demandé après un essai : TCP/IP est alors chargé, et sait son adresse */
        gQuand = t + (++gEchecs < 5 ? 300UL : 1200UL);
        nav_net_oublier(&gR);
        if (ff_la) { ff_la = 0; journal("Firefox ne répond plus."); return FF_PARTI; }
        return !gInutile && gEchecs == 2 ? FF_ABSENT : 0;         /* deux : une extension qui se réveille n'est pas absente */
    }
    return 0;
}

void ff_fermer(void)
{
    int k;
    nav_net_oublier(&gR);
    for (k = 0; k < 4; k++) nav_net_oublier(&gP[k]);
    cv_mem_free(gTexte); gTexte = NULL; cv_mem_free(ff_liste); ff_liste = NULL; ff_n = 0; ff_la = 0;
}

int ff_fichier(const char *u)
{
    static const char E[] = " sit hqx bin sea cpt img image dsk toast iso smi dmg zip gz tgz tar bz2 xz 7z rar pdf ps eps doc rtf xls mp3 wav aif aiff mov avi mp4 pkg ";
    char t[12];
    const char *f = u + strcspn(u, "?#"), *p = f;
    size_t n, k;
    while (p > u && p[-1] != '.' && p[-1] != '/') p--;
    n = (size_t)(f - p);
    if (p == u || p[-1] != '.' || !n || n > 5 || !strchr(u + 8, '/') || p < strchr(u + 8, '/')) return 0;
    t[0] = ' ';
    for (k = 0; k < n; k++) t[k + 1] = (char)(p[k] | 32);
    t[n + 1] = ' '; t[n + 2] = 0;
    return strstr(E, t) != NULL;
}
