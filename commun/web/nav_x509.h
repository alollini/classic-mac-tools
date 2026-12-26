/* nav_x509.h - chaînes de certificats remises en ordre avant vérification.
 *
 * Bien des sites envoient leurs certificats dans le désordre, en double, ou
 * avec la racine en trop. Les navigateurs courants s'en accommodent ; BearSSL,
 * strict, refuse. Ici la chaîne est gardée, triée (chaque certificat suivi de
 * celui qui l'a signé), puis remise à BearSSL, qui vérifie tout comme avant :
 * rien n'est accepté de plus qu'avec une chaîne bien rangée. */
#ifndef NAV_X509_H
#define NAV_X509_H
#include <bearssl.h>

#define NAV_X509_MAX 10
typedef struct {
    const br_x509_class *vtable;             /* doit rester en tête */
    br_x509_minimal_context *min;            /* le vérificateur de BearSSL */
    char nom[256]; int avec_nom;
    unsigned char *c[NAV_X509_MAX]; size_t n[NAV_X509_MAX], recu; int nb, ouvert, defaut;
} NavX509;

void nav_x509_brancher(NavX509 *x, br_ssl_engine_context *eng, br_x509_minimal_context *min);
void nav_x509_vider(NavX509 *x);
#endif
