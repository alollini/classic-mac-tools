/* nav_net.h - réseau : plusieurs demandes à la fois, liaisons gardées ouvertes.
 *
 * Ce qui coûte cher sur un vieux Mac, ce n'est pas de recevoir, c'est d'ouvrir :
 * chaque nouvelle liaison https demande une poignée de main (0,1 à 1 s de
 * calcul). On garde donc les liaisons ouvertes d'une demande à l'autre (HTTP
 * keep-alive) : les dix images d'un même site passent par une ou deux
 * liaisons. Et on accepte le texte compressé (gzip), 4 à 8 fois plus court à
 * recevoir et à déchiffrer.
 *
 * Dans ShapeShiftShaver, tout cela est fait par l'ordinateur hôte, une demande
 * entière à la fois (../reseau.h, « Le Web par l'hôte ») : ici, les réponses sont
 * seulement reprises chez lui.
 *
 * Tout avance pas à pas depuis la boucle d'événements ; rien n'attend. */
#ifndef NAV_NET_H
#define NAV_NET_H
#include "nav_url.h"

enum { NR_LIBRE = 0, NR_ATTENTE, NR_EN_COURS, NR_FINIE, NR_ERREUR };
/* Étape en cours, pour la ligne d'état */
enum { NE_RIEN = 0, NE_NOM, NE_LIAISON, NE_CHIFFRE, NE_ENVOI, NE_ATTEND, NE_RECOIT };

typedef struct {
    /* --- demande (à remplir, puis nav_net_demander) --- */
    char url[NAV_URL * 2];
    char *corps; size_t corps_n;         /* POST (malloc) : pris en charge et libéré ici ; NULL : GET */
    char origine[NAV_URL];               /* Referer, ou "" */
    const char *accepte;                 /* Accept: */
    size_t max;                          /* taille maximale de la réponse */
    char direct;                         /* par ce Mac, même si l'hôte sait faire le Web : le relais de Firefox (nav_ff.h) */
    char muet;                           /* ni témoins, ni journal : demandé sans cesse */
    char relire;                         /* même page, peut-être changée : garder la place et les images */
    long ff;                             /* onglet de Firefox à qui l'on demande, 0 sinon */
    /* --- réponse --- */
    unsigned long version;               /* ETag, s'il est un nombre */
    long onglet;                         /* X-Onglet : celui que Firefox vient d'ouvrir */
    int   etat, etape;
    int   statut;                        /* 200, 404... */
    char  type[80];                      /* « text/html », sans « ; charset » */
    char  jeu[32];                       /* charset, ou "" */
    char  lieu[NAV_URL * 2];             /* Location ou Content-Location, ou "" */
    char  nom[128];                      /* Content-Disposition: filename=..., ou "" */
    char *recu; size_t recu_n, recu_cap; /* corps décodé (cv_mem), terminé par 0 */
    long  annonce;                       /* Content-Length, -1 : inconnue */
    int   incomplet;                     /* coupé avant la fin : ce qui est arrivé est gardé */
    char  erreur[200];                   /* UTF-8 */
    int   certif;                        /* 1 : c'est le certificat du site qui est refusé */
    /* --- interne --- */
    NavAdresse a;
    char *tete; size_t tete_n, envoye;   /* en-têtes de la demande */
    int   liaison;                       /* numéro, -1 */
    long  hote;                          /* numéro de la demande chez l'ordinateur hôte, 0 sinon */
    int   morceaux, gzip, dans_corps, garder, essais, fin_vue;
    long  reste;                         /* octets du morceau (chunk) en cours ; -1 : lire sa taille */
    char  ligne[1500]; int ligne_n;      /* en-tête ou taille de morceau en cours de lecture */
    int   premiere;                      /* ligne de statut pas encore lue */
    unsigned long depuis;                /* dernier signe de vie, en ticks */
    unsigned long t0, t_lie, t_chiffre, t_premier;  /* chronomètre, en µs (journal_us) */
    long  octets;                        /* reçus, en-têtes compris, avant décompression */
    int   gardee;                        /* liaison déjà ouverte : ni connexion, ni poignée de main */
    int   noter;                         /* une ligne de mesures au journal quand la réponse est là */
} NavReq;

/* L'application ouvre d'abord le réseau : reseau_ouvrir() (../reseau.h) */
void nav_net_demander(NavReq *r);        /* la demande part dès qu'une liaison est libre */
int  nav_net_pomper(void);               /* un pas ; 1 si quelque chose a avancé */
void nav_net_oublier(NavReq *r);         /* annule et libère ; la demande redevient NR_LIBRE */
void nav_net_fermer(void);               /* ferme les liaisons ; puis reseau_fermer() */

extern unsigned long nav_tx, nav_rx;     /* octets envoyés et reçus, pour les témoins Tx et Rx */

#define NAV_VERSION "1.0b8"
/* La même présentation partout, transparente : un vrai navigateur, sur un vrai Mac OS 9 */
#define NAV_UA "PlumeWeb/" NAV_VERSION " (alollini's Plume browser; Macintosh; PPC Mac OS 9.0.4; " \
               "+https://www.espacelollini.com/) Certainly/BearSSL"

/* gzip -> texte (cv_mem), 0 si réussi ; max : taille refusée au-delà */
int  nav_gunzip(const unsigned char *s, size_t n, size_t max, char **o, size_t *on);
#endif
