/* prefs.h - réglages de Plume, gardés dans un fichier texte lisible
 * (« Plume Préférences », dossier Préférences du Dossier Système),
 * modifiable avec SimpleText si besoin. */
#ifndef PREFS_H
#define PREFS_H

typedef struct {
    char  cle[256];        /* clé API (ASCII) */
    char  modele[64];      /* identifiant du modèle */
    unsigned char contexte[600];  /* consignes générales (chat, traduction, reformulation), MacRoman */
    unsigned char traduction[600];/* consignes propres à la traduction, MacRoman */
    short web;             /* 1 : recherche sur Internet dans le chat (modèle modele_web) */
    char  modele_web[64];  /* modèle utilisé avec la recherche web */
    short taille;          /* 9, 10, 12 ou 14 */
    short tls13;           /* 0 : TLS 1.2 seul (défaut) ; 1 : TLS 1.3 d'abord */
    short journal;         /* 1 : tout le détail des connexions dans le journal */
    short source, cible;   /* indices des langues (source 0 = auto) */
    short haut, gauche, bas, droite;   /* fenêtre */
    short ecran_l, ecran_h;            /* d26 : l'écran où elle était (0 : inconnu) */
    char  nom[32];         /* prénom de l'utilisateur : en-têtes « ## nom » des conversations (UTF-8) */
    short mode;            /* reformulation : 1 raccourcir, 2 mieux exprimer, 3 corriger */
    short onglet;          /* onglet ouvert au lancement : 1 Chat, 2 Traduction, 3 Reformuler, 4 Images */
    short langue;          /* interface : 0 français, 1 anglais (clé « langue=fr|en ») */
    short images;          /* 1.0d22 : taille des images de Commons : 1 max (l'original), 2 grande
                              (3840 px au plus), 3 moyenne (1920) ; clé « images=max|grande|moyenne » */
} Prefs;

void prefs_defaut(Prefs *p);
void prefs_lire(Prefs *p);          /* garde les valeurs par défaut si fichier absent */
void prefs_ecrire(const Prefs *p);

/* Prefs.contexte et Prefs.traduction : 500 caractères utiles au plus */
#define PREFS_TEXTE_MAX 500

#endif
