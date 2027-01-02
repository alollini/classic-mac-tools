/* nav_page.h - une page, de l'adresse à l'écran.
 *
 * Étapes : demande -> réduction -> styles -> mise en page -> images.
 * Le texte s'affiche dès qu'il est là ; les styles (0,7 s au plus d'attente)
 * et les images viennent ensuite. Seules les images proches de l'écran sont
 * demandées : les autres le seront en y arrivant.
 *
 * Une seule page est en mémoire : celle de l'onglet actif. nav_onglet_ecrire()
 * la pose sur le disque, nav_onglet_lire() la reprend sans rien redemander au
 * réseau. Aucune dépendance au Mac (le réseau et l'horloge sont fournis). */
#ifndef NAV_PAGE_H
#define NAV_PAGE_H
#include "nav_net.h"
#include "nav_mise.h"

unsigned long nav_ticks(void);           /* horloge, 1/60 s : fournie par l'application */
struct NavPage;
/* Fournie par l'application : le contenu affiché va disparaître (nouvelle : 1 ;
 * mêmes textes relus avec les styles : 0). Elle rend ses contrôles, note la page. */
void app_page_change(struct NavPage *p, int nouvelle);

/* Une image de la page : le fichier reçu, intact, et sa vue à l'écran */
typedef struct {
    unsigned char *b; size_t n;          /* cv_mem ; NULL : pas là */
    short type;                          /* CV_JPEG, CV_WEBP... */
    void *vue; short vl, vh;             /* image réduite à la taille d'affichage (nav_vue.c), NULL : à refaire */
    unsigned long age;                   /* dernière fois montrée : les plus anciennes vues sont rendues d'abord */
} NavPix;

enum { PG_VIDE = 0, PG_DEMANDE, PG_STYLES, PG_PRETE };
/* Ce que nav_page_pomper() annonce */
enum { NP_CONTENU = 1,                   /* nouvelle page, ou styles arrivés : tout est à remettre en page */
       NP_TAILLES = 2,                   /* une image a changé la mise en page */
       NP_IMAGE = 4,                     /* une image est là, à sa place prévue (voir image_venue) */
       NP_FICHIER = 8,                   /* ce n'est pas une page : à enregistrer (fichier, fichier_n, nom_fichier) */
       NP_ERREUR = 16,                   /* erreur : le message ; vers : l'adresse qui n'a pas répondu */
       NP_NOUVELLE = 32 };               /* avec NP_CONTENU : une autre page qu'avant */

#define NAV_REQ_IMG 4
typedef struct NavPage {
    char  url[NAV_URL * 2], titre[256];
    int   etat;
    char *html; size_t html_n;           /* page réduite */
    NavCss *css;
    NavDoc doc;
    NavPix *pix;                         /* une par image de doc */
    NavMise mise;
    long  defil;                         /* défilement, en pixels */
    /* chargement */
    char  vers[NAV_URL * 2];             /* adresse demandée (l'ancienne page reste affichée) */
    NavReq *page;
    NavReq *feuille[NAV_FEUILLES]; char *style[NAV_FEUILLES]; size_t style_n[NAV_FEUILLES]; int nf, montree;
    char  *interne_css; size_t interne_n;    /* <style> de la page */
    unsigned long t_styles;
    NavReq *img[NAV_REQ_IMG]; long img_no[NAV_REQ_IMG];
    long  image_venue;
    int   redirs, essai_http, recharge;
    char  suite[NAV_URL * 2]; unsigned long suite_t;   /* <meta refresh> */
    char  erreur[200];
    char *fichier; size_t fichier_n; char nom_fichier[128], type_fichier[80];
    size_t octets;                       /* images en mémoire */
    unsigned long change;                /* augmente à chaque changement du contenu : faut-il réécrire l'onglet ? */
    long  ff; unsigned long version;     /* page lue dans l'onglet ff de Firefox ; son numéro d'état */
    int   complete;                      /* visite complète : tout demander (espacelollini.com) */
    NavReq *extra[2]; char *extras; size_t extra_p;    /* polices et fonds du CSS, demandés puis oubliés */
} NavPage;

void nav_page_init(NavPage *p);
void nav_page_vider(NavPage *p);         /* tout rendre (la page disparaît) */
/* Va à une adresse ; corps : données POST (malloc, prises en charge) ou NULL ; origine : page d'où l'on vient */
void nav_page_aller(NavPage *p, const char *url, char *corps, const char *origine);
/* La même chose par Firefox : op « voir », « aller », « clic »... (nav_ff.h). vers : l'adresse à montrer
 * en attendant la vraie ; id -1, op « ouvrir » : un onglet à naître, p->ff dira son numéro ; relire : si c'est la même page, garder la place, les images, les champs */
void nav_page_ff(NavPage *p, long id, const char *op, const char *reste, char *corps, const char *vers, int relire);
void nav_page_arreter(NavPage *p);
int  nav_page_occupee(const NavPage *p);
/* Un pas ; hvue : hauteur visible. Renvoie des NP_ ; *bouge : 1 si le réseau avance */
int  nav_page_pomper(NavPage *p, int hvue, int *bouge);
/* Où on en est, UTF-8 : « Réception de www.esa.int, 45 Ko » */
void nav_page_etape(const NavPage *p, char *out, size_t cap);
/* Adresse absolue d'un lien, d'une image ou d'un formulaire de la page */
int  nav_page_lien(const NavPage *p, const char *ref, char *out, size_t cap);
/* Installe un texte HTML comme page (pages internes, erreurs) */
int  nav_page_poser(NavPage *p, const char *url, const char *html, size_t n, const char *jeu);

/* --- Onglet sur disque (nav_onglet.c) --- */
typedef struct { int (*io)(void *ctx, void *p, long n); void *ctx; } NavFlux;    /* 0 : fait */
int  nav_onglet_ecrire(const NavPage *p, const NavFlux *f);
int  nav_onglet_lire(NavPage *p, const NavFlux *f);
long nav_onglet_defil(const NavPage *p, unsigned char o[4]);     /* place et contenu du défilement, pour ne réécrire que lui */
int  nav_onglet_entete(const NavFlux *f, char *url, size_t cu, char *titre, size_t ct);

/* --- Pages internes et recherches d'images (nav_interne.c) --- */
char *nav_interne(const char *chemin, char *vers, size_t cap);   /* HTML (malloc), ou NULL ; vers : adresse à suivre à la place */
void  nav_recherche(const char *mots, char *url, size_t cap);    /* mots tapés dans le champ d'adresse */
char *nav_resultats(const char *url, const char *recu, size_t n, const char **jeu);  /* images de Flickr, Commons, NASA, ESA : planche ; FrogFind : liens directs ; flux RSS : liste d'articles ; sinon NULL */
extern const char *nav_page_avis;                                /* une phrase sur la page de recherche, ou NULL */
extern char nav_page_recherche[NAV_URL];                         /* réglage « moteur » : « ...?q= » */
#endif
