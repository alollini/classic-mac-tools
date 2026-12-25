/* nav_css.h - feuilles de style : la disposition, et rien d'autre.
 *
 * On lit tout le CSS d'une page, mais on ne garde que ce qui dit où vont les
 * choses : caché ou non, à gauche, à droite, centré, justifié, largeur des
 * images, menus en ligne, gras et italique. Couleurs, fonds, ombres, polices
 * et animations sont ignorés dès la lecture : 200 à 500 Ko de CSS deviennent
 * quelques dizaines de Ko de règles.
 *
 * Le calcul se fait toujours pour un écran de bureau de NAV_MEDIA pixels :
 * une page donne donc toujours la même disposition, et la fenêtre peut
 * changer de largeur sans relire les styles. */
#ifndef NAV_CSS_H
#define NAV_CSS_H
#include <stddef.h>

#define NAV_MEDIA 1200           /* largeur d'écran annoncée aux @media (menus de bureau, pas de téléphone) */

/* Propriétés gardées */
enum { P_AFF = 0,   /* display */      P_FLOT,   /* float */        P_ALIGN,  /* text-align */
       P_POS,       /* position */     P_VIS,    /* visibility */   P_LARG,   /* width */
       P_MAXL,      /* max-width */    P_HAUT,   /* height */       P_DIR,    /* flex-direction */
       P_GRAS,      /* font-weight */  P_ITAL,   /* font-style */   P_BLANC,  /* white-space */
       P_PUCE,      /* list-style */   P_NET,    /* clear */        P_COUPE,  /* clip, clip-path : texte pour lecteurs d'écran */
       P_NB };
/* Valeurs de P_AFF */
enum { AFF_RIEN = 1, AFF_LIGNE, AFF_BLOC, AFF_LIGNE_BLOC, AFF_FLEX, AFF_FLEX_LIGNE, AFF_GRILLE, AFF_TABLE,
       AFF_RANG, AFF_CASE, AFF_LISTE, AFF_CONTENU };
enum { FLOT_NON = 1, FLOT_G, FLOT_D };
enum { AL_G = 1, AL_C, AL_D, AL_J };
enum { POS_STATIQUE = 1, POS_RELATIVE, POS_ABSOLUE, POS_FIXE, POS_COLLANTE };

/* v[] : valeur (enum ci-dessus), ou pour les longueurs : > 0 pixels, < 0 pour cent ; 0 = rien de dit */
typedef struct { short v[P_NB]; } NavStyle;

typedef struct NavCss NavCss;            /* règles d'une page */
NavCss *nav_css_creer(void);
void    nav_css_liberer(NavCss *c);
/* Ajoute une feuille. Renvoie le nombre de règles gardées, -1 si la mémoire manque.
 * importe : reçoit les adresses des @import (ou NULL). */
typedef void (*NavImporte)(void *ctx, const char *url);
int     nav_css_lire(NavCss *c, const char *s, size_t n, NavImporte importe, void *ctx);
int     nav_css_nombre(const NavCss *c);
/* Les règles gardées, en CSS : relues, elles donnent la même page */
const char *nav_css_reduit(const NavCss *c, size_t *n);

/* Un élément de la page et ses parents : p[0] = <html>, p[sommet] = l'élément */
#define NAV_CLASSES 24
typedef struct {
    unsigned long tag, id;               /* empreintes (nav_empreinte), 0 : aucun */
    unsigned long cls[NAV_CLASSES]; short ncls;
    const char *att, *att_fin;           /* attributs bruts : sélecteurs [type=...] */
    short rang;                          /* 1 : premier enfant de son parent */
} NavNoeud;
/* Style de p[sommet] d'après les règles, puis style="" (st, n) */
void nav_css_style(const NavCss *c, const NavNoeud *p, int sommet, const char *st, size_t n, NavStyle *out);

int  nav_css_utile(const char *prop, int n);         /* propriété gardée ? */
int  nav_css_media(const char *q, size_t n);         /* « screen and (min-width: 600px) » : 1 si c'est nous */

#endif
