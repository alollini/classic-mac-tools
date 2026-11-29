/* format.h - le format des conversations de Plume, sans dépendance au système
 * (testable sous Linux).
 *
 * Fichier : texte UTF-8, fins de ligne LF (comme claude.ai, Linux et macOS).
 *   ## Alex          début d'un tour de parole (le prénom des préférences)
 *   ## Claude        début d'une réponse de Claude
 *   ### Titre        titre, affiché en gras
 *   **gras**  *italique*  `code`
 *   ```              ligne qui ouvre ou ferme un bloc de commandes (Monaco)
 *   - élément        liste (affichée avec une puce)
 * Le texte placé avant le premier « ## » sert de contexte (résumé importé). */
#ifndef FORMAT_H
#define FORMAT_H
#include <stddef.h>

#define FMT_LIMITE_FICHIER 24000L   /* au-delà : résumé et suite « nom_02 » */
#define FMT_MAX_AFFICHE    30000L   /* limite de TextEdit : on montre la fin */
#define FMT_TAILLE_MAX     (128L * 1024)   /* fichier plus gros : ignoré (un résumé : 5 à 20 Ko) */

/* Styles d'affichage */
enum { ST_TEXTE = 0, ST_GRAS, ST_ITALIQUE, ST_CODE, ST_BLOC, ST_NOM, ST_TITRE, ST_AVIS };

typedef struct { long debut; int style; } FmtRun;

typedef struct {
    unsigned char *texte;   /* MacRoman, fins CR (malloc) */
    long n;
    FmtRun *runs;           /* malloc */
    long nruns;
    long debut_dernier;     /* début du dernier tour de parole (-1 : aucun) */
} FmtRendu;

/* Vrai si le contenu ressemble à du texte (pas d'octet nul au début). */
int  fmt_est_texte(const unsigned char *d, size_t n);
/* Vrai si les octets forment de l'UTF-8 valide (l'ASCII pur l'est). */
int  fmt_est_utf8(const unsigned char *d, size_t n);
/* Contenu quelconque (UTF-8 avec ou sans BOM, ou MacRoman ; fins CR, LF ou
 * CRLF) -> UTF-8 sans BOM, fins LF. Renvoie un tampon malloc ; *change = 1
 * si le résultat diffère de l'original. */
char *fmt_normaliser(const unsigned char *d, size_t n, size_t *out_n, int *change);

/* Noms de fichiers (MacRoman, 31 caractères au plus, comme Convertir WebP) */
/* Longueur de la racine : extension retirée, abréviation Classic « #1A2F » retirée. */
size_t fmt_racine(const unsigned char *nom, size_t n);
/* Racine terminée par « _02 », « _03 »... : renvoie ce numéro et raccourcit *sl ; sinon 1. */
int    fmt_suite(const unsigned char *racine, size_t *sl);
/* Nom final : racine[_NN][-k].txt, 31 caractères au plus. suite >= 2 ajoute
 * « _NN », doublon >= 2 ajoute « -k ». Renvoie la longueur. */
size_t fmt_nom31(const unsigned char *racine, size_t sl, int suite, int doublon,
                 unsigned char out[32]);
/* Racine d'un nom de conversation tirée des premiers mots d'un message
 * (MacRoman), 27 caractères au plus. */
size_t fmt_titre(const unsigned char *msg, size_t n, unsigned char *out, size_t cap);

/* Ligne d'en-tête « ## nom » ou « ## Claude » ? 1 : utilisateur, 2 : Claude, 0 : non. */
int fmt_entete(const char *ligne, size_t n, const char *nom);

/* Met en forme une conversation (UTF-8) pour TextEdit. max_aff : longueur
 * maximale affichée (sinon seule la fin est montrée, précédée de avis).
 * Renvoie 0, ou -1 si la mémoire manque. */
int  fmt_rendre(const char *u8, size_t n, const char *nom, long max_aff,
                const char *avis, FmtRendu *r);
void fmt_liberer(FmtRendu *r);

#endif
