/* nav_html.h - lecture du HTML et « page réduite ».
 *
 * Une page moderne pèse souvent 0,3 à 2 Mo ; ce qui sert à la lire en fait
 * rarement plus de 10 à 20 %. nav_reduire() la lit une seule fois et n'en garde
 * que cela : texte, titres, liens, images, tableaux, formulaires, plus les
 * classes et identifiants dont les feuilles de style ont besoin. Le résultat
 * est encore du HTML (UTF-8), lisible par un humain : c'est lui qui reste en
 * mémoire et qui est enregistré avec l'onglet. La mise en page se refait à
 * partir de lui, toujours la même pour la même page.
 *
 * Aucune dépendance au Mac : essayé sous Linux (plumeweb/tests/). */
#ifndef NAV_HTML_H
#define NAV_HTML_H
#include <stddef.h>

/* --- Balises connues ------------------------------------------------------ */
enum {
    T_AUTRE = 0, T_A, T_ABBR, T_ADDRESS, T_AREA, T_ARTICLE, T_ASIDE, T_AUDIO, T_B, T_BASE, T_BIG,
    T_BLOCKQUOTE, T_BODY, T_BR, T_BUTTON, T_CANVAS, T_CAPTION, T_CENTER, T_CITE, T_CODE, T_COL,
    T_COLGROUP, T_DD, T_DEL, T_DETAILS, T_DFN, T_DIALOG, T_DIR, T_DIV, T_DL, T_DT, T_EM, T_EMBED,
    T_FIELDSET, T_FIGCAPTION, T_FIGURE, T_FONT, T_FOOTER, T_FORM, T_FRAME, T_FRAMESET, T_H1, T_H2,
    T_H3, T_H4, T_H5, T_H6, T_HEAD, T_HEADER, T_HGROUP, T_HR, T_HTML, T_I, T_IFRAME, T_IMG,
    T_INPUT, T_INS, T_KBD, T_LABEL, T_LEGEND, T_LI, T_LINK, T_MAIN, T_MAP, T_MARK, T_MATH, T_MENU,
    T_META, T_NAV, T_NOBR, T_NOEMBED, T_NOFRAMES, T_NOSCRIPT, T_OBJECT, T_OL, T_OPTGROUP, T_OPTION,
    T_P, T_PARAM, T_PICTURE, T_PRE, T_Q, T_S, T_SAMP, T_SCRIPT, T_SEARCH, T_SECTION, T_SELECT,
    T_SMALL, T_SOURCE, T_SPAN, T_STRIKE, T_STRONG, T_STYLE, T_SUB, T_SUMMARY, T_SUP, T_SVG,
    T_TABLE, T_TBODY, T_TD, T_TEMPLATE, T_TEXTAREA, T_TFOOT, T_TH, T_THEAD, T_TIME, T_TITLE, T_TR,
    T_TRACK, T_TT, T_U, T_UL, T_VAR, T_VIDEO, T_WBR, T_NB
};
/* Propriétés d'une balise */
enum { TB_BLOC = 1,          /* fait un paragraphe */
       TB_VIDE = 2,          /* sans fermeture (<br>, <img>...) */
       TB_BRUT = 4 };        /* contenu lu d'un trait jusqu'à sa fermeture (<script>...) */
int  nav_balise(const char *nom, int n);         /* nom en minuscules ou non -> T_... */
int  nav_balise_props(int t);
const char *nav_balise_nom(int t);

/* --- Lecteur de balises --------------------------------------------------- */
enum { NJ_FIN = 0, NJ_TEXTE, NJ_OUVRE, NJ_FERME };
typedef struct {
    const char *p, *fin;                 /* reste à lire */
    int  genre, tag;
    const char *nom; int nom_n;          /* nom tel qu'écrit (balises inconnues comprises) */
    const char *att; const char *att_fin;/* attributs bruts */
    const char *txt; const char *txt_fin;/* texte brut (entités non lues) */
    int  brut;                           /* balise TB_BRUT ouverte : le texte va jusqu'à sa fermeture */
} NavJeton;
void nav_jetons(NavJeton *j, const char *s, size_t n);
int  nav_jeton(NavJeton *j);                     /* jeton suivant : renvoie son genre */

/* Attribut suivant (valeur brute) : 1, ou 0 à la fin */
int  nav_att_suivant(const char **p, const char *fin, const char **nom, int *nn, const char **val, int *vn);
/* Valeur d'un attribut, entités lues, blancs autour retirés ; -1 : absent */
int  nav_att(const char *a, const char *fin, const char *nom, char *out, size_t cap);
int  nav_att_nombre(const char *a, const char *fin, const char *nom, int *pourcent);  /* -1 : absent */

/* Entité « &...; » en p : longueur lue (0 : ce n'en est pas une), code Unicode dans *cp */
int  nav_entite(const char *p, const char *fin, unsigned long *cp);
int  nav_utf8(unsigned long cp, char *o);        /* 1 à 4 octets */
size_t nav_decoder(const char *s, size_t n, char *o, size_t cap);   /* entités -> UTF-8 */

/* Empreinte (FNV-1a, minuscules) d'un nom de classe, d'identifiant ou de balise */
unsigned long nav_empreinte(const char *s, size_t n);
int  nav_egal(const char *s, int n, const char *mot);   /* sans tenir compte de la casse */

/* --- Page réduite --------------------------------------------------------- */
#define NAV_FEUILLES 8
#define NAV_URL 1024
typedef struct {
    char  *t; size_t n, cap;             /* HTML réduit, UTF-8, terminé par 0 */
    char  *css; size_t css_n, css_cap;   /* contenu des <style>, bout à bout */
    char   titre[256];                   /* UTF-8 */
    char   base[NAV_URL];                /* <base href>, ou "" */
    char   feuilles[NAV_FEUILLES][NAV_URL];  /* <link rel=stylesheet> : adresses telles quelles */
    int    nf;
    char   suite[NAV_URL]; int suite_s;  /* <meta http-equiv=refresh> : adresse, secondes (-1 : aucune) */
    long   lettres;                      /* lettres visibles : une page vide sans JavaScript se voit là */
    int    script;                       /* la page a des scripts */
    int    memoire;                      /* 1 : la mémoire a manqué */
} NavReduit;
/* html : la page reçue ; jeu : « charset » annoncé par le serveur, ou NULL. 0, ou -1 (mémoire). */
int  nav_reduire(NavReduit *r, const char *html, size_t n, const char *jeu);
void nav_reduit_liberer(NavReduit *r);

/* ISO-8859-1 / Windows-1252 -> UTF-8 ; résultat par cv_mem_malloc */
char *nav_latin(const char *s, size_t n, size_t *on);
int   nav_est_utf8(const char *s, size_t n);

#endif
