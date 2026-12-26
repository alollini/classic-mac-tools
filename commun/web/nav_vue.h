/* nav_vue.h - la page à l'écran : dessin, défilement, formulaires, sélection, images */
#ifndef NAV_VUE_H
#define NAV_VUE_H
#include <MacWindows.h>
#include <Controls.h>
#include <Events.h>
#include "nav_page.h"

extern Boolean g_appearance;             /* Appearance Manager présent (Mac OS 8 et 9) */

/* Ce que la vue demande à l'application */
void app_suivre(const char *url, char *corps, Boolean nouvel_onglet);  /* lien ou formulaire ; corps : POST (malloc) ou NULL */
void app_autre_lien(const char *ref);                                  /* mailto:, javascript:... */
void app_deposer(long image, const EventRecord *ev, const Rect *r);    /* image tirée par la souris */
void app_contexte(long image, const char *lien, Point ou);             /* Ctrl-clic : image (-1 : aucune), lien ("" : aucun) */
void app_etat(const char *u8);                                         /* mot dans la ligne d'état */

void vue_creer(WindowPtr f, NavPage *p, short taille);
void vue_placer(const Rect *r);          /* r : page et ascenseur ; refait la mise en page si la largeur change */
void vue_taille(short t);                /* 9, 10, 12, 14 */
void vue_page(void);                     /* nouvelle page (ou styles) : mise en page, tout redessiner */
void vue_refaire(void);                  /* tailles d'images connues : mise en page sans perdre sa place */
void vue_image(long i);                  /* une image est arrivée à sa place prévue */
void vue_quitter_page(void);             /* avant de vider ou d'enregistrer la page : champs rendus, contrôles ôtés */
void vue_dessiner(RgnHandle zone);       /* mise à jour de la fenêtre (zone : à redessiner, ou NULL) */
void vue_activer(Boolean oui);
void vue_defiler(long y);
void vue_ancre(const char *nom);         /* va à « #nom » */
Boolean vue_clic(Point pt, const EventRecord *ev);      /* vrai si le clic était pour la page */
Boolean vue_controle(ControlHandle c, Point pt, const EventRecord *ev);
Boolean vue_touche(char c, const EventRecord *ev);      /* touche pour la page (défilement, champ actif) */
void vue_repos(void);                    /* curseur clignotant, une image à décoder */
Boolean vue_travail(void);               /* il reste des images à décoder à l'écran */
void vue_curseur(Point pt);              /* flèche, main, barre ; adresse du lien survolé */
Boolean vue_champ_actif(void);
void vue_champ_quitter(void);            /* le champ actif rend son texte */
short vue_hauteur(void);

/* Édition : champ actif, sinon sélection de la page */
Boolean vue_peut(char quoi);             /* 'z' annuler, 'x' couper, 'c' copier, 'v' coller, 'a' tout */
void vue_edition(char quoi);

/* Texte d'un champ de saisie : un cran d'annulation (TextEdit n'en a pas) */
typedef struct { Handle t; short a, b; Boolean frappe; } Annul;
void annul_noter(Annul *n, TEHandle te, Boolean frappe);
Boolean annul_faire(Annul *n, TEHandle te);
void annul_oublier(Annul *n);
void te_coller_ligne(TEHandle te, Boolean adresse);       /* colle sur une seule ligne ; adresse : sans aucun blanc autour */
#endif
