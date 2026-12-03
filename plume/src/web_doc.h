/* web_doc.h - onglet Web : pages rendues en texte stylé pour TextEdit, sans
 * dépendance au système (testable sous Linux, voir tests/web.sh).
 *
 * Une page devient un WebDoc : texte MacRoman (fins CR), suites de styles
 * (les mêmes que le chat, plus les liens et les titres de page), liens
 * cliquables, et la liste des images de la page pour l'onglet Images.
 * Cibles des liens : adresse https://..., « wiki:Titre » (article du même
 * Wikipédia, lu par l'API), « sfn:3 » (article 3 du flux de Spaceflight Now),
 * « page:2 » (page suivante d'un long document). */
#ifndef WEB_DOC_H
#define WEB_DOC_H
#include <stddef.h>
#include "format.h"

#define ST_LIEN   8                 /* lien : souligné, bleu */
#define ST_GRAND  9                 /* titre de la page : gras, plus grand */
#define WEB_NB_STYLES 10
#define WEB_PAGE_MAX 28000L         /* une page affichée (TextEdit : 32 000 au plus) */

enum { WEB_PAGE = 1,                /* page entière : contenu principal et titre cherchés */
       WEB_FRAGMENT = 2,            /* morceau de HTML (flux RSS, article de l'API) */
       WEB_WIKI = 4 };              /* liens /wiki/ -> « wiki: », images -> titres de fichiers */

typedef struct { long debut, fin, cible; } WebLien;      /* cible : décalage dans pool */
/* original, vignette (décalages dans pool) ; larg (1.0d19) : largeur de
 * l'original si srcset la donne, 0 si l'original est la vignette elle-même,
 * -1 si c'est un autre fichier (lien autour de l'image) de taille inconnue */
typedef struct { long grand, petit, larg; } WebImage;

typedef struct {
    unsigned char *t; long n, cap;          /* texte MacRoman */
    FmtRun *runs;     long nr, capr;
    WebLien *liens;   long nl, capl;
    char *pool;       long np, capp;        /* chaînes UTF-8 terminées par 0 */
    WebImage *img;    long ni, capi;
    char titre[200];                        /* UTF-8 */
    /* écriture en cours */
    int st, blanc, lignes, plein, pre;
} WebDoc;

void web_init(WebDoc *d);
void web_liberer(WebDoc *d);

/* Ajouts directs (barres de navigation, titres) */
void web_texte(WebDoc *d, const char *u8, int style);
void web_lien_texte(WebDoc *d, const char *u8, const char *cible);
void web_ligne(WebDoc *d, int k);           /* k = 1 : retour à la ligne ; 2 : ligne vide */

/* HTML (UTF-8, ou ISO-8859-1 / Windows-1252 annoncé dans la page) ; base :
 * adresse de la page, pour les liens relatifs. 0, ou -1 si la mémoire manque. */
int web_html(WebDoc *d, const char *html, size_t n, const char *base, int mode);

/* Flux RSS (Spaceflight Now) : liste des articles, ou l'article k en entier. */
int web_rss_nombre(const char *xml, size_t n);
int web_rss_liste(WebDoc *d, const char *xml, size_t n, const char *nom_site);
int web_rss_article(WebDoc *d, const char *xml, size_t n, int k);
/* Adresse de l'article k ; rang de l'article d'adresse lien (-1 : absent) */
int web_rss_lien(const char *xml, size_t n, int k, char *out, size_t cap);
int web_rss_trouver(const char *xml, size_t n, const char *lien);

/* RocketLaunch.Live (JSON des prochains lancements) */
int web_rll(WebDoc *d, const char *json, size_t n);

/* Wikipédia : article (action=parse, prop=text|langlinks) ; *manque = 1 si
 * l'article n'existe pas. autre : code de l'autre langue (« en », « fr »)
 * ou NULL : lien vers le même article dans cette langue, sous le titre. */
int web_wiki_article(WebDoc *d, const char *json, size_t n, int *manque, const char *autre);
/* Wikipédia : résultats de recherche (list=search), ajoutés à d (titre
 * « Recherche : ... » si d est vide). hote : NULL, liens « wiki: » (même
 * Wikipédia) ; sinon, adresses entières vers cet hôte, sous le titre section. */
int web_wiki_resultats(WebDoc *d, const char *json, size_t n, const char *cherche,
                       const char *hote, const char *section);

/* Cible du lien sous le décalage off (UTF-8), ou NULL */
const char *web_lien(const WebDoc *d, long off);
/* Fin d'une page affichée commençant en a : WEB_PAGE_MAX au plus, coupée
 * après une fin de paragraphe si possible. */
long web_fin_page(const WebDoc *d, long a);
/* Copie de [a, b) de s dans v (vide), liens et styles compris. */
int web_tranche(const WebDoc *s, long a, long b, WebDoc *v);
/* Ajoute [a, b) de s à la fin de v (barres de navigation autour d'une page) */
int web_ajouter(WebDoc *v, const WebDoc *s, long a, long b);

/* Adresse absolue (https:// ...) d'un lien relatif ; out : cap octets. */
int web_absolu(const char *base, const char *href, size_t hn, char *out, size_t cap);

/* 1.0d19 : ce qu'un navigateur demanderait en plus du HTML (visite complète
 * d'espacelollini.com). f reçoit chaque adresse absolue avec son genre :
 * 'c' feuille de style, 'f' police, 'i' autre image (icône, fond), 'g'
 * image <img> de la page. Renvoie le nombre d'adresses données. */
typedef void (*WebRessource)(void *ctx, char genre, const char *url);
int web_ressources(const char *html, size_t n, const char *base, WebRessource f, void *ctx);
/* Feuille de style : @import ('c'), première adresse de chaque @font-face
 * ('f'), images des url(...) ('i'). */
int web_css(const char *css, size_t n, const char *base, WebRessource f, void *ctx);

#endif
