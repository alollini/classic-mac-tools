/* reseau.h - ouvrir et fermer le réseau : les mêmes gestes pour Plume et PlumeWeb.
 *
 * Open Transport ne prévient pas quand on l'emploie sans l'avoir ouvert : sous
 * Mac OS 9 chaque liaison échoue aussitôt (erreur -3211), sous Classic
 * l'application disparaît. La b1 de PlumeWeb avait oublié cette ouverture,
 * que Plume faisait bien. Elle n'existe donc plus qu'ici : toute application du
 * dépôt qui parle au réseau commence par reseau_ouvrir(). */
#ifndef RESEAU_H
#define RESEAU_H
#include <stddef.h>
#include "hote_web/contrat.h"            /* le Web par l'hôte : numéros et codes */

typedef struct { int ip, classic; } EtatReseau;   /* une adresse IP ? sous Classic ? */

long reseau_ouvrir(void);                /* 0 : prêt ; sinon l'erreur de Mac OS (notée au journal) */
/* Sous l'émulateur, reseau_ouvrir() n'ouvre pas Open Transport : l'hôte fait le Web. Une
 * demande au relais de Firefox, elle, passe par le réseau du Mac : il s'ouvre ici, à la
 * première. 0 : prêt ; sinon l'erreur */
long reseau_direct(void);
int  reseau_emule(void);                 /* une adresse 10.0.2.x : le réseau d'un émulateur ; à demander après une première liaison */
void reseau_fermer(void);                /* une fois toutes les liaisons fermées */
/* Où en est le réseau de ce Mac, au moment d'un échec ; noter : adresse IP,
 * passerelle, DNS et Classic au journal */
void reseau_etat(EtatReseau *r, int noter);
/* Erreur de BearSSL due au certificat du site : le message à montrer (UTF-8), ou NULL
 * si ce n'en est pas une. Sur un vieux Mac, c'est souvent la date, repartie à zéro
 * avec la pile : le message le dit. */
const char *reseau_certificat(int bearssl);

/* --- Le Web par l'hôte ----------------------------------------------------------
 * Dans ShapeShiftShaver (r80 ou plus), l'ordinateur hôte fait les connexions et le
 * chiffrement (Gestalt 'SSSh', hote_web/contrat.h). reseau_ouvrir() le demande une fois,
 * au lancement : s'il répond, tout passe par lui et Open Transport n'est même pas ouvert ;
 * sinon, et sur un vrai Mac, c'est Certainly, comme toujours. Jamais l'un puis l'autre
 * pour la même demande : un certificat que l'hôte refuse est refusé. */
int  reseau_par_hote(void);
void reseau_qui(char *u8, size_t cap);   /* qui chiffre : « l'ordinateur hôte (NSURLSession, macOS 15.2) », « ce Mac (Certainly, TLS 1.2) » */

/* Une demande entière. tete : le texte HTTP habituel, « GET /chemin HTTP/1.1 », entêtes,
 * ligne vide ; corps : n octets, copiés par l'hôte. Un numéro, ou HW_E_... */
long reseau_hote_demander(int clair, const char *hote, unsigned short port, const char *tete, const void *corps, size_t n);
long reseau_hote_etat(long no, long fiche[4]);       /* HW_ETAT */
long reseau_hote_lire(long no, void *p, long max);   /* HW_LIT */
/* Le début de la réponse, comme l'enverrait un serveur : « HTTP/1.1 200 », entêtes, ligne
 * vide ; à libérer par free ; NULL : mémoire */
char *reseau_hote_tete(long no, long statut);
/* Le message d'un échec (UTF-8) ; le détail donné par l'hôte va au journal */
const char *reseau_hote_erreur(long no, long code);
void reseau_hote_fermer(long no);
#endif
