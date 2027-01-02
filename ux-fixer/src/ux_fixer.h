/* UX fixer - commun à l'INIT (résident) et au tableau de bord.
 * Une seule fiche partagée : l'INIT la publie par Gestalt ('UXfx'), le
 * tableau de bord la lit et la modifie en direct (pas besoin de redémarrer). */
#ifndef UX_FIXER_H
#define UX_FIXER_H

#include "interfaces.h"

#define UX_SIGNATURE   'UXfx'   /* créateur du fichier et sélecteur Gestalt */
#define UX_VERSION     1        /* format du fichier de préférences */
#define UX_FICHE       10       /* format de la fiche Gestalt (d13 : langue) */
#define UX_ID          (-4064)  /* ressources du tableau de bord (cdev, DITL, STR#...) ; STR# : l'anglais, et à UX_ID + 1 le français */
#define UX_ID_INIT     (-4048)

/* Gestalt 'UXfx' : adresse de la fiche si l'INIT est chargé ; sinon un de ces
 * petits nombres (une adresse n'est jamais si petite). */
enum {
    UX_SAUTE   = 1,   /* touche Contrôle tenue au démarrage */
    UX_MEMOIRE = 3,   /* code ou données hors du tas système : pas installé */
    UX_POWER   = 4,   /* d13 : Power Windows est là : les deux se gênent, on ne s'installe pas */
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
    S_AUTRE_VERSION,
    S_GRIS,           /* « (dont Finder ^0, DragGrayRgn ^1) » */
    S_RAISONS,        /* « de fond ^0, Commande ^1… ; dernier : « ^7 » » */
    S_VUS,            /* d5 : « DragGrayRgn : ^0 appels, ^1 sans fenêtre. » */
    S_RYTHME,         /* d6 : « Dernier geste : ^0 images en ^1 ticks. » */
    S_PHOTO,          /* d8 : « Photo : ^0 pas. » */
    S_HOTE_OUI,       /* d9 : « ShapeShiftShaver détecté (interface ^0)... » */
    S_HOTE_NON,       /* d9 : « ShapeShiftShaver non détecté... » */
    S_BUREAU,         /* d11 : « ^0 fois. La dernière : ... » */
    S_COINS_CLASSIC,  /* d11 : dans Classic, les coins sont ceux de Mac OS X */
    S_EXPOSE,         /* d11 : « ^0 fois. La dernière : ... » */
    S_EXPOSE_NON,     /* d11 : pourquoi Exposé est grisé */
    S_ERREUR,         /* d11 : « (erreur ^0) » */
    S_ARRET,          /* d11 : « Arrêt : » ; les raisons X_* suivent, dans l'ordre */
    S_A_MODALE, S_A_VIDE, S_A_EXCLU, S_A_FINDER, S_A_DELAI, S_A_AE, S_A_HOTE,
    S_COUPER, S_COPIER, S_COLLER,  /* d12 : menu contextuel de la liste des programmes exclus */
    S_POWER,          /* d13 : pas chargé, à cause de Power Windows */
    S_CASES           /* d13 : et les textes fixes du tableau de bord (dix depuis d15), dans l'ordre de CASES (panneau.c) */,
    S_CONTROLE = S_CASES + 10  /* d17 : dit à l'écran quand Contrôle était tenue au démarrage */
};

typedef struct {
    Boolean plein;        /* déplacement plein des fenêtres */
    Boolean redessiner;   /* laisser les autres applications se redessiner */
    Boolean hote;         /* d9 : laisser ShapeShiftShaver déplacer l'image de la fenêtre */
    Boolean expose;       /* d11 : coin haut-droit, toutes les fenêtres */
    Boolean bureau;       /* d11 : coin bas-droit, voir le bureau */
    Boolean anime;        /* d11 : animation d'Exposé */
    Str255  exclues;      /* noms d'applications, séparés par des virgules */
    Boolean langue;       /* d13 : 0 pas choisie (celle du système), 1 anglais, 2 français ; à la fin : les places d'avant ne bougent pas */
    unsigned char sans;   /* d15 : ce qu'Exposé ne fait PAS (SANS_*) ; 0, tout : les fichiers d'avant donnent le comportement par défaut */
} Reglages;
enum { SANS_MASQUES = 1,  /* ne montre pas les programmes masqués (comme Mac OS X Tiger) */
       SANS_ENTIERES = 2 };/* ne fait pas passer devant, une fois, les fenêtres dont il n'a pas toute l'image */
