/* api.h - corps des requêtes JSON pour l'API Claude et lecture des réponses.
 * Indépendant du système : testable sous Linux. Les textes passés et rendus
 * sont en MacRoman (fins de ligne CR) ; le JSON est en UTF-8. */
#ifndef API_H
#define API_H
#include <stddef.h>

#define API_HOTE     "api.anthropic.com"
#define API_CHEMIN   "/v1/messages"
#define API_VERSION  "2026-10-21"
#define MODELE_WEB    "claude-sonnet-5-5"   /* recherche web : Sonnet */
#define MODELE_DEFAUT "claude-haiku-5-5"

/* Langues proposées. Indice 0 = détection automatique (langue de départ seulement). */
#define NB_LANGUES 8
extern const char *const langue_nom[NB_LANGUES];       /* affichage, UTF-8 */
extern const char *const langue_anglais[NB_LANGUES];   /* pour la consigne */

/* Corps JSON d'une traduction. src = 0 : détection automatique ; dst >= 1.
 * contexte : phrase de contexte (UTF-8) ajoutée à la consigne, ou NULL.
 * Renvoie un tampon alloué par malloc (UTF-8, terminé par 0), ou NULL. */
char *api_corps_traduction(const char *modele, int src, int dst,
                           const char *contexte, const char *consignes_trad,
                           const unsigned char *texte_mr, size_t n, size_t *len);

/* Reformulation : 1 raccourcir, 2 mieux exprimer, 3 corriger seulement. */
#define NB_MODES 3
extern const char *const mode_nom[NB_MODES];            /* affichage, UTF-8 */
extern const char *const mode_nom_en[NB_MODES];
char *api_corps_reformuler(const char *modele, int mode, const char *contexte,
                           const unsigned char *texte_mr, size_t n, size_t *len);

/* Chat. conv : le fichier de la conversation (UTF-8, LF), qui se termine
 * par le message de l'utilisateur à envoyer. nom : prénom de l'utilisateur
 * (en-têtes « ## nom »). date : « AAAA-MM-JJ » ou NULL.
 * Renvoie NULL s'il n'y a rien à envoyer (dernier tour : Claude). */
char *api_corps_chat(const char *modele, const char *nom, const char *date,
                     const char *consignes, int web,
                     const char *conv, size_t n, size_t *len);
/* Vrai si le dernier tour de la conversation attend une réponse de Claude. */
int   api_attend_reponse(const char *conv, size_t n, const char *nom);
/* Demande de résumé (pour ouvrir la suite « nom_02 »). */
char *api_corps_resume(const char *modele, const char *nom, const char *conv, size_t n,
                       size_t *len);

/* Corps JSON du test de connexion (réponse attendue : « OK »). */
char *api_corps_test(const char *modele, size_t *len);

/* Lit la réponse JSON. Renvoie 0 et *texte_mr (malloc, MacRoman, CR) si un
 * texte est trouvé ; sinon -1 et un message d'erreur MacRoman dans erreur.
 * statut_http : code HTTP (0 si inconnu). *tronque = 1 si la réponse a été
 * coupée (limite de longueur). */
int api_lire_reponse(const char *json, size_t len, int statut_http,
                     unsigned char **texte_mr, size_t *n, int *tronque,
                     unsigned char *erreur, size_t errcap);

/* Comme api_lire_reponse, mais le texte reste en UTF-8 (fins LF), sans
 * espaces ni lignes vides au début et à la fin. */
int api_lire_reponse_u8(const char *json, size_t len, int statut_http,
                        char **texte, size_t *n, int *tronque,
                        unsigned char *erreur, size_t errcap);

/* Jetons de la dernière réponse lue (champ « usage ») */
typedef struct { long entree, sortie, cache_ecrit, cache_lu, recherches; } ApiUsage;
extern ApiUsage api_usage;
/* Coût estimé d'une réponse, en millionièmes de dollar */
unsigned long api_cout_microdollars(const char *modele, const ApiUsage *u);

/* Outils JSON (jsmn) pour images.c : à inclure après jsmn.h.
 * json_cle : indice de la valeur de la clé dans l'objet obj, ou -1 ;
 * json_texte : chaîne déséchappée, UTF-8, malloc (NULL si pas une chaîne). */
#ifdef JSMN_H
int   json_cle(const char *js, const jsmntok_t *t, int nt, int obj, const char *nom);
int   json_sauter(const jsmntok_t *t, int i, int nt);
long  json_entier(const char *js, const jsmntok_t *t);
char *json_texte(const char *js, const jsmntok_t *t);
#endif

#endif
