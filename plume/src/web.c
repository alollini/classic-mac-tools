/* web.c - onglet Web de Plume (voir web.h).
 *
 * Ce qu'on y lit, et par quel chemin :
 *  - Wikipédia (français, anglais, ou toute adresse xx.wikipedia.org) :
 *    d17 : article absent d'une langue -> le même titre dans l'autre
 *    (français <-> anglais) ; absent des deux -> recherche dans les deux ;
 *    sous chaque titre, le lien vers l'article dans l'autre langue.
 *    l'article est demandé à l'API (action=parse), pas à la page du site :
 *    le HTML de l'article seul, sans menus, scripts ni styles du site :
 *    moins d'octets à recevoir et à lire sur un G4. Absent : recherche.
 *  - RocketLaunch.Live : les 5 prochains lancements par son API libre (JSON
 *    de quelques Ko ; la page du site, elle, est faite en JavaScript).
 *  - Spaceflight Now : son flux RSS (les 10 derniers articles, texte entier
 *    compris), gardé en mémoire : la liste et chaque article s'ouvrent sans
 *    réseau. « Lire sur le site » charge la vraie page.
 *  - toute autre page https:// : son HTML lu en texte (web_doc.c).
 * Ni JavaScript, ni CSS, ni formulaires, ni cookies : ce que montrerait Lynx.
 * Une adresse http:// est demandée en https:// (Plume ne parle que TLS). Une
 * page longue est coupée en pages de 28 000 caractères (TextEdit : 32 000).
 *
 * Réseau : une demande à la fois pour l'onglet (gR), indépendante du chat
 * et de l'onglet Images, menée pas à pas depuis la boucle d'événements.
 * Historique : 16 pages (adresse, page, défilement), rechargées au Retour,
 * sauf Spaceflight Now (flux en mémoire).
 */
#include <Controls.h>
#include <ControlDefinitions.h>
#include <Menus.h>
#include <Events.h>
#include <string.h>
#include <stdlib.h>
#include "web.h"
#include "requete.h"
#include "images.h"
#include "texte.h"
#include "journal.h"
#include "cv_core.h"

#define MENU_SOURCES 203
enum { S_WIKI_FR = 1, S_WIKI_EN, S_RLL, S_SFN, S_ESPACE, S_FROG, NB_SOURCES = 6 };
enum { E_LIBRE = 0, E_WIKI, E_CHERCHE, E_CHERCHE2, E_RLL, E_FLUX, E_PAGE };

#define HOTE_RLL    "fdo.rocketlaunch.live"
#define CHEMIN_RLL  "/json/launches/next/5"
#define ACCUEIL_RLL "https://www.rocketlaunch.live/"
#define HOTE_SFN    "spaceflightnow.com"
#define ACCUEIL_SFN "https://spaceflightnow.com/"
#define ACCUEIL_ESPACE "https://www.espacelollini.com/"
#define ACCUEIL_FROG   "http://frogfind.com/"      /* FrogFind : en http seulement (fait pour les vieux Mac) */
#define VISITE_MAX  40                     /* espacelollini.com : fichiers demandés en plus du HTML */
#define FLUX_DUREE  (15UL * 60 * 60)       /* liste de Spaceflight Now : 15 min, puis relue */
#define REPONSE_MAX (6L * 1024 * 1024)     /* gros article de Wikipédia : 2 à 4 Mo de JSON */
#define HIST        16
#define REDIR_MAX   5
#define ADR         1024
#define PAGES_MAX   64

typedef struct { char *cible; int page; short defil; } Pas;

static ControlHandle gPop, gBtnRetour, gBtnAller;
static MenuHandle gMenu;
static WebRappels gRap;
static Requete gR;
static int     gEtape, gRedir;
static WebDoc  gDoc, gVue;                 /* document entier ; page montrée (barres comprises) */
static Boolean gDocWiki;                   /* images du document : titres de Commons */
static long    gDebut[PAGES_MAX];
static int     gNP, gPg;                   /* nombre de pages ; page montrée (0 : la première) */
static char    gCible[ADR];                /* demande en cours (adresse interne) */
static char    gIci[ADR];                  /* page montrée (adresse interne) */
static char    gHoteReq[96];               /* serveur de la demande en cours */
static char    gHoteWiki[64];              /* Wikipédia de la page montrée (liens « wiki: ») */
static char    gHoteDem[64];               /* Wikipédia de la demande en cours */
static char    gHote1[64];                 /* Wikipédia demandé d'abord (avant le repli) */
static Boolean gAutre;                     /* l'article est cherché dans l'autre langue */
static WebDoc  gRes;                       /* recherche : résultats de la première langue */
static char    gNote[200];                 /* devant la ligne d'état de la page suivante */
static char    gCherche[300];              /* titre ou mots demandés à Wikipédia */
static Pas     gHist[HIST];
static int     gNH;
static Boolean gRetour;                    /* la demande en cours vient de Retour */
static Pas     gDem;                       /* le pas repris par Retour (rendu si elle échoue) */
static char   *gFlux;                      /* flux RSS de Spaceflight Now */
static size_t  gFluxN;
static unsigned long gFluxT, gDernier;
static char    gFluxSuite[ADR];            /* à montrer quand le flux arrive */
static int     gPageAvant;                 /* Retour : page et défilement d'alors */
static short   gDefilAvant;
static Boolean gDocTout;                   /* images du document : toutes demandées (visite complète) */
/* 1.0d19 : visite complète d'espacelollini.com (feuilles de style, polices,
 * icône, images hors de la liste de l'onglet Images), une demande à la fois,
 * à côté de la page ; rien n'est gardé */
static Requete gRV;
static char   *gVis[VISITE_MAX];
static char    gVisGenre[VISITE_MAX];
static int     gVisN, gVisK, gVisFaits;
static WebDoc *gVisDoc;                    /* pendant la préparation : les images déjà prévues */
static const unsigned char VIDE[1] = { 0 };

static void router(const char *c0);

/* --- Petits outils ------------------------------------------------------- */

static void etat(const char *u8) { if (gRap.etat) gRap.etat(u8); }

static void nombre(char *d, unsigned long v)
{
    char t[12]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k) *d++ = t[--k];
    *d = 0;
}

static char minus(char c) { return (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); }

static void titre_bouton(ControlHandle b, const char *u8)
{
    unsigned char p[64];
    p[0] = (unsigned char)utf8_vers_mr(u8, strlen(u8), p + 1, 62);
    SetControlTitle(b, p);
}

static void copier(char *d, const char *s, size_t cap)
{
    size_t n = strlen(s);
    if (n >= cap) n = cap - 1;
    while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;   /* jamais au milieu d'un caractère */
    memcpy(d, s, n);
    d[n] = 0;
}

/* %XX pour un paramètre de l'API : tout sauf A-Z a-z 0-9 - _ . ~ (d : 3 x) */
static char *encoder(char *d, const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') *d++ = (char)c;
        else { *d++ = '%'; *d++ = hex[c >> 4]; *d++ = hex[c & 15]; }
    }
    *d = 0;
    return d;
}

