/* UX fixer - commun à l'INIT (résident) et au tableau de bord.
 * Une seule fiche partagée : l'INIT la publie par Gestalt ('UXfx'), le
 * tableau de bord la lit et la modifie en direct (pas besoin de redémarrer). */
#ifndef UX_FIXER_H
#define UX_FIXER_H

#include "interfaces.h"

#define UX_SIGNATURE   'UXfx'   /* créateur du fichier et sélecteur Gestalt */
#define UX_VERSION     1        /* format de la fiche et des préférences */
#define UX_ID          (-4064)  /* ressources du tableau de bord (cdev, DITL, STR#...) */
#define UX_ID_INIT     (-4048)

/* Gestalt 'UXfx' : adresse de la fiche si l'INIT est chargé ; sinon un de ces
 * petits nombres (une adresse n'est jamais si petite). */
enum {
    UX_SAUTE   = 1,   /* touche Contrôle tenue au démarrage */
    UX_MEMOIRE = 3,   /* code ou données hors du tas système : pas installé */
    UX_CODES   = 255
};

/* STR# UX_ID : textes en MacRoman (accents), lus par l'INIT et le tableau de bord */
enum {
    S_FICHIER = 1,    /* nom du fichier de préférences */
    S_EXCLUES,        /* liste par défaut des applications exclues */
    S_CHARGE,         /* « Chargé. Déplacements pleins : » */
    S_CONTOURS,       /* « , contours : » */
    S_POINT,          /* « . » */
    S_CLASSIC,        /* « Classic (Mac OS X). » */
    S_PAS_CHARGE,
    S_SAUTE,
    S_MEMOIRE,
    S_AUTRE_VERSION
};

typedef struct {
    Boolean plein;        /* déplacement plein des fenêtres */
    Boolean redessiner;   /* laisser les autres applications se redessiner */
    Str255  exclues;      /* noms d'applications, séparés par des virgules */
} Reglages;

typedef struct {
    OSType   signature;   /* UX_SIGNATURE */
    short    version;     /* UX_VERSION */
    Boolean  classic;     /* Mac OS 9 dans Classic (Mac OS X) */
    Boolean  reserve;
    Reglages r;
    long     pleins;      /* déplacements faits par UX fixer */
    long     contours;    /* rendus au DragWindow d'origine */
} Fiche;

/* reglages.c */
void    ReglagesParDefaut(Reglages *r);
Boolean LireReglages(Reglages *r);            /* faux : fichier absent ou illisible */
OSErr   EcrireReglages(const Reglages *r);
Boolean NomExclu(ConstStr255Param nom, ConstStr255Param liste);

#endif
