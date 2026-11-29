/* texte.h - conversions de texte entre le Mac (MacRoman, fins de ligne CR)
 * et l'API (UTF-8, fins de ligne LF). Aucune dépendance au système. */
#ifndef TEXTE_H
#define TEXTE_H
#include <stddef.h>

/* MacRoman -> UTF-8 ; CR -> LF. Renvoie la longueur écrite (sans le 0 final). */
size_t mr_vers_utf8(const unsigned char *mr, size_t n, char *out, size_t cap);

/* UTF-8 -> MacRoman ; LF -> CR, CRLF -> CR.
 * Accents décomposés recomposés ; espaces fines et insécables -> espace
 * insécable Mac ; tirets et signes courants ramenés à leur équivalent ;
 * caractères de largeur nulle supprimés ; le reste -> '?'. */
size_t utf8_vers_mr(const char *u, size_t n, unsigned char *out, size_t cap);

/* Longueur maximale du résultat (pour allouer) */
#define MR_VERS_UTF8_MAX(n) ((n) * 3 + 1)

/* Langue de l'interface : 0 français, 1 anglais. L("texte", "text")
 * choisit la chaîne selon la langue (les deux sont dans le code, en UTF-8). */
enum { LANGUE_FR = 0, LANGUE_EN = 1 };
extern int g_langue;
#define L(fr, en) (g_langue == LANGUE_EN ? (en) : (fr))

#endif