enum { SYSTEME = 0, ANGLAIS, FRANCAIS };

/* Pourquoi un déplacement est rendu au contour (compteurs, d4) */
enum {
    R_FOND,       /* fenêtre de fond (pas encore devant) */
    R_COMMANDE,   /* touche Commande enfoncée */
    R_EXCLUE,     /* application exclue */
    R_CACHEE,     /* une fenêtre visible devant elle la touche (palette...) */
    R_ACTION,     /* DragGrayRgn avec une procédure à rappeler pendant le geste */
    R_AXE,        /* DragGrayRgn : déplacement limité à un axe */
    R_FORME,      /* Finder : son contour n'a pas la taille de la fenêtre (d5) */
    R_NB
};

typedef struct {
    OSType   signature;   /* UX_SIGNATURE */
    short    version;     /* UX_FICHE */
    Boolean  classic;     /* Mac OS 9 dans Classic (Mac OS X) */
    Boolean  reserve;
    Reglages r;
    long     pleins;      /* déplacements faits par UX fixer (toutes les portes) */
    long     contours;    /* rendus au contour d'origine */
    long     finder;      /* d5 : dont pleins du Finder (il déplace ses fenêtres lui-même) */
    long     gris;        /* dont pleins pris à DragGrayRgn */
    long     grisVus;     /* d5 : appels de DragGrayRgn vus (réglage actif) */
    long     grisSans;    /* d5 : dont sans fenêtre reconnue (autre chose qu'une fenêtre) */
    long     raisons[R_NB];
    Str31    dernier;     /* application du dernier contour expliqué */
    long     images;      /* d6 : dernier geste plein, images montrées */
    long     ticks;       /* d6 : et sa durée en ticks (60 par seconde) */
    long     pauses;      /* d7 : fois où il a laissé tourner les autres applications */
    long     photos;      /* d8 : pas du dernier geste servis par la photo ; -1 : pas de photo */
    long     hote;        /* d9 : version de l'interface de l'hôte ; 0 : pas d'hôte */
    long     hotes;       /* d9 : gestes menés par l'hôte */
    long     refus;       /* d9 : gestes laissés à Mac OS alors que l'hôte est là */
    long     raisonRefus; /* d9 : pourquoi le dernier (H_REFUS_*) */
    long     exposes;     /* d11 : fois où Exposé s'est ouvert */
    long     fenetres;    /* d11 : fenêtres montrées la dernière fois */
    long     entieres;    /* d11 : dont image complète */
    long     exposeArret; /* d11 : pourquoi le dernier n'a pas eu lieu (X_*), ou 0 */
    long     bureaux;     /* d11 : fois où le bureau a été dégagé */
    long     masques;     /* d11 : programmes masqués la dernière fois */
    long     poussees;    /* d11 : fenêtres du Finder écartées la dernière fois */
    long     bureauArret; /* d11 : ce qui a manqué la dernière fois (X_*), ou 0 */
    long     erreurAE;    /* d11 : dernière erreur d'Apple event, ou 0 */
    WindowRef panneau;    /* d12 : le tableau de bord ouvert, sa zone de texte (locale), */
    Rect     zone;        /*       et le dernier Contrôle-clic reçu là (global ; 0 : aucun) */
    Point    clic;
    long     tournees;    /* d15 : fois où Exposé a fait passer des fenêtres devant pour avoir toute leur image */
} Fiche;

