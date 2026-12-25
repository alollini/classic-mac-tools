/* requete.h - une requête HTTPS (POST vers l'API Claude, ou GET d'une page ou
 * d'une image), menée pas à pas depuis la boucle d'événements (Mac OS 9
 * coopératif : jamais d'attente bloquante). La réponse est gardée en mémoire,
 * par cv_mem_* : les grosses images vont dans la mémoire libre du Mac. */
#ifndef REQUETE_H
#define REQUETE_H
#include <stddef.h>
#include "certainly.h"

typedef enum { REQ_LIBRE = 0, REQ_EN_COURS, REQ_FINIE, REQ_ERREUR } EtatReq;

typedef struct {
    MacTLS_Context *tls;
    void  *tcp;                   /* http:// : liaison TCP en clair (OTTransport de Certainly) */
    int    clair;                 /* 1 : http://, port 80, sans chiffrement */
    int    fin_tcp;               /* en clair : le serveur a fini d'envoyer */
    int    nom_trouve;            /* en clair : le nom du serveur a été résolu */
    long   hote;                  /* d24 : numéro de la demande chez l'ordinateur hôte ('SSSh'), 0 sinon */
    int    hote_plein;            /* il en a déjà huit : on redemande */
    char  *site;                  /* le site demandé, pour redemander */
    char  *entete; size_t entete_n;   /* en-têtes HTTP */
    char  *json;   size_t json_n;     /* corps de la demande (pris en charge, pas copié) */
    size_t envoye;                    /* octets envoyés (en-têtes puis corps) */
    char  *recu;   size_t recu_n, recu_cap;
    EtatReq etat;
    unsigned long debut;          /* TickCount au départ */
    int    statut;                /* code HTTP */
    char  *corps;  size_t corps_n;  /* corps de la réponse, décodé (pointe dans recu) */
    const char *etape;            /* étape en cours, UTF-8, pour la ligne d'état */
    unsigned char erreur[256];    /* message d'erreur, MacRoman, C */
    int    actif;                 /* le dernier pompage a avancé : ne pas céder la main */
    size_t max;                   /* taille maximale de la réponse (0 : 64 Mo) */
    size_t prevu;                 /* taille attendue : réservée d'un coup (pas de recopies) */
    unsigned long t0, t_tcp, t_tls, t_envoi, t_premier;   /* chronomètre (µs) */
    int    err_tls;               /* code Certainly de l'échec (kMacTLS_Err...), 0 sinon */
    /* 1.0d21 : réponse coupée avant sa longueur annoncée (REQ_ERREUR) : ce
     * qui est arrivé reste dans corps / corps_n (statut lu), attendu = la
     * longueur annoncée ; l'onglet Images enregistre ainsi l'image partielle */
    int    incomplet;
    long   attendu;
} Requete;

/* 0 (défaut) : TLS 1.2 seul, moteur BearSSL ; 1 : essayer d'abord TLS 1.3 */
extern int req_tls13;

/* Prépare et lance la requête. corps_json : UTF-8, alloué par malloc ; la
 * requête le garde (sans copie) et le libère elle-même, même en cas d'échec. */
int     req_demarrer(Requete *r, const char *cle_api, char *corps_json, size_t n);
/* GET https://hote/chemin (chemin déjà encodé, commençant par « / »).
 * max et prevu se règlent juste après, avant le premier req_pomper. */
int     req_demarrer_get(Requete *r, const char *hote, const char *chemin);
/* 1.0d19 : la même chose, en http:// (clair = 1 : port 80, sans chiffrement ;
 * FrogFind et les sites anciens) ou en https:// (clair = 0). */
int     req_demarrer_http(Requete *r, const char *hote, const char *chemin, int clair);
/* À appeler à chaque tour de boucle tant que l'état est REQ_EN_COURS. */
EtatReq req_pomper(Requete *r);
/* Valeur d'un en-tête de la réponse reçue (nom en minuscules, sans « : »),
 * blancs autour retirés ; 0 si présent et assez court pour out. */
int     req_entete(const Requete *r, const char *nom, char *out, size_t cap);
/* Libère tout ; la requête redevient REQ_LIBRE (sert aussi à annuler). */
void    req_liberer(Requete *r);

#endif
