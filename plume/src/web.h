/* web.h - onglet Web de Plume : Wikipédia, RocketLaunch.Live, Spaceflight Now
 * et pages ordinaires, lues en texte comme le ferait Lynx (voir web.c).
 * Les images de la page affichée vont dans l'onglet Images (img_page). */
#ifndef WEB_H
#define WEB_H
#include <MacWindows.h>
#include <Controls.h>
#include "web_doc.h"

typedef struct {
    void   (*etat)(const char *u8);                      /* ligne d'état de la fenêtre */
    size_t (*texte)(char *u8, size_t cap);               /* champ d'adresse, UTF-8 */
    void   (*adresse)(const char *u8);                   /* écrit le champ d'adresse */
    void   (*afficher)(const WebDoc *v, short defil);    /* page à montrer ; defil : pixels sous le haut */
    short  (*defil)(void);                               /* défilement actuel de la page */
    void   (*images)(void);                              /* montrer l'onglet Images */
} WebRappels;

/* Ligne du haut : liste des sources | champ d'adresse | Retour, Aller */
#define WEB_LARG_GAUCHE 178
#define WEB_LARG_DROITE 156

void    web_creer(WindowPtr fen, ControlHandle panneau, const WebRappels *r);
void    web_placer(const Rect *c);              /* c : intérieur de l'onglet */
void    web_langue(void);
void    web_accueil(void);                      /* page d'accueil, si aucune page n'est montrée */
void    web_remontrer(void);                    /* page refaite (taille du texte changée) */
void    web_aller(void);                        /* Aller, Retour dans le champ, Cmd-Entrée */
void    web_retour(void);                       /* page précédente (Retour, Cmd-flèche gauche, Cmd-[) */
void    web_ouvrir(const char *cible);          /* https://..., « wiki:Titre », « page:2 »... */
Boolean web_clic(long off);                     /* clic sur le caractère off : vrai si un lien a été suivi */
Boolean web_lien_sous(long off);                /* un lien sous le caractère off (curseur main) */
Boolean web_lien_adresse(long off, char *u8, size_t cap);   /* son adresse entière, à copier ; faux : aucune (« page suivante ») */
Boolean web_controle(ControlHandle c, Point pt);/* vrai si c est à l'onglet (suivi fait ici) */
void    web_annuler(void);                      /* Cmd-point */
void    web_tache(void);                        /* à chaque tour de boucle */
Boolean web_occupe(void);                       /* une page est en cours de chargement */
Boolean web_actif(void);                        /* le réseau avance : ne pas céder le processeur */
void    web_fin(void);

#endif
