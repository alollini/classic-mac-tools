/* nav_url.h - adresses, formulaires, cookies. Aucune dépendance au Mac. */
#ifndef NAV_URL_H
#define NAV_URL_H
#include "nav_html.h"
#include "nav_doc.h"

enum { SCH_HTTPS = 1, SCH_HTTP, SCH_PLUME };             /* plume: pages internes */
typedef struct {
    int  schema; unsigned short port;
    char hote[200];
    char chemin[NAV_URL * 2];                            /* « /page?a=b », sans « #... » */
} NavAdresse;
int  nav_adresse(const char *url, NavAdresse *a);        /* 0, ou -1 : adresse illisible */
/* Adresse absolue d'un lien ; garde « #... ». 0, ou -1 (javascript:, trop longue...) */
int  nav_absolue(const char *base, const char *ref, char *out, size_t cap);
/* Ce que l'utilisateur a tapé : une adresse (1), ou des mots à chercher (0) */
int  nav_saisie(const char *u8, char *out, size_t cap);
void nav_url_ajout(char *out, size_t cap, const char *u8);   /* ajoute, encodé pour « ?q= » */
int  nav_memes_pages(const char *a, const char *b);      /* mêmes adresses, à « #... » près */

/* Ce qui se montre (titre de fenêtre, onglet, menus), en UTF-8. Titre du site : entités
 * et « %20 » restés dedans, caractères invisibles, blancs répétés. Adresse, quand une
 * page n'a pas de titre : ni « https://www. », ni paramètres, « %C3%A9 » -> « é ». */
void nav_lisible(const char *s, char *o, size_t cap);
/* Nom de fichier au bout d'une adresse, lisible : « .../Mars%202020.jpg?x=1 » -> « Mars 2020.jpg », ou "" */
void nav_nom_fichier(const char *url, char *o, size_t cap);
/* Nom d'une image à enregistrer : celui de l'adresse s'il se lit ; un numéro (« 5156_fe94_b.jpg ») : son texte, alt */
void nav_nom_image(const char *url, const char *alt, char *o, size_t cap);

/* Contenu d'un formulaire « a=1&b=2 » (par malloc), bouton : numéro du contrôle pressé ou -1 */
char *nav_form_donnees(const NavDoc *d, int form, long bouton);

/* Cookies : en mémoire seulement, oubliés à la fermeture ; ils servent à garder
 * une connexion ouverte pendant la visite (forums, paniers). */
void nav_cookie_recu(const NavAdresse *a, const char *entete);   /* valeur d'un Set-Cookie */
void nav_cookies(const NavAdresse *a, char *out, size_t cap);    /* « a=1; b=2 », ou "" */
void nav_cookies_oublier(void);
int  nav_cookies_nombre(void);
#endif