/* Chemin d'une adresse tapée : octets non ASCII, blancs, « " < > \ ^ ` { | } »
 * en %XX ; le reste tel quel (déjà encodé, ou réservé) ; s'arrête au « # » */
static int encoder_chemin(char *d, size_t cap, const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t o = 0;
    for (; *s && *s != '#'; s++) {
        unsigned char c = (unsigned char)*s;
        if (o + 4 >= cap) return -1;
        if (c >= 0x80 || c <= ' ' || strchr("\"<>\\^`{|}", c)) { d[o++] = '%'; d[o++] = hex[c >> 4]; d[o++] = hex[c & 15]; }
        else d[o++] = (char)c;
    }
    d[o] = 0;
    return 0;
}

static int hexa(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = minus(c);
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* Paramètre ou titre d'adresse : %XX décodés ; plus : « + » et « _ » -> espace */
static void decoder(const char *s, const char *fin_car, int plus, char *o, size_t cap)
{
    size_t k = 0;
    for (; *s && !strchr(fin_car, *s) && k + 1 < cap; s++) {
        int a, b;
        if (*s == '%' && (a = hexa(s[1])) >= 0 && (b = hexa(s[2])) >= 0 && (a || b)) { o[k++] = (char)(a * 16 + b); s += 2; }
        else if (*s == '_' || (plus && *s == '+')) o[k++] = ' ';
        else o[k++] = *s;
    }
    o[k] = 0;
}

/* Adresse visible d'un article : https://hote/wiki/Titre_avec_soulignés */
static void adresse_wiki(char *d, const char *hote, const char *titre)
{
    size_t o;
    strcpy(d, "https://");
    strcat(d, hote);
    strcat(d, "/wiki/");
    o = strlen(d);
    for (; *titre && o + 4 < ADR; titre++) {
        if (*titre == ' ') d[o++] = '_';
        else if (*titre == '?' || *titre == '%' || *titre == '#') {
            static const char hex[] = "0123456789ABCDEF";
            d[o++] = '%'; d[o++] = hex[(unsigned char)*titre >> 4]; d[o++] = hex[*titre & 15];
        } else d[o++] = *titre;
    }
    d[o] = 0;
}

/* « https://hote:443/chemin?x#y » ou « http://hote:80/... » -> hote
 * (minuscules), chemin (« / » devant), *clair = 1 pour http */
static int decouper(const char *u, char *hote, size_t hc, char *chemin, size_t cc, int *clair)
{
    int h = !strncmp(u, "http://", 7);
    const char *p = u + (h ? 7 : 8), *f = p + strcspn(p, "/?#");
    size_t n = (size_t)(f - p), i;
    char *dp;
    if (!n || n >= hc) return -1;
    for (i = 0; i < n; i++) hote[i] = minus(p[i]);
    hote[n] = 0;
    if (strchr(hote, '@')) return -1;
    if ((dp = strchr(hote, ':')) != NULL) { if (strcmp(dp, h ? ":80" : ":443")) return -1; *dp = 0; }
    *clair = h;
    if (*f != '/') { if (cc < 2) return -1; strcpy(chemin, "/"); return encoder_chemin(chemin + 1, cc - 1, f); }
    return encoder_chemin(chemin, cc, f);
}

static Boolean meme_hote(const char *h, const char *nom)       /* « nom » ou « www.nom » */
{
    return !strcmp(h, nom) || (!strncmp(h, "www.", 4) && !strcmp(h + 4, nom));
}

/* « fr.wikipedia.org », « fr.m.wikipedia.org » (mobile, ramenée au site normal) */
static Boolean wikipedia(char *hote)
{
    size_t n = strlen(hote);
    char *m;
    if (n < 16 || strcmp(hote + n - 14, ".wikipedia.org") || !strncmp(hote, "www.", 4)) return false;
    if ((m = strstr(hote, ".m.wikipedia.org")) != NULL) memmove(m, m + 2, strlen(m + 2) + 1);
    return strchr(hote, '.') - hote <= 12;               /* un code de langue devant */
}

/* Adresse tapée sans https:// (« spaceflightnow.com/launch-schedule ») ? */
static Boolean domaine(const char *s)
{
    static const char tld[] = "|com|org|net|fr|eu|de|uk|it|es|ch|be|ca|us|io|gov|edu|int|info|live|space|jp|nl|se|";
    size_t n = strcspn(s, "/?#"), d, i;
    char t[12];
    if (strchr(s, ' ') || !n) return false;
    if (!strncmp(s, "www.", 4)) return true;
    for (d = n; d > 0 && s[d - 1] != '.'; d--) ;
    if (d < 2 || n - d < 2 || n - d > 6) return false;
    t[0] = '|';
    for (i = d; i < n; i++) t[1 + i - d] = minus(s[i]);
    t[1 + n - d] = '|';
    t[2 + n - d] = 0;
    return strstr(tld, t) != NULL;
}

static Boolean chemin_image(const char *c)
{
    static const char *const ext[] = { ".jpg", ".jpeg", ".png", ".gif", ".webp", ".tif", ".tiff" };
    size_t n = strcspn(c, "?#"), k;
    for (k = 0; k < 7; k++) {
        size_t l = strlen(ext[k]), i;
        if (n < l) continue;
        for (i = 0; i < l && minus(c[n - l + i]) == ext[k][i]; i++) ;
        if (i == l) return true;
    }
    return false;
}

static const char *hote_source(void)
{
    short s = GetControlValue(gPop);
    if (s == S_WIKI_FR) return "fr.wikipedia.org";
    if (s == S_WIKI_EN) return "en.wikipedia.org";
    return g_langue == LANGUE_EN ? "en.wikipedia.org" : "fr.wikipedia.org";
}

/* --- Historique ---------------------------------------------------------- */

static void pousser(const char *cible, int page, short defil)
{
    char *c = (char *)malloc(strlen(cible) + 1);
    if (!c) return;
    strcpy(c, cible);
    if (gNH == HIST) {                           /* le plus ancien s'en va */
        free(gHist[0].cible);
        memmove(gHist, gHist + 1, (HIST - 1) * sizeof(Pas));
        gNH--;
    }
    gHist[gNH].cible = c;
    gHist[gNH].page = page;
    gHist[gNH].defil = defil;
    gNH++;
}

/* Retour interrompu ou en échec : le pas repris retourne dans l'historique */
static void rendre_dem(void)
{
    if (!gDem.cible) return;
    if (gNH == HIST) { free(gHist[0].cible); memmove(gHist, gHist + 1, (HIST - 1) * sizeof(Pas)); gNH--; }
    gHist[gNH++] = gDem;
    gDem.cible = NULL;
}

/* --- Boutons ------------------------------------------------------------- */

static void activer(ControlHandle c, Boolean oui)
{
    if (oui == IsControlActive(c)) return;
    if (oui) ActivateControl(c); else DeactivateControl(c);
}

static void boutons_maj(void)
{
    titre_bouton(gBtnAller, gEtape != E_LIBRE ? L("Arrêter", "Stop") : L("Aller", "Go"));
    activer(gBtnRetour, gNH > 0 || gDem.cible != NULL);
}

void web_langue(void)
{
    static const char *const fr[NB_SOURCES] = { "Wikipédia (français)", "Wikipédia (anglais)",
                                                "RocketLaunch.Live", "Spaceflight Now", "Espace Lollini",
                                                "FrogFind (recherche)" };
    static const char *const en[NB_SOURCES] = { "Wikipedia (French)", "Wikipedia (English)",
                                                "RocketLaunch.Live", "Spaceflight Now", "Espace Lollini",
                                                "FrogFind (search)" };
    unsigned char p[64];
    int k;
    for (k = 0; k < NB_SOURCES; k++) {
        const char *u = L(fr[k], en[k]);
        p[0] = (unsigned char)utf8_vers_mr(u, strlen(u), p + 1, 62);
        SetMenuItemText(gMenu, (short)(k + 1), p);
    }
    titre_bouton(gBtnRetour, L("Retour", "Back"));
    boutons_maj();
}

void web_creer(WindowPtr fen, ControlHandle panneau, const WebRappels *r)
{
    Rect zero = { 0, 0, 20, 20 };
    Boolean oui = true;
    int k;
    gRap = *r;
    gMenu = NewMenu(MENU_SOURCES, VIDE);
    for (k = 0; k < NB_SOURCES; k++) AppendMenu(gMenu, (ConstStr255Param)"\001x");   /* textes posés ensuite */
    InsertMenu(gMenu, -1);                       /* liste déroulante, hors barre des menus */
    gPop = NewControl(fen, &zero, VIDE, true, popupTitleLeftJust, MENU_SOURCES, 0, kControlPopupButtonProc, 0);
    gBtnRetour = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    gBtnAller = NewControl(fen, &zero, VIDE, true, 0, 0, 1, kControlPushButtonProc, 0);
    SetControlData(gBtnAller, kControlEntireControl, kControlPushButtonDefaultTag, sizeof oui, (Ptr)&oui);
    EmbedControl(gPop, panneau);
    EmbedControl(gBtnRetour, panneau);
    EmbedControl(gBtnAller, panneau);
    web_init(&gDoc);
    web_init(&gVue);
    web_init(&gRes);
    web_langue();
    SetControlValue(gPop, g_langue == LANGUE_EN ? S_WIKI_EN : S_WIKI_FR);
}

void web_placer(const Rect *c)
{
    MoveControl(gPop, c->left, c->top);                         SizeControl(gPop, WEB_LARG_GAUCHE, 20);
    MoveControl(gBtnRetour, c->right - WEB_LARG_DROITE, c->top); SizeControl(gBtnRetour, 72, 20);
    MoveControl(gBtnAller, c->right - 76, c->top);               SizeControl(gBtnAller, 76, 20);
}

/* --- Montrer une page ---------------------------------------------------- */

/* « Page 2 sur 5 : ‹ Précédente  Suivante › » */
static void nav(WebDoc *v)
{
    char m[80], c[16];
    strcpy(m, "Page ");
    nombre(m + strlen(m), (unsigned long)gPg + 1);
    strcat(m, L(" sur ", " of "));
    nombre(m + strlen(m), (unsigned long)gNP);
    strcat(m, " :");
    web_texte(v, m, ST_AVIS);
    if (gPg > 0) {
        strcpy(c, "page:"); nombre(c + 5, (unsigned long)gPg);
        web_lien_texte(v, L("\xE2\x80\xB9 Précédente", "\xE2\x80\xB9 Previous"), c);
    }
    if (gPg + 1 < gNP) {
        strcpy(c, "page:"); nombre(c + 5, (unsigned long)gPg + 2);
        web_lien_texte(v, L("Suivante \xE2\x80\xBA", "Next \xE2\x80\xBA"), c);
    }
}

static void montrer_page(short defil)
{
    long a = gDebut[gPg], b = gPg + 1 < gNP ? gDebut[gPg + 1] : web_fin_page(&gDoc, a);
    web_liberer(&gVue);
    web_init(&gVue);
    if (gNP > 1) { nav(&gVue); web_ligne(&gVue, 2); }
    web_ajouter(&gVue, &gDoc, a, b);
    if (gNP > 1) { web_ligne(&gVue, 2); nav(&gVue); }
    if (gRap.afficher) gRap.afficher(&gVue, defil);
}

/* Images du document vers l'onglet Images */
static void passer_images(const char *nom)
{
    static const char *g[300], *p[300];
    static long l[300];
    int i, n = gDoc.ni > 300 ? 300 : (int)gDoc.ni;
    for (i = 0; i < n; i++) {
        g[i] = gDoc.pool + gDoc.img[i].grand;
        p[i] = gDoc.pool + gDoc.img[i].petit;
        l[i] = gDoc.img[i].larg;
    }
    /* 1.0d19 : seules les images assez grandes vont à l'onglet Images */
    if (n) img_page(nom, (gDocWiki ? IMG_WIKI : 0) | IMG_FILTRE | (gDocTout ? IMG_TOUT : 0), g, p, l, n);
}

/* Nouveau document prêt (d est repris, pas copié) : il devient la page montrée */
static void installer(WebDoc *d, Boolean wiki, const char *cible, const char *visible,
                      const char *hote_wiki, int source)
{
    long a;
    char m[300];
    req_liberer(&gR);
    gEtape = E_LIBRE;
    if (!d->n) {
        web_liberer(d);
        rendre_dem();
        gRetour = false;
        etat(L("Page vide : rien à montrer (le site fait peut-être tout en JavaScript).",
               "Empty page: nothing to show (the site may build everything with JavaScript)."));
        boutons_maj();
        return;
    }
    if (!gRetour && gIci[0] && strcmp(gIci, cible))
        pousser(gIci, gPg, gRap.defil ? gRap.defil() : 0);
    free(gDem.cible);
    gDem.cible = NULL;
    web_liberer(&gDoc);
    gDoc = *d;
    gDocWiki = wiki;
    gNP = 0;
    for (a = 0; a < gDoc.n && gNP < PAGES_MAX; a = web_fin_page(&gDoc, a)) gDebut[gNP++] = a;
    if (!gNP) { gDebut[0] = 0; gNP = 1; }
    gPg = gRetour && gPageAvant > 0 && gPageAvant < gNP ? gPageAvant : 0;
    copier(gIci, cible, sizeof gIci);
    if (hote_wiki) copier(gHoteWiki, hote_wiki, sizeof gHoteWiki);
    if (source) SetControlValue(gPop, source);
    montrer_page(gRetour ? gDefilAvant : 0);   /* Retour : là où l'on en était */
    if (gRap.adresse) gRap.adresse(visible);
    passer_images(gDoc.titre[0] ? gDoc.titre : visible);
    m[0] = 0;
    if (gNote[0]) { strcpy(m, gNote); strcat(m, " "); gNote[0] = 0; }
    if (gDoc.titre[0]) { strcat(m, "\xC2\xAB "); strncat(m, gDoc.titre, 120); strcat(m, " \xC2\xBB"); }
    else strncat(m, visible, 120);
    if (!strncmp(cible, "http://", 7)) strcat(m, L(" (liaison non chiffrée)", " (unencrypted link)"));
    if (gNP > 1) {
        strcat(m, L(" \xE2\x80\x94 ", " \xE2\x80\x94 "));
        nombre(m + strlen(m), (unsigned long)gNP);
        strcat(m, L(" pages (liens en haut et en bas)", " pages (links at the top and bottom)"));
    }
    if (gDoc.ni) {
        strcat(m, L(" \xE2\x80\x94 ", " \xE2\x80\x94 "));
        nombre(m + strlen(m), (unsigned long)gDoc.ni);
        strcat(m, gDoc.ni > 1 ? L(" images pour l'onglet Images (les petites écartées)",
                                  " images for the Images tab (small ones left out)")
                              : L(" image pour l'onglet Images", " image for the Images tab"));
    }
    strcat(m, ".");
    etat(m);
    gRetour = false;
    boutons_maj();
    journal("Web : page affichée.");
}

/* Page d'accueil (aucune page encore) : quoi taper, et trois départs */
void web_accueil(void)
{
    if (gIci[0] || gEtape != E_LIBRE) return;
    web_liberer(&gVue);
    web_init(&gVue);
    web_texte(&gVue, "Web", ST_GRAND);
    web_ligne(&gVue, 2);
    web_texte(&gVue, L("Tapez en haut un titre d'article (« Falcon 9 »), des mots à chercher ou une adresse "
                       "(https:// ou http://), puis Aller. Les images de la page assez grandes pour être utiles "
                       "vont dans l'onglet Images.",
                       "Type an article title at the top (“Falcon 9”), words to search for or an address "
                       "(https:// or http://), then Go. The page's images that are large enough to be useful "
                       "go to the Images tab."), ST_TEXTE);
    web_ligne(&gVue, 2);
    web_texte(&gVue, L("Pour commencer :", "To start:"), ST_GRAS);
    web_ligne(&gVue, 1);
    web_texte(&gVue, "\xE2\x80\xA2 ", ST_TEXTE);
    web_lien_texte(&gVue, L("Wikipédia en français", "English Wikipedia"),
                   L("https://fr.wikipedia.org/", "https://en.wikipedia.org/"));
    web_ligne(&gVue, 1);
    web_texte(&gVue, "\xE2\x80\xA2 ", ST_TEXTE);
    web_lien_texte(&gVue, L("Prochains lancements (RocketLaunch.Live)", "Upcoming launches (RocketLaunch.Live)"), ACCUEIL_RLL);
    web_ligne(&gVue, 1);
    web_texte(&gVue, "\xE2\x80\xA2 ", ST_TEXTE);
    web_lien_texte(&gVue, L("Derniers articles de Spaceflight Now", "Latest Spaceflight Now articles"), "sfn:liste");
    web_ligne(&gVue, 1);
    web_texte(&gVue, "\xE2\x80\xA2 ", ST_TEXTE);
    web_lien_texte(&gVue, L("Espace Lollini (astrophilatélie)", "Espace Lollini (space stamps)"), ACCUEIL_ESPACE);
    web_ligne(&gVue, 1);
    web_texte(&gVue, "\xE2\x80\xA2 ", ST_TEXTE);
    web_lien_texte(&gVue, L("FrogFind, le moteur de recherche d'Action Retro pour les vieux ordinateurs",
                            "FrogFind, Action Retro's search engine for vintage computers"), ACCUEIL_FROG);
    web_ligne(&gVue, 2);
    web_texte(&gVue, L("Lu comme le ferait Lynx : texte, liens et images, sans JavaScript ni formulaires. "
                       "Cmd-flèche gauche : page précédente. Espace : descendre d'un écran. Cmd-point : arrêter.",
                       "Read as Lynx would: text, links and images, without JavaScript or forms. "
                       "Cmd-left arrow: previous page. Space: down one screen. Cmd-period: stop."), ST_AVIS);
    if (gRap.afficher) gRap.afficher(&gVue, 0);
}

/* Page montrée de nouveau, au même endroit (autre taille de texte) */
void web_remontrer(void)
{
    if (gRap.afficher && gVue.n) gRap.afficher(&gVue, gRap.defil ? gRap.defil() : 0);
}

/* --- Échecs -------------------------------------------------------------- */

static void echec(const char *u8)
{
    req_liberer(&gR);
    gEtape = E_LIBRE;
    rendre_dem();
    gRetour = false;
    etat(u8);
    boutons_maj();
}

static void echec_reseau(void)
{
    char m[300];
    if (gR.err_tls == kMacTLS_ErrCertificate) {
        strcpy(m, L("Certificat de ", "Certificate of "));
        strncat(m, gHoteReq, 80);
        strcat(m, L(" non reconnu : son autorité n'est pas parmi les 29 que Plume connaît "
                    "(ou l'horloge du Mac est fausse).",
                    " not recognized: its authority is not among the 29 Plume knows "
                    "(or the Mac's clock is wrong)."));
    } else {
        strncpy(m, gHoteReq, 80);
        m[80] = 0;
        strcat(m, " : ");
        mr_vers_utf8(gR.erreur, strlen((const char *)gR.erreur), m + strlen(m), sizeof m - strlen(m));
    }
    echec(m);
}

static void echec_http(void)
{
    char m[300];
    int s = gR.statut;
    strncpy(m, gHoteReq, 80);
    m[80] = 0;
    strcat(m, L(" a répondu HTTP ", " replied HTTP "));
    nombre(m + strlen(m), (unsigned long)s);
    strcat(m, s == 404 || s == 410 ? L(" (page introuvable).", " (page not found).") :
              s == 403 ? L(" (accès refusé : le site bloque peut-être les navigateurs sans JavaScript).",
                           " (access refused: the site may block browsers without JavaScript).") :
              s == 429 ? L(" (trop de demandes : réessayez dans une minute).", " (too many requests: try again in a minute).") :
              s >= 500 ? L(" (serveur en difficulté : réessayez plus tard).", " (server trouble: try again later).") : ".");
    echec(m);
}

/* --- Visite complète (1.0d19) --------------------------------------------
 * Le serveur d'espacelollini.com sépare les lecteurs des robots : un
 * navigateur demande aussi les feuilles de style, les polices et les images.
 * Plume fait de même pour ce site : les images de la liste passent par
 * l'onglet Images (IMG_TOUT), le reste est demandé ici, puis oublié. */
static void visite_arreter(void)
{
    int k;
    req_liberer(&gRV);
    for (k = 0; k < gVisN; k++) { free(gVis[k]); gVis[k] = NULL; }
    gVisN = gVisK = gVisFaits = 0;
}

static void visite_ajout(void *ctx, char genre, const char *url)
{
    int k;
    char *c;
    (void)ctx;
    if (gVisN >= VISITE_MAX) return;
    if (genre == 'g' && gVisDoc) {                /* déjà dans la liste de l'onglet Images : demandée par lui */
        long i;
        for (i = 0; i < gVisDoc->ni; i++)
            if (!strcmp(gVisDoc->pool + gVisDoc->img[i].petit, url) || !strcmp(gVisDoc->pool + gVisDoc->img[i].grand, url))
                return;
    }
    for (k = 0; k < gVisN; k++) if (!strcmp(gVis[k], url)) return;     /* une fois chacune */
    c = (char *)malloc(strlen(url) + 1);
    if (!c) return;
    strcpy(c, url);
    k = gVisN;
    if (genre == 'c') {                           /* feuilles de style d'abord, comme un navigateur, */
        int j, debut = gVisK + (gRV.etat != REQ_LIBRE ? 1 : 0);    /* jamais devant celle en cours */
        for (k = debut; k < gVisN && gVisGenre[k] == 'c'; k++) ;
        for (j = gVisN; j > k; j--) { gVis[j] = gVis[j - 1]; gVisGenre[j] = gVisGenre[j - 1]; }
    }
    gVis[k] = c;
    gVisGenre[k] = genre;
    gVisN++;
}

static void visite_preparer(const char *html, size_t n, const char *base, WebDoc *d)
{
    visite_arreter();
    gVisDoc = d;
    web_ressources(html, n, base, visite_ajout, NULL);
    gVisDoc = NULL;
    if (gVisN) journal_n("Web : visite complète, fichiers à demander :", (long)gVisN);
}

static void visite_tache(void)
{
    EtatReq e;
    if (gVisK >= gVisN) return;
    if (gRV.etat == REQ_LIBRE) {                  /* la suivante */
        char h[96], ch[ADR + 256];
        int cl;
        while (gVisK < gVisN && decouper(gVis[gVisK], h, sizeof h, ch, sizeof ch, &cl)) gVisK++;
        if (gVisK >= gVisN) return;
        req_demarrer_http(&gRV, h, ch, cl);
        gRV.max = 4L * 1024 * 1024;
        return;
    }
    e = req_pomper(&gRV);
    if (e == REQ_EN_COURS) return;
    if (e == REQ_FINIE && gRV.statut == 200 && gVisGenre[gVisK] == 'c')
        web_css(gRV.corps, gRV.corps_n, gVis[gVisK], visite_ajout, NULL);   /* polices, images de fond */
    gVisFaits++;
    req_liberer(&gRV);
    if (++gVisK >= gVisN) {
        journal_n("Web : visite complète faite, fichiers demandés :", (long)gVisFaits);
        visite_arreter();
    }
}

/* --- Demandes ------------------------------------------------------------ */

static void lancer_c(const char *hote, const char *chemin, int etape, int clair)
{
    copier(gHoteReq, hote, sizeof gHoteReq);
    req_demarrer_http(&gR, hote, chemin, clair); /* un échec immédiat est vu par web_tache */
    gR.max = REPONSE_MAX;
    gEtape = etape;
    gDernier = 0;
    boutons_maj();
}

static void lancer(const char *hote, const char *chemin, int etape) { lancer_c(hote, chemin, etape, 0); }

/* fr <-> en (une autre langue : l'anglais) */
static const char *hote_autre(const char *h) { return !strcmp(h, "en.wikipedia.org") ? "fr.wikipedia.org" : "en.wikipedia.org"; }
static const char *code_autre(const char *h) { return hote_autre(h)[0] == 'e' ? "en" : "fr"; }
static const char *nom_wiki(const char *h)
{
    return !strcmp(h, "fr.wikipedia.org") ? L("Wikipédia en français", "French Wikipedia") :
           !strcmp(h, "en.wikipedia.org") ? L("Wikipédia en anglais", "English Wikipedia") : h;
}

static void lancer_recherche(const char *hote, int etape)
{
    char *ch = (char *)malloc(300 + 3 * strlen(gCherche));
    if (!ch) { echec(L("Mémoire insuffisante.", "Not enough memory.")); return; }
    strcpy(ch, "/w/api.php?action=query&format=json&formatversion=2&list=search&srlimit=20&srprop=snippet&srsearch=");
    encoder(ch + strlen(ch), gCherche);
    lancer(hote, ch, etape);
    free(ch);
}

/* Recherche dans hote, puis dans l'autre langue (fin_cherche, fin_cherche2) */
static void chercher_wiki(const char *hote, const char *mots)
{
    char h[64];
    copier(h, hote, sizeof h);                   /* hote ou mots peuvent être gHoteDem, gCherche */
    if (mots != gCherche) copier(gCherche, mots, sizeof gCherche);
    copier(gHoteDem, h, sizeof gHoteDem);
    strcpy(gCible, "https://");
    strcat(gCible, h);
    strcat(gCible, "/w/index.php?search=");
    encoder(gCible + strlen(gCible), gCherche);
    lancer_recherche(h, E_CHERCHE);
}

static void article_wiki(const char *hote, const char *titre)
{
    char *ch = (char *)malloc(400 + 3 * strlen(titre));
    char h[64];
    if (!ch) { echec(L("Mémoire insuffisante.", "Not enough memory.")); return; }
    copier(h, hote, sizeof h);
    if (titre != gCherche) copier(gCherche, titre, sizeof gCherche);
    copier(gHoteDem, h, sizeof gHoteDem);
    adresse_wiki(gCible, h, gCherche);
    strcpy(ch, "/w/api.php?action=parse&format=json&formatversion=2&redirects=1&prop=text%7Clanglinks"
               "&disableeditsection=1&disablelimitreport=1&disabletoc=1&page=");
    encoder(ch + strlen(ch), gCherche);
    lancer(h, ch, E_WIKI);
    free(ch);
}

static Boolean flux_frais(void) { return gFlux && TickCount() - gFluxT < FLUX_DUREE; }

static void montrer_liste(void)
{
    WebDoc d;
    web_init(&d);
    if (web_rss_liste(&d, gFlux, gFluxN, "Spaceflight Now")) {
        web_liberer(&d);
        echec(L("Flux de Spaceflight Now illisible.", "Unreadable Spaceflight Now feed."));
        return;
    }
    web_ligne(&d, 2);
    web_texte(&d, L("Les 10 derniers articles, par le flux RSS de spaceflightnow.com.",
                    "The latest 10 articles, from the spaceflightnow.com RSS feed."), ST_AVIS);
    installer(&d, false, "sfn:liste", ACCUEIL_SFN, NULL, S_SFN);
}

static void montrer_article(int k, const char *cible)
{
    WebDoc d;
    web_init(&d);
    if (web_rss_article(&d, gFlux, gFluxN, k)) { web_liberer(&d); router(cible + 4); return; }
    installer(&d, false, cible, cible + 4, NULL, S_SFN);
}

static void lire_flux(const char *suite)
{
    copier(gFluxSuite, suite, sizeof gFluxSuite);
    strcpy(gCible, "sfn:liste");
    lancer(HOTE_SFN, "/feed/", E_FLUX);
}

/* Où aller pour cette adresse (interne ou tapée), et comment */
static void router(const char *c0)
{
    char c[ADR], hote[96], ch[ADR + 256];
    size_t n;
    int clair = 0;
    copier(c, c0, sizeof c);
    while (c[0] == ' ') memmove(c, c + 1, strlen(c));
    n = strlen(c);
    while (n && c[n - 1] == ' ') c[--n] = 0;
    if (!n) { echec(L("Adresse vide.", "Empty address.")); return; }

    if (!strncmp(c, "sfn:", 4)) {                /* Spaceflight Now : flux en mémoire */
        if (!strcmp(c + 4, "liste")) { if (flux_frais()) montrer_liste(); else lire_flux(c); return; }
        if (c[4] >= '0' && c[4] <= '9' && c[5] >= '0' && c[5] <= '9' && !c[6]) {
            char u[ADR];
            strcpy(u, "sfn:");
            if (gFlux && !web_rss_lien(gFlux, gFluxN, (c[4] - '0') * 10 + (c[5] - '0'), u + 4, sizeof u - 4)) router(u);
            else router("sfn:liste");
            return;
        }
        if (!strncmp(c + 4, "https://", 8)) {
            int k = gFlux ? web_rss_trouver(gFlux, gFluxN, c + 4) : -1;
            if (k >= 0) montrer_article(k, c); else router(c + 4);   /* plus dans le flux : la vraie page */
            return;
        }
        echec(L("Lien illisible.", "Unreadable link."));
        return;
    }
    if (!strncmp(c, "wiki:", 5)) {               /* lien d'un article : même Wikipédia */
        char t[300];
        copier(t, c + 5, sizeof t);
        t[strcspn(t, "#")] = 0;
        article_wiki(gHoteWiki[0] ? gHoteWiki : hote_source(), t);
        return;
    }
    /* 1.0d19 : http:// gardé tel quel (FrogFind, sites anciens) ; https:// sinon */
    if (strncmp(c, "https://", 8) && strncmp(c, "http://", 7)) {
        if (!strstr(c, "://") && domaine(c) && strlen(c) + 8 < sizeof c) {
            memmove(c + 8, c, strlen(c) + 1); memcpy(c, "https://", 8);
        } else if (strstr(c, "://")) {
            echec(L("Seules les adresses https:// et http:// sont lues.", "Only https:// and http:// addresses can be read."));
            return;
        } else if (GetControlValue(gPop) == S_FROG) {     /* des mots, FrogFind choisi : sa recherche */
            char *u = (char *)malloc(40 + 3 * strlen(c));
            if (!u) { echec(L("Mémoire insuffisante.", "Not enough memory.")); return; }
            strcpy(u, ACCUEIL_FROG "?q=");
            encoder(u + strlen(u), c);
            if (strlen(u) < ADR) router(u); else echec(L("Recherche trop longue.", "Search too long."));
            free(u);
            return;
        } else { article_wiki(hote_source(), c); return; }   /* des mots : un article, sinon une recherche */
    }
    if (decouper(c, hote, sizeof hote, ch, sizeof ch, &clair)) { echec(L("Adresse illisible.", "Unreadable address.")); return; }
    if (meme_hote(hote, "frogfind.com") && !clair) {     /* FrogFind : son certificat https ne vaut rien ; */
        clair = 1;                                       /* le site est fait pour être lu en http */
        memmove(c + 7, c + 8, strlen(c + 8) + 1);
        memcpy(c, "http://", 7);
    }

    if (wikipedia(hote)) {
        char t[300];
        if (!strncmp(ch, "/wiki/", 6)) { decoder(c + (strstr(c, "/wiki/") - c) + 6, "?#", 0, t, sizeof t); article_wiki(hote, t); return; }
        if (!strncmp(ch, "/w/index.php?", 13)) {
            const char *q = strstr(c, "search=");
            if (q) { decoder(q + 7, "&#", 1, t, sizeof t); chercher_wiki(hote, t); return; }
            if ((q = strstr(c, "title=")) != NULL) { decoder(q + 6, "&#", 1, t, sizeof t); article_wiki(hote, t); return; }
        }
        if (!strcmp(ch, "/")) {
            if (!strcmp(hote, "fr.wikipedia.org")) { article_wiki(hote, "Wikipédia:Accueil principal"); return; }
            if (!strcmp(hote, "en.wikipedia.org")) { article_wiki(hote, "Main Page"); return; }
        }
    }
    if ((meme_hote(hote, "rocketlaunch.live") || !strcmp(hote, HOTE_RLL)) && !strcmp(ch, "/")) {
        strcpy(gCible, ACCUEIL_RLL);
        lancer(HOTE_RLL, CHEMIN_RLL, E_RLL);
        return;
    }
    if (meme_hote(hote, HOTE_SFN) && (!strcmp(ch, "/") || !strcmp(ch, "/feed/"))) { router("sfn:liste"); return; }
    if (chemin_image(ch)) {                      /* une image : à l'onglet Images */
        const char *g[1];
        g[0] = c;
        img_page(c + (clair ? 7 : 8), 0, g, NULL, NULL, 1);   /* image demandée : jamais écartée */
        req_liberer(&gR);
        gEtape = E_LIBRE;
        rendre_dem();
        gRetour = false;
        boutons_maj();
        if (gRap.images) gRap.images();
        return;
    }
    copier(gCible, c, sizeof gCible);
    lancer_c(hote, ch, E_PAGE, clair);
}

/* Nouvelle demande (clic, Aller, Retour) : la précédente est abandonnée */
static void demander(const char *cible, Boolean retour)
{
    visite_arreter();                            /* la visite de la page précédente s'arrête */
    gDocTout = false;
    req_liberer(&gR);
    gEtape = E_LIBRE;
    if (!retour) rendre_dem();                   /* un Retour interrompu par un clic : rendu */
    gRetour = retour;
    gRedir = 0;
    gAutre = false;
    gNote[0] = 0;
    router(cible);
    boutons_maj();
}

/* --- Réponses ------------------------------------------------------------ */

static void fin_wiki(void)
{
    WebDoc d;
    int manque = 0;
    char v[ADR], h[64];
    if (gR.statut != 200) { echec_http(); return; }
    web_init(&d);
    if (web_wiki_article(&d, gR.corps, gR.corps_n, &manque, code_autre(gHoteDem))) {
        web_liberer(&d);
        req_liberer(&gR);
        if (manque && !gAutre) {                 /* absent : le même titre dans l'autre langue */
            copier(gHote1, gHoteDem, sizeof gHote1);
            gAutre = true;
            article_wiki(hote_autre(gHote1), gCherche);
        } else if (manque) chercher_wiki(gHote1, gCherche);   /* absent des deux : recherche dans les deux */
        else echec(L("Réponse illisible de Wikipédia.", "Unreadable reply from Wikipedia."));
        return;
    }
    copier(h, gHoteDem, sizeof h);
    adresse_wiki(v, h, d.titre[0] ? d.titre : gCherche);    /* titre réel (redirection suivie) */
    if (gAutre) {
        strcpy(gNote, L("Pas d'article de ce nom sur ", "No article of that name on "));
        strcat(gNote, nom_wiki(gHote1));
        strcat(gNote, " :");
    }
    /* la liste garde le Wikipédia choisi ; elle n'y revient que depuis RocketLaunch.Live ou Spaceflight Now */
    installer(&d, true, v, v, h, GetControlValue(gPop) < S_RLL ? 0 :
              !strcmp(h, "fr.wikipedia.org") ? S_WIKI_FR : !strcmp(h, "en.wikipedia.org") ? S_WIKI_EN : 0);
}

static void fin_cherche(void)
{
    if (gR.statut != 200) { echec_http(); return; }
    web_liberer(&gRes);
    web_init(&gRes);
    if (web_wiki_resultats(&gRes, gR.corps, gR.corps_n, gCherche, NULL, nom_wiki(gHoteDem))) {
        web_liberer(&gRes);
        echec(L("Réponse illisible de Wikipédia.", "Unreadable reply from Wikipedia."));
        return;
    }
    req_liberer(&gR);
    lancer_recherche(hote_autre(gHoteDem), E_CHERCHE2);   /* puis l'autre langue */
}

/* Résultats de l'autre langue à la suite ; s'ils manquent (réseau, erreur),
 * la première liste est montrée seule */
static void fin_cherche2(void)
{
    WebDoc d;
    char v[ADR], h[64];
    const char *a = hote_autre(gHoteDem);
    if (gR.etat == REQ_FINIE && gR.statut == 200)
        web_wiki_resultats(&gRes, gR.corps, gR.corps_n, gCherche, a, nom_wiki(a));
    d = gRes;                                    /* repris par installer */
    web_init(&gRes);
    copier(v, gCible, sizeof v);
    copier(h, gHoteDem, sizeof h);
    installer(&d, false, v, v, h, 0);
}

static void fin_rll(void)
{
    WebDoc d;
    if (gR.statut != 200) { echec_http(); return; }
    web_init(&d);
    if (web_rll(&d, gR.corps, gR.corps_n)) {
        web_liberer(&d);
        echec(L("Réponse illisible de RocketLaunch.Live.", "Unreadable reply from RocketLaunch.Live."));
        return;
    }
    installer(&d, false, ACCUEIL_RLL, ACCUEIL_RLL, NULL, S_RLL);
}

static void fin_flux(void)
{
    char s[ADR];
    if (gR.statut != 200) { echec_http(); return; }
    if (web_rss_nombre(gR.corps, gR.corps_n) == 0) {
        echec(L("Flux de Spaceflight Now illisible.", "Unreadable Spaceflight Now feed."));
        return;
    }
    cv_mem_free(gFlux);
    gFlux = (char *)cv_mem_malloc(gR.corps_n + 1);
    if (!gFlux) { gFluxN = 0; echec(L("Mémoire insuffisante.", "Not enough memory.")); return; }
    memcpy(gFlux, gR.corps, gR.corps_n + 1);
    gFluxN = gR.corps_n;
    gFluxT = TickCount();
    req_liberer(&gR);
    gEtape = E_LIBRE;
    copier(s, gFluxSuite, sizeof s);
    if (!strcmp(s, "sfn:liste")) montrer_liste();   /* directement : jamais de boucle sur le flux */
    else router(s);
}

static void fin_page(void)
{
    int st = gR.statut;
    char ct[96], v[ADR];
    WebDoc d;
    if (st == 301 || st == 302 || st == 303 || st == 307 || st == 308) {
        char loc[ADR], abs[ADR];
        if (req_entete(&gR, "location", loc, sizeof loc) || web_absolu(gCible, loc, strlen(loc), abs, sizeof abs)) {
            echec(L("Redirection illisible.", "Unreadable redirection."));
            return;
        }
        if (++gRedir > REDIR_MAX) { echec(L("Trop de redirections.", "Too many redirections.")); return; }
        req_liberer(&gR);
        gEtape = E_LIBRE;
        router(abs);                             /* peut mener à Wikipédia, à une image... */
        return;
    }
    if (st != 200) { echec_http(); return; }
    if (req_entete(&gR, "content-type", ct, sizeof ct)) ct[0] = 0;
    {   size_t i; for (i = 0; ct[i]; i++) ct[i] = minus(ct[i]); }
    copier(v, gCible, sizeof v);
    if (!strncmp(ct, "image/", 6)) {             /* image sans extension dans l'adresse */
        const char *g[1];
        g[0] = v;
        req_liberer(&gR);
        img_page(v + (strncmp(v, "http://", 7) ? 8 : 7), 0, g, NULL, NULL, 1);
        gEtape = E_LIBRE;
        rendre_dem();
        gRetour = false;
        boutons_maj();
        if (gRap.images) gRap.images();
        return;
    }
    web_init(&d);
    if (!ct[0] || strstr(ct, "html") || strstr(ct, "xml")) {
        if (web_html(&d, gR.corps, gR.corps_n, v, WEB_PAGE)) {
            web_liberer(&d);
            echec(L("Mémoire insuffisante pour lire la page.", "Not enough memory to read the page."));
            return;
        }
    } else if (!strncmp(ct, "text/", 5)) {       /* texte brut : lignes gardées */
        d.pre = 1;
        web_texte(&d, gR.corps, ST_CODE);
        d.pre = 0;
    } else {
        char m[200];
        web_liberer(&d);
        strcpy(m, L("Ce n'est pas une page web (", "This is not a web page ("));
        strncat(m, ct, 60);
        strcat(m, L(") : Plume ne sait pas l'afficher.", "): Plume cannot show it."));
        echec(m);
        return;
    }
    {   /* 1.0d19 : la liste des sites suit la page ; espacelollini.com : visite complète */
        char h[96], c2[ADR + 256];
        int cl, src = 0;
        if (!decouper(v, h, sizeof h, c2, sizeof c2, &cl)) {
            if (meme_hote(h, "frogfind.com")) src = S_FROG;
            else if (meme_hote(h, "espacelollini.com")) {
                src = S_ESPACE;
                if (!ct[0] || strstr(ct, "html")) { gDocTout = true; visite_preparer(gR.corps, gR.corps_n, v, &d); }
            }
        }
        installer(&d, false, v, v, NULL, src);
    }
}

/* --- Boucle -------------------------------------------------------------- */

static void avancement(void)
{
    unsigned long s = TickCount() / 60;
    char m[200];
    if (s == gDernier) return;
    gDernier = s;
    strncpy(m, gHoteReq, 80);
    m[80] = 0;
    strcat(m, " : ");
    if (gR.recu_n > 2048) {
        strcat(m, L("réception ", "receiving "));
        nombre(m + strlen(m), (unsigned long)(gR.recu_n / 1024));
        strcat(m, L(" Ko", " KB"));
    } else if (gR.etape) strncat(m, gR.etape, 60);
    strcat(m, L("… (Cmd-point : arrêter)", "… (Cmd-period: stop)"));
    etat(m);
}

void web_tache(void)
{
    EtatReq e;
    visite_tache();
    if (gEtape == E_LIBRE) return;
    e = req_pomper(&gR);
    if (e == REQ_EN_COURS) { avancement(); return; }
    if (e != REQ_FINIE) { if (gEtape == E_CHERCHE2) fin_cherche2(); else echec_reseau(); return; }
    switch (gEtape) {
    case E_WIKI:    fin_wiki(); break;
    case E_CHERCHE: fin_cherche(); break;
    case E_CHERCHE2: fin_cherche2(); break;
    case E_RLL:     fin_rll(); break;
    case E_FLUX:    fin_flux(); break;
    case E_PAGE:    fin_page(); break;
    default:        echec(""); break;
    }
}

Boolean web_occupe(void) { return gEtape != E_LIBRE || gVisK < gVisN; }
Boolean web_actif(void) { return (gR.etat == REQ_EN_COURS && gR.actif) || (gRV.etat == REQ_EN_COURS && gRV.actif); }

void web_annuler(void)
{
    visite_arreter();
    if (gEtape == E_LIBRE) return;
    req_liberer(&gR);
    gEtape = E_LIBRE;
    rendre_dem();
    gRetour = false;
    etat(L("Arrêté.", "Stopped."));
    boutons_maj();
}

/* --- Commandes ----------------------------------------------------------- */

void web_ouvrir(const char *c)
{
    if (!strncmp(c, "page:", 5)) {               /* autre page du même document */
        int k = 0;
        const char *p = c + 5;
        while (*p >= '0' && *p <= '9' && k < 1000) k = k * 10 + (*p++ - '0');
        k--;
        if (k >= 0 && k < gNP && k != gPg) {
            char m[80];
            gPg = k;
            montrer_page(0);
            strcpy(m, "Page ");
            nombre(m + strlen(m), (unsigned long)gPg + 1);
            strcat(m, L(" sur ", " of "));
            nombre(m + strlen(m), (unsigned long)gNP);
            strcat(m, ".");
            etat(m);
        }
        return;
    }
    gPageAvant = 0;
    gDefilAvant = 0;
    demander(c, false);
}

void web_aller(void)
{
    char u[ADR];
    size_t n = gRap.texte ? gRap.texte(u, sizeof u) : 0;
    short s = GetControlValue(gPop);
    gPageAvant = 0;
    gDefilAvant = 0;
    if (n) { demander(u, false); return; }
    if (s == S_RLL) demander(ACCUEIL_RLL, false);
    else if (s == S_SFN) demander("sfn:liste", false);
    else if (s == S_ESPACE) demander(ACCUEIL_ESPACE, false);
    else if (s == S_FROG) demander(ACCUEIL_FROG, false);
    else etat(L("Tapez un titre d'article, des mots à chercher ou une adresse, puis Aller.",
                "Type an article title, words to search for or an address, then Go."));
}

void web_retour(void)
{
    Pas p;
    if (gEtape != E_LIBRE) web_annuler();
    if (!gNH) { etat(L("Pas de page précédente.", "No previous page.")); boutons_maj(); return; }
    p = gHist[--gNH];
    gDem = p;                                    /* rendu à l'historique si la page ne revient pas */
    gPageAvant = p.page;
    gDefilAvant = p.defil;
    demander(p.cible, true);
}

Boolean web_clic(long off)
{
    const char *c = web_lien(&gVue, off);
    char t[ADR];
    if (!c) return false;
    copier(t, c, sizeof t);                      /* gVue change pendant la suite */
    web_ouvrir(t);
    return true;
}

Boolean web_lien_sous(long off) { return web_lien(&gVue, off) != NULL; }

Boolean web_lien_adresse(long off, char *u8, size_t cap)
{
    const char *c = web_lien(&gVue, off);
    char t[300], *p;
    if (!c) return false;
    if (!strncmp(c, "wiki:", 5)) {               /* « wiki:Vol spatial » : l'article, sur le même Wikipédia */
        const char *h = gHoteWiki[0] ? gHoteWiki : hote_source();
        copier(t, c + 5, sizeof t);
        for (p = t; *p; p++) if (*p == ' ') *p = '_';
        if (strlen(h) + 20 >= cap) return false;
        strcpy(u8, "https://"); strcat(u8, h); strcat(u8, "/wiki/");
        return encoder_chemin(u8 + strlen(u8), cap - strlen(u8), t) == 0;
    }
    if (strncmp(c, "http", 4) || strlen(c) >= cap) return false;
    strcpy(u8, c);
    return true;
}

Boolean web_controle(ControlHandle c, Point pt)
{
    if (c == gPop) {
        short s;
        char u[ADR];
        size_t n;
        if (!TrackControl(c, pt, (ControlActionUPP)-1)) return true;   /* menu refermé sans choix */
        s = GetControlValue(gPop);
        gPageAvant = 0;
        gDefilAvant = 0;
        if (s == S_RLL) demander(ACCUEIL_RLL, false);
        else if (s == S_SFN) { gFluxT = TickCount() - FLUX_DUREE - 1; demander("sfn:liste", false); }   /* choisi : relue */
        else if (s == S_ESPACE) demander(ACCUEIL_ESPACE, false);
        else if (s == S_FROG) {                  /* des mots tapés : cherchés ; sinon l'accueil de FrogFind */
            n = gRap.texte ? gRap.texte(u, sizeof u) : 0;
            if (n && strncmp(u, "https://", 8) && strncmp(u, "http://", 7) && !domaine(u)) demander(u, false);
            else demander(ACCUEIL_FROG, false);
        } else {
            n = gRap.texte ? gRap.texte(u, sizeof u) : 0;
            if (n && strncmp(u, "https://", 8) && strncmp(u, "http://", 7) && !domaine(u)) demander(u, false);
            else etat(s == S_WIKI_FR ? L("Wikipédia en français : tapez un titre ou des mots, puis Aller.",
                                         "French Wikipedia: type a title or words, then Go.")
                                     : L("Wikipédia en anglais : tapez un titre ou des mots, puis Aller.",
                                         "English Wikipedia: type a title or words, then Go."));
        }
        return true;
    }
    if (c == gBtnRetour || c == gBtnAller) {
        if (TrackControl(c, pt, NULL)) {
            if (c == gBtnRetour) web_retour();
            else if (gEtape != E_LIBRE) web_annuler();
            else web_aller();
        }
        return true;
    }
    return false;
}

void web_fin(void)
{
    int k;
    visite_arreter();
    req_liberer(&gR);
    web_liberer(&gDoc);
    web_liberer(&gVue);
    web_liberer(&gRes);
    cv_mem_free(gFlux);
    gFlux = NULL;
    for (k = 0; k < gNH; k++) free(gHist[k].cible);
    gNH = 0;
    free(gDem.cible);
    gDem.cible = NULL;
    gEtape = E_LIBRE;
}
