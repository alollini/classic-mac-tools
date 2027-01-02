/* nav_ff.h - les onglets du Firefox de l'ordinateur hôte.
 *
 * Une extension de Firefox (commun/hote_page) donne ses onglets, et leurs pages telles
 * qu'il les voit : scripts passés, connecté à vos comptes, publicités ôtées par lui. Elle
 * répond en HTTP, sur l'ordinateur hôte seulement ; un Mac émulé l'atteint par 10.0.2.2, son
 * hôte vu de l'intérieur. Rien de neuf à apprendre au réseau : mêmes demandes, même gzip,
 * mêmes images que pour un site.
 *
 * Le Mac demande la liste toutes les 1,5 s ; si rien n'a changé la réponse tient en une
 * ligne. Pas de Firefox, ou un vrai Mac : une demande de temps en temps, puis plus rien. */
#ifndef NAV_FF_H
#define NAV_FF_H
#include "nav_net.h"

/* id 0 : un groupe d'onglets, groupe est son numéro et titre son nom ; les siens le suivent */
typedef struct { long id, version, groupe; int actif; const char *url, *titre; } FfOnglet;     /* textes : valables jusqu'à la liste suivante */
extern FfOnglet *ff_liste;               /* autant que Firefox en a */
extern long ff_n; extern int ff_la;      /* nombre de lignes ; Firefox répond-il ? */
extern char ff_hote[64];                 /* réglage : « 10.0.2.2:7070 » ; "" : ne pas chercher */

enum { FF_LISTE = 1,                     /* la liste a changé (onglets, titres, ou page montrée) */
       FF_PARTI = 2,                     /* Firefox ne répond plus */
       FF_ABSENT = 4 };                  /* dans un émulateur, deux demandes sans réponse : dit une fois (b9) */
/* Un pas ; montre : l'onglet que l'on regarde (0 aucun) ; devant : l'application est au premier plan */
int  ff_pomper(long montre, int devant);
void ff_vite(void);                      /* redemander la liste tout de suite */
void ff_fermer(void);

/* « http://10.0.2.2:7070/image/12/https%3A%2F%2F... » ; 0, ou -1 : trop long */
int  ff_adresse(char *o, size_t cap, const char *op, long id, const char *reste);
/* Une action dont on n'attend pas de page : fermer, nouveau */
void ff_poster(const char *op, long id, const char *corps);
int  ff_fichier(const char *url);        /* .sit, .pdf, .dmg... : à recevoir par le Mac, pas par Firefox */
#endif
