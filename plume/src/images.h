/* images.h - onglet Images : recherche sur Wikimedia Commons, vignettes en
 * pages de 4 x 3, téléchargement de l'original vers le bureau (voir images.c). */
#ifndef IMAGES_H
#define IMAGES_H
#include <MacWindows.h>
#include <Controls.h>
#include <Events.h>

typedef struct {
    void   (*etat)(const char *u8);                    /* ligne d'état de la fenêtre */
    void   (*alerte)(const char *l1_u8, const char *l2_u8);
    size_t (*texte)(char *u8, size_t cap);             /* texte du champ de recherche, UTF-8 */
    void   (*taille)(short t);                         /* 1.0d22 : taille choisie (à garder dans les réglages) */
} ImgRappels;

/* 1.0d22 : taille des images de Commons téléchargées : IMG_MAX (l'original),
 * IMG_GRANDE (3840 px au plus sur le grand côté), IMG_MOYENNE (1920). Une
 * version réduite est demandée à Commons à une de ses largeurs standard. */
enum { IMG_MAX = 1, IMG_GRANDE = 2, IMG_MOYENNE = 3 };
void    img_taille(short t);                     /* au lancement, d'après les réglages */

/* Boutons, grille et note, incrustés dans le panneau de l'onglet. */
void    img_creer(WindowPtr fen, ControlHandle panneau, const ImgRappels *r);
/* c : intérieur de l'onglet (le champ de recherche occupe le haut à gauche,
 * jusqu'à c->right - IMG_LARG_CHERCHER - 8). */
#define IMG_LARG_CHERCHER 100
#define IMG_LARG_TAILLE   150                    /* 1.0d22 : « Taille : Moyenne 1920 », à gauche de Télécharger */
void    img_placer(const Rect *c);
void    img_langue(void);                       /* titres des boutons */
void    img_lancer(void);                       /* Chercher (bouton, Retour, Cmd-Entrée) */
Boolean img_clic_grille(Point pt, const EventRecord *ev);   /* vrai si le clic est pour la grille */
Boolean img_bouton(ControlHandle c);            /* vrai si c est un bouton de l'onglet (déjà suivi) */
void    img_annuler(void);                      /* Cmd-point */
void    img_tache(void);                        /* à chaque tour de boucle */
Boolean img_occupe(void);                       /* une demande est en cours ou prévue */
Boolean img_actif(void);                        /* le réseau avance : ne pas céder le processeur */
void    img_fin(void);
/* Onglet Web : images de la page affichée. wiki : grand[] = titres « File:… »
 * (demandés à Commons) ; sinon grand[] = adresses des images, petit[] = leurs
 * vignettes (ou NULL). Remplace la grille, sauf pendant un téléchargement
 * (elle suit après). n = 0 : rien ne change. */
/* 1.0d19 : drapeaux. IMG_FILTRE : seules les images assez grandes sont
 * gardées (petit côté > 123 pixels et grand côté > 219) ; IMG_TOUT : toutes
 * les images de la liste sont demandées, pas seulement celles de la page
 * montrée (visite complète d'espacelollini.com). larg : voir WebImage (ou NULL). */
enum { IMG_WIKI = 1, IMG_FILTRE = 2, IMG_TOUT = 4 };
void    img_page(const char *nom_u8, int drapeaux, const char *const *grand, const char *const *petit,
                 const long *larg, int n);
/* L'onglet Images est montré (oui) ou caché : la ligne d'état lui revient */
void    img_visible(Boolean oui);

#endif