/* d11 : pourquoi Exposé ou « voir le bureau » n'a pas (tout) fait */
enum { X_MODALE = 1,      /* un dialogue attend une réponse */
       X_VIDE,            /* rien à montrer, ou bureau déjà libre */
       X_EXCLU,           /* programme exclu devant */
       X_FINDER,          /* pas de Finder, ou disparu en route */
       X_DELAI,           /* un programme ou le Finder n'a pas répondu à temps */
       X_AE,              /* Apple event refusé */
       X_HOTE,            /* l'hôte a refusé (écran pas en millions de couleurs...) */
       X_NB };

/* d9 : l'hôte (ShapeShiftShaver). Gestalt 'SSSw' rend l'adresse d'une
 * fonction de l'émulateur, appelée comme une fonction C PowerPC :
 *     long f(long op, long a, long b, long c, long d)
 * Résultat négatif : refus ou erreur. Coordonnées : pixels de l'écran
 * principal du Mac. Rectangles : haut, gauche,
 * bas, droite (4 x 16 bits), 32 au plus. L'hôte retire l'image après 2 s
 * sans appel. Détail : docs/manual.txt de ShapeShiftShaver, 'SSSw' ; la
 * version 2 : ux-fixer/doc/UX fixer - choix techniques.txt, section 9e. */
#define UX_HOTE 'SSSw'
typedef long (*HoteProc)(long op, long a, long b, long c, long d);
enum {
    H_VERSION = 0,    /* rend la version de l'interface (1) */
    H_DEBUT,          /* a = nombre de rectangles, b = leur adresse : photo + image affichée */
    H_BOUGE,          /* a = dx, b = dy : l'image est montrée décalée d'autant */
    H_COPIE,          /* a = dx, b = dy, c = nombre, d = rectangles : image -> écran du Mac */
    H_FIN,            /* a = ticks pendant lesquels l'image reste encore affichée */
    H_ATTEND,         /* dort jusqu'au prochain tick du Mac au plus tard */
    /* version 2 (d11, faite dans SSS r80) */
    H_PHOTO,          /* a = numéro, b = cadre, c = nombre, d = rectangles qui se voient */
    H_OUBLIE,         /* a = numéro ; 0 : tous */
    H_MONTRE,         /* a = nombre de fiches, b = fiches, c = noir (0 à 100), d = dont sous le noir */
    H_IMAGE           /* a = numéro, b = pixels en mémoire, c = octets par ligne, d = cadre */
};
typedef struct { long id; Rect r; } HoteFiche;   /* image à montrer, et où (12 octets) */
/* Exposé demande l'interface 2 (ShapeShiftShaver r80). Fermé de d12 à d13
 * (1000 : seul le Mac simulé des essais, qui répond 1002, l'ouvrait) ; ouvert
 * en d14, refait d'après le vrai Mac OS au labo (choix techniques, 9h). */
#define HOTE_EXPOSE 2
enum { H_REFUS_ECRAN = 1, H_REFUS_COUVERTE, H_REFUS_FORME, H_REFUS_HOTE };

/* glisse.c : géométrie, sans appel au Mac */
Point   Cible(Point souris, Point debut, const Rect *limite, const Rect *marge, Boolean *dedans);
long    Decalage(Point fin, Point debut, Boolean dedans);
Boolean MemeForme(const Rect *a, const Rect *b);
Boolean MemeTaille(const Rect *a, const Rect *b);
short RectsRegion(const short *r, Rect *out, short max);   /* d8 */

/* places.c : les places d'Exposé, sans appel au Mac (d11) */
#define UX_FENETRES 48                  /* au plus dans Exposé */
void  Places(const Rect *f, const short *rang, short n, const Rect *z, Rect *s);
short SousPoint(const Rect *s, short n, Point p);
void  Entre(const Rect *a, const Rect *b, short i, short n, Rect *r);

/* reglages.c */
void    ReglagesParDefaut(Reglages *r);
Boolean SystemeFrancais(void);
Boolean LireReglages(Reglages *r);            /* faux : fichier absent ou illisible */
OSErr   EcrireReglages(const Reglages *r);
Boolean NomExclu(ConstStr255Param nom, ConstStr255Param liste);

#endif
