/* nav_mise.h - mise en page : où va chaque mot, chaque image, chaque bouton.
 *
 * L'idée de « pretext » (chenglou) : le texte est mesuré une seule fois, puis
 * la mise en page n'est plus que de l'arithmétique. Ici c'est encore plus
 * simple : les polices bitmap du Mac ont des largeurs entières, donc une table
 * de 256 largeurs par police suffit, et aucun appel au système n'est fait
 * pendant le calcul. Changer la largeur de la fenêtre refait toute la page en
 * quelques millisecondes ; rien n'est gardé d'une fois sur l'autre.
 *
 * Aucune dépendance au Mac. */
#ifndef NAV_MISE_H
#define NAV_MISE_H
#include "nav_doc.h"

/* Polices : 0 à 31 d'après le style et le titre, 32 : police système (boutons) */
#define NAV_POLICES 33
#define POL_SYSTEME 32
typedef struct { unsigned char l[256]; short asc, desc, inter; } NavPolice;
typedef struct { short taille; NavPolice p[NAV_POLICES]; } NavPolices;     /* rempli par nav_vue.c */
int nav_police(int style, int niv);                         /* numéro de police d'un morceau */
/* Pour mesurer : police k -> Monaco ou Geneva, corps, gras, italique */
void nav_police_details(int k, int taille, int *mono, int *corps, int *gras, int *ital);
long nav_largeur(const NavPolice *p, const unsigned char *t, long n);

enum { SG_TEXTE = 1, SG_IMAGE, SG_CHAMP, SG_PUCE, SG_NUMERO, SG_TRAIT, SG_CITATION, SG_FILET, SG_FOND };
typedef struct {
    long  y;                         /* haut, depuis le haut de la page */
    short x, l, h;
    short base;                      /* texte : de y à la ligne de base */
    unsigned char genre, police, style, reste;
    short lien;
    short extra;                     /* justification : pixels à répartir entre les blancs */
    long  a, n;                      /* texte : début, longueur ; image, champ : numéro ; puce : numéro ; fond : hauteur (h est trop court) */
    unsigned char coul, fond;        /* encre, et fond sous le segment (numéros de NavDoc.coul) */
} NavSeg;

typedef struct {
    NavSeg *s; long ns, cap;
    long haut;                       /* hauteur de la page */
    short larg;
    long *bande; long nb;            /* pour chaque tranche de 128 pixels : premier et dernier segment */
    int memoire;
} NavMise;

/* Met en page doc sur larg pixels ; hvue : hauteur visible (une image n'est pas plus haute) */
int  nav_mise(NavMise *m, const NavDoc *doc, const NavPolices *pol, int larg, int hvue);
void nav_mise_liberer(NavMise *m);
/* Segments qui peuvent toucher [y0, y1[ : de *a (compris) à *b (non compris) */
void nav_mise_entre(const NavMise *m, long y0, long y1, long *a, long *b);
/* Segment sous un point, ou -1 */
long nav_mise_sous(const NavMise *m, int x, long y);
/* Caractère le plus proche d'un point (décalage dans doc->t), pour la sélection ; -1 : page vide */
long nav_mise_car(const NavMise *m, const NavDoc *doc, const NavPolices *pol, int x, long y);
/* Abscisse, dans le segment, du caractère k (0 à n) */
int  nav_mise_x(const NavSeg *s, const NavDoc *doc, const NavPolices *pol, long k);
/* Hauteur où commence l'instruction op (ancres « #nom ») */
long nav_mise_op(const NavMise *m, const NavDoc *doc, long op);
/* Taille à l'écran d'une image, pour une colonne de larg pixels */
void nav_taille_image(const NavImg *im, int place, int larg, int hvue, int taille, int *w, int *h);

#endif
