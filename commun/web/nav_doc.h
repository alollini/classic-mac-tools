/* nav_doc.h - de la page réduite au « programme » de mise en page.
 *
 * nav_doc_lire() parcourt la page réduite avec les règles de style et en tire
 * une liste d'instructions simples : commence un paragraphe centré, écris ce
 * texte en gras, pose cette image à droite, ouvre un tableau... Le texte est
 * déjà en MacRoman. nav_mise.c n'a plus qu'à dérouler cette liste pour une
 * largeur de fenêtre donnée : c'est ce qui rend le redimensionnement immédiat.
 *
 * Aucune dépendance au Mac. */
#ifndef NAV_DOC_H
#define NAV_DOC_H
#include "nav_css.h"

/* Style d'un morceau de texte */
enum { S_GRAS = 1, S_ITAL = 2, S_MONO = 4, S_SOUL = 8, S_BARRE = 16, S_PETIT = 32 };

/* Instructions */
enum {
    NO_BLOC = 1,     /* paragraphe : a align, b retraits, c drapeaux BL_, d puce, x espace avant (quarts de ligne), y citations ; lien : encre de la puce */
    NO_TEXTE,        /* a style, b titre (0, 1 h1, 2 h2, 3 h3 et suivants), lien, x début, y longueur (dans t) ; c encre, d fond */
    NO_BR,           /* à la ligne */
    NO_IMAGE,        /* a place IM_, b 1 : à côté de la case de son <label>, lien, x numéro ; c fond */
    NO_CHAMP,        /* x numéro du contrôle de formulaire ; c fond */
    NO_TRAIT,        /* <hr> */
    NO_NET,          /* sous les images flottantes */
    NO_TABLE,        /* a 1 : tableau de données (filets), d largeur, x instruction de fin ; c fond */
    NO_RANG, NO_CASE,/* case : a 1 titre, + 2 au milieu, + 4 en bas ; b colonnes, c rangs, d largeur, x instruction de fin, y fond */
    NO_FIN_CASE, NO_FIN_TABLE,
    NO_FLOT,         /* groupe flottant : a 1 gauche, 2 droite, d largeur, x instruction de fin */
    NO_FIN_FLOT,
    NO_BOITE,        /* bloc coloré ou plus étroit : a marge gauche et d largeur en % (d 0 : toute la colonne), c fond, x fin, y espace avant */
    NO_FIN_BOITE
};
enum { BL_PRE = 1, BL_CENTRE_IMG = 2 };
/* Place d'une image */
enum { IM_LIGNE = 0, IM_GAUCHE, IM_DROITE, IM_CENTRE, IM_VIGNETTE, IM_GRILLE, IM_LOGO };

typedef struct { unsigned char op, a, b, c; short lien, d; long x, y; } NavOp;

typedef struct {
    long src, grande, alt;           /* réserve de textes (pool), 0 : aucune */
    short w, h;                      /* annoncées par la page, 0 : inconnues */
    short lcss;                      /* largeur du CSS : > 0 pixels, < 0 pour cent, 0 rien */
    short lien;                      /* lien autour, 0 : aucun */
    /* rempli à l'arrivée de l'image (nav_img.c) */
    short nw, nh;                    /* taille réelle, 0 : pas encore reçue */
    unsigned char etat;              /* IE_... */
} NavImg;
enum { IE_RIEN = 0, IE_DEMANDEE, IE_RECUE, IE_ECHEC, IE_INUTILE };

/* Contrôles de formulaire */
enum { CH_TEXTE = 1, CH_SECRET, CH_ZONE, CH_CASE, CH_RADIO, CH_LISTE, CH_BOUTON, CH_EFFACE, CH_CACHE };
typedef struct {
    unsigned char genre, inactif, coche, coche0;
    short form;                      /* formulaire, -1 : aucun */
    short taille, rangs;             /* caractères, lignes */
    long nom, valeur, valeur0;       /* pool, UTF-8 (valeur0 : au chargement) ; -1 : pas de valeur */
    long indice;                     /* texte gris (placeholder), ou titre du bouton */
    long options; short nopt, choix, choix0;   /* liste : « texte\0valeur\0 » × nopt */
    unsigned long id;                /* empreinte de id="...", pour <label for> ; 0 : aucun */
} NavChamp;
/* <label> : un clic sur son texte ou sur ses images vaut un clic sur son contrôle */
typedef struct { long t0, t1, i0, i1; unsigned long pour; short ch, chfin; } NavEtiq;      /* texte [t0, t1[, images [i0, i1[ -> ch */
typedef struct { long action; char poste; } NavForm;
typedef struct { unsigned long h; long op; } NavAncre;

typedef struct {
    unsigned char *t; long n, cap;   /* texte MacRoman ; un CR entre deux paragraphes */
    NavOp *op;      long nop, capop;
    long *lien;     long nl, capl;   /* adresse telle quelle (pool) ; le lien 0 n'existe pas */
    NavImg *img;    long ni, capi;
    NavChamp *ch;   long nc, capc;
    NavForm *form;  long nf, capf;
    NavEtiq *etiq;  long ne, cape;
    NavAncre *anc;  long na, capa;
    char *pool;     long np, capp;   /* chaînes UTF-8 terminées par 0 ; 0 = "" */
    /* Couleurs, 0xRRVVBB ; le numéro 0 veut dire « rien de dit » : fond blanc, texte noir, lien bleu.
     * Une encre qui ne se lirait pas sur son fond est remplacée dès la lecture. */
    unsigned long coul[256]; short ncoul;
    unsigned char fond;              /* celui de la page */
    unsigned char fid;               /* page venue de Firefox : ses largeurs sont mesurées, on les suit */
    int memoire;                     /* 1 : la mémoire a manqué */
} NavDoc;

/* css : règles, ou NULL. 0, ou -1 (mémoire). */
int  nav_doc_lire(NavDoc *d, const char *reduit, size_t n, const NavCss *css);
void nav_doc_liberer(NavDoc *d);
/* Ajoute une chaîne à la réserve ; renvoie son décalage (0 si vide ou mémoire) */
long nav_pool(NavDoc *d, const char *s, size_t n);

/* UTF-8 -> MacRoman pour l'affichage : accents, guillemets, tirets ; cyrillique et
 * grec en lettres latines (« Союз » -> « Soyuz ») ; pictogrammes supprimés. */
size_t nav_mr(const char *u8, size_t n, unsigned char *out, size_t cap);

#endif
