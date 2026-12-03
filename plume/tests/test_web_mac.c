/* test_web_mac.c - l'onglet Web (web.c) hors Mac : web.c est compilé tel quel
 * avec une boîte à outils simulée (tests/stub_img), un réseau simulé (les
 * pages de tests/web, des redirections, des erreurs) et l'onglet Images
 * remplacé par un relevé de ce qu'il reçoit. Voir tests/web.sh.
 * Vérifie le chemin de chaque adresse (Wikipédia par l'API, recherche quand
 * l'article manque, RocketLaunch.Live, flux de Spaceflight Now gardé en
 * mémoire), les redirections, les types refusés, l'historique (Retour à la
 * même page et au même endroit), les longues pages, l'arrêt (Cmd-point). */
#include "../src/web.c"
#include <stdio.h>

/* --- Boîte à outils simulée ------------------------------------------------ */
static unsigned long ticks = 100000;
unsigned long TickCount(void) { return ticks; }
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param t, Boolean vis, short v, short mi, short ma, short proc, long ref)
{
    ControlRecord **h = malloc(sizeof *h);
    (void)w; (void)t; (void)vis; (void)mi; (void)ma; (void)proc; (void)ref;
    *h = calloc(1, sizeof(ControlRecord));
    (**h).contrlRect = *r;
    (**h).actif = 1;
    (**h).valeur = v;
    return h;
}
OSErr SetControlData(ControlHandle c, short p, long t, Size n, Ptr d) { (void)c; (void)p; (void)t; (void)n; (void)d; return 0; }
OSErr EmbedControl(ControlHandle c, ControlHandle d) { (void)c; (void)d; return 0; }
void MoveControl(ControlHandle c, short h, short v) { Rect *r = &(**c).contrlRect; r->right += h - r->left; r->bottom += v - r->top; r->left = h; r->top = v; }
void SizeControl(ControlHandle c, short w, short h) { Rect *r = &(**c).contrlRect; r->right = r->left + w; r->bottom = r->top + h; }
Boolean IsControlActive(ControlHandle c) { return (Boolean)(**c).actif; }
OSErr ActivateControl(ControlHandle c) { (**c).actif = 1; return 0; }
OSErr DeactivateControl(ControlHandle c) { (**c).actif = 0; return 0; }
void SetControlTitle(ControlHandle c, ConstStr255Param t) { memcpy((**c).titre, t, (size_t)t[0] + 1); }
short GetControlValue(ControlHandle c) { return (**c).valeur; }
void SetControlValue(ControlHandle c, short v) { (**c).valeur = v; }
static short choix_menu;                        /* ce que « choisit » l'utilisateur dans la liste */
ControlPartCode TrackControl(ControlHandle c, Point pt, ControlActionUPP a)
{
    (void)pt; (void)a;
    if (choix_menu) { (**c).valeur = choix_menu; choix_menu = 0; }
    return 1;
}
static MenuRec menu_rec;
static MenuPtr menu_ptr = &menu_rec;
MenuHandle NewMenu(short id, ConstStr255Param t) { (void)id; (void)t; return &menu_ptr; }
void AppendMenu(MenuHandle m, ConstStr255Param t) { (void)t; (**m).n++; }
void InsertMenu(MenuHandle m, short a) { (void)m; (void)a; }
void SetMenuItemText(MenuHandle m, short i, ConstStr255Param t) { if (i >= 1 && i <= 8) memcpy((**m).art[i - 1], t, (size_t)t[0] + 1); }
void journal(const char *u8) { (void)u8; }
void journal_n(const char *u8, long n) { (void)u8; (void)n; }

/* --- Onglet Images simulé ----------------------------------------------------- */
static int img_appels, img_n, img_drapeaux;
static Boolean img_wiki;
static long img_larg0;
static char img_premier[300], img_petit[300], img_nom[200], img_tous[4000];
void img_page(const char *nom, int drapeaux, const char *const *grand, const char *const *petit, const long *larg, int n)
{
    int k;
    img_appels++;
    img_n = n;
    img_wiki = (drapeaux & IMG_WIKI) != 0;
    img_drapeaux = drapeaux;
    img_larg0 = larg ? larg[0] : 0;
    img_tous[0] = 0;
    for (k = 0; k < n && strlen(img_tous) + strlen(grand[k]) + 2 < sizeof img_tous; k++) { strcat(img_tous, grand[k]); strcat(img_tous, "\n"); }
    strncpy(img_nom, nom ? nom : "", sizeof img_nom - 1);
    strncpy(img_premier, grand[0], sizeof img_premier - 1);
    strncpy(img_petit, petit && petit[0] ? petit[0] : "", sizeof img_petit - 1);
}

/* --- Réseau simulé ------------------------------------------------------------ */
static char rep_jeu[512], hote_dem[128], chemin_dem[4096], entetes[1024];
static int nb_demandes, clair_dem;
static char demandes[60000];                    /* toutes les demandes, « hôte chemin » par ligne */
static char *lire_jeu(const char *nom, size_t *n)
{
    char p[700]; FILE *f; char *d; long t;
    snprintf(p, sizeof p, "%s/%s", rep_jeu, nom);
    f = fopen(p, "rb");
    if (!f) { fprintf(stderr, "fichier d'essai absent : %s\n", p); exit(2); }
    fseek(f, 0, SEEK_END); t = ftell(f); fseek(f, 0, SEEK_SET);
    d = malloc((size_t)t + 1);
    if (fread(d, 1, (size_t)t, f) != (size_t)t) exit(2);
    fclose(f);
    d[t] = 0;
    *n = (size_t)t;
    return d;
}
/* 1.0d19 : chaque demande garde son hôte et son chemin (dans entete) : la
 * page (gR) et la visite complète (gRV) avancent en même temps. Journal des
 * demandes : « visite » devant celles de la visite, « http » devant celles en clair. */
int req_demarrer_http(Requete *r, const char *h, const char *c, int clair)
{
    req_liberer(r);
    r->entete = malloc(strlen(h) + strlen(c) + 2);
    sprintf(r->entete, "%s %s", h, c);
    r->clair = clair;
    if (r == &gR) {
        strncpy(hote_dem, h, sizeof hote_dem - 1);
        strncpy(chemin_dem, c, sizeof chemin_dem - 1);
        clair_dem = clair;
    }
    nb_demandes++;
    if (strlen(demandes) + strlen(h) + strlen(c) + 20 < sizeof demandes) {
        if (r == &gRV) strcat(demandes, "visite ");
        if (clair) strcat(demandes, "http ");
        strcat(demandes, h); strcat(demandes, " "); strcat(demandes, c); strcat(demandes, "\n");
    } else demandes[0] = 0;
    r->etat = REQ_EN_COURS;
    r->actif = 1;
    return 0;
}
int req_demarrer_get(Requete *r, const char *h, const char *c) { return req_demarrer_http(r, h, c, 0); }
static void repondre(Requete *r, int statut, const char *ent, char *corps, size_t n)
{
    r->statut = statut;
    strncpy(entetes, ent, sizeof entetes - 1);
    r->recu = corps; r->recu_n = n;
    r->corps = corps; r->corps_n = n;
    r->etat = REQ_FINIE;
    r->actif = 0;
}
static char *texte_jeu(const char *s, size_t *n) { char *d = malloc(strlen(s) + 1); strcpy(d, s); *n = strlen(s); return d; }
EtatReq req_pomper(Requete *r)
{
    const char *f = NULL;
    size_t n;
    char *d, hote_dem[128], chemin_dem[4096];   /* ceux de cette demande */
    if (r->etat != REQ_EN_COURS) return r->etat;
    {
        const char *sp = strchr(r->entete, ' ');
        size_t l = (size_t)(sp - r->entete);
        memcpy(hote_dem, r->entete, l); hote_dem[l] = 0;
        strncpy(chemin_dem, sp + 1, sizeof chemin_dem - 1); chemin_dem[sizeof chemin_dem - 1] = 0;
    }
    if (!strcmp(hote_dem, "frogfind.com")) {                          /* en http seulement */
        if (!r->clair) { r->err_tls = kMacTLS_ErrCertificate; strcpy((char *)r->erreur, "Certificat"); r->etat = REQ_ERREUR; return r->etat; }
        if (!strncmp(chemin_dem, "/?q=", 4)) f = "frogfind_recherche.html";
        else if (!strncmp(chemin_dem, "/read.php?a=", 12)) f = "frogfind_article.html";
    } else if (!strcmp(hote_dem, "www.espacelollini.com") || !strcmp(hote_dem, "espacelollini.com")) {
        if (!strcmp(chemin_dem, "/") || !strcmp(chemin_dem, "/cat/index.php")) f = "espace.html";
        else if (!strcmp(chemin_dem, "/style.css")) {
            d = texte_jeu("@import url('/print.css');\n/* @import url(/commentaire.css); */\n"
                          "@font-face { font-family: Titre; src: url(/polices/titre.woff2) format('woff2'), url(/polices/titre.ttf); }\n"
                          ".puce { list-style-image: url(puce.gif); } .logo { background: url(data:image/gif;base64,AAAA) }", &n);
            repondre(r, 200, "Content-Type: text/css", d, n);
            return r->etat;
        } else { d = texte_jeu("GIF89a", &n); repondre(r, 200, "Content-Type: application/octet-stream", d, n); return r->etat; }
    } else
    if (!strcmp(hote_dem, "lent.fr")) return r->etat;                  /* ne répond jamais */
    if (!strcmp(hote_dem, "mauvais.fr")) {                             /* autorité inconnue */
        r->err_tls = kMacTLS_ErrCertificate;
        strcpy((char *)r->erreur, "Certificat");
        r->etat = REQ_ERREUR;
        return r->etat;
    }
    if (strstr(hote_dem, "wikipedia.org")) {
        int en = !strncmp(hote_dem, "en.", 3);   /* « Starship HLS » n'existe qu'en anglais */
        if (strstr(chemin_dem, "action=parse") && strstr(chemin_dem, "&page=Falcon%209")) f = "wiki_parse.json";
        else if (en && strstr(chemin_dem, "action=parse") && strstr(chemin_dem, "&page=Starship%20HLS")) f = "wiki_parse_en.json";
        else if (strstr(chemin_dem, "action=parse")) f = "wiki_absent.json";
        else if (strstr(chemin_dem, "list=search")) f = en ? "wiki_search_en.json" : "wiki_search.json";
    } else if (!strcmp(hote_dem, "fdo.rocketlaunch.live") && !strcmp(chemin_dem, "/json/launches/next/5")) f = "rll.json";
    else if (!strcmp(hote_dem, "spaceflightnow.com")) {
        if (!strcmp(chemin_dem, "/feed/")) f = "feed.xml";
        else if (!strcmp(chemin_dem, "/2026/11/27/live-coverage-falcon-9/")) f = "article.html";
    } else if (!strcmp(hote_dem, "exemple.fr")) {
        if (!strcmp(chemin_dem, "/ancien")) { d = texte_jeu("", &n); repondre(r, 301, "Location: /nouveau", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/boucle")) { d = texte_jeu("", &n); repondre(r, 302, "Location: https://exemple.fr/boucle", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/doc")) { d = texte_jeu("%PDF-1.4", &n); repondre(r, 200, "Content-Type: application/pdf", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/photo")) { d = texte_jeu("\xFF\xD8\xFF", &n); repondre(r, 200, "Content-Type: image/jpeg", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/notes.txt")) { d = texte_jeu("ligne 1\nligne 2\n", &n); repondre(r, 200, "Content-Type: text/plain", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/vers-wiki")) { d = texte_jeu("", &n); repondre(r, 302, "Location: https://fr.wikipedia.org/wiki/Falcon_9", d, n); return r->etat; }
        if (!strcmp(chemin_dem, "/long")) {                           /* 1 500 paragraphes : plusieurs pages */
            size_t o = 0; int i;
            d = malloc(200000);
            for (i = 0; i < 1500; i++) o += (size_t)sprintf(d + o, "<p>Paragraphe %d du long document.</p>", i);
            repondre(r, 200, "Content-Type: text/html", d, o);
            return r->etat;
        }
        if (!strcmp(chemin_dem, "/nouveau") || !strncmp(chemin_dem, "/page", 5)) f = "latin.html";
    }
    if (!f) { d = texte_jeu("Not found", &n); repondre(r, 404, "Content-Type: text/html", d, n); return r->etat; }
    d = lire_jeu(f, &n);
    repondre(r, 200, "Content-Type: text/html; charset=UTF-8", d, n);
    return r->etat;
}
void req_liberer(Requete *r) { free(r->recu); free(r->entete); memset(r, 0, sizeof *r); }
int req_entete(const Requete *r, const char *nom, char *out, size_t cap)
{
    const char *p = entetes, *v;
    size_t l = strlen(nom), k;
    (void)r;
    for (k = 0; k < l && p[k] && minus(p[k]) == nom[k]; k++) ;
    if (k < l || p[l] != ':') return -1;
    v = p + l + 1;
    while (*v == ' ') v++;
    if (strlen(v) >= cap) return -1;
    strcpy(out, v);
    return 0;
}

/* --- Rappels ------------------------------------------------------------------ */
static char vu[200000], adr[1100], dernier_etat[400];
static const char *saisie = "";
static short defil_vu, defil_actuel;
static int nb_affichages, nb_images_montrees;
static WebDoc *vue_montree;
static void r_etat(const char *u8) { strncpy(dernier_etat, u8, sizeof dernier_etat - 1); }
static size_t r_texte(char *u8, size_t cap) { strncpy(u8, saisie, cap - 1); u8[cap - 1] = 0; return strlen(u8); }
static void r_adresse(const char *u8) { strncpy(adr, u8, sizeof adr - 1); }
static void r_afficher(const WebDoc *v, short defil)
{
    size_t m = mr_vers_utf8(v->t, (size_t)v->n, vu, sizeof vu - 1), i;
    vu[m] = 0;
    for (i = 0; i < m; i++) if (vu[i] == '\r') vu[i] = '\n';
    defil_vu = defil;
    nb_affichages++;
    vue_montree = (WebDoc *)v;
}
static short r_defil(void) { return defil_actuel; }
static void r_images(void) { nb_images_montrees++; }

static int echecs, essais;
#define VERIFIE(c, m) do { essais++; if (c) printf("ok   : %s\n", m); else { printf("ÉCHEC : %s\n", m); echecs++; } } while (0)

static void tourner(void) { int k = 0; while (web_occupe() && k++ < 400) { ticks += 30; web_tache(); } }
static void aller(const char *s) { saisie = s; web_aller(); tourner(); }
/* Clic sur le texte s de la page montrée */
static Boolean cliquer(const char *s)
{
    long i, l = (long)strlen(s);
    for (i = 0; i + l <= gVue.n; i++)
        if (!memcmp(gVue.t + i, s, (size_t)l)) { Boolean r = web_clic(i + 1); tourner(); return r; }
    printf("    (texte à cliquer introuvable : %s)\n", s);
    return false;
}
static void choisir(short source) { Point pt = { 0, 0 }; choix_menu = source; web_controle(gPop, pt); tourner(); }

/* 1.0d19 : FrogFind (http), espacelollini.com (visite complète), pages anciennes */
static void nouveaux_sites(void)
{
    int k;
    printf("\n1.0d19 : FrogFind, Espace Lollini\n");
    demandes[0] = 0;
    saisie = "macintosh se/30";
    choisir(S_FROG);
    VERIFIE(!strcmp(hote_dem, "frogfind.com") && clair_dem && !strcmp(chemin_dem, "/?q=macintosh%20se%2F30") &&
            strstr(vu, "Macintosh SE/30 - Wikipedia") && GetControlValue(gPop) == S_FROG,
            "FrogFind choisi, mots tapés : sa recherche, en http (port 80)");
    VERIFIE(strstr(dernier_etat, "non chiffrée") != NULL, "ligne d'état : liaison non chiffrée signalée");
    cliquer("Macintosh SE/30 - Wikipedia");
    VERIFIE(!strcmp(hote_dem, "frogfind.com") && clair_dem &&
            !strcmp(chemin_dem, "/read.php?a=https%3A%2F%2Fen.wikipedia.org%2Fwiki%2FMacintosh_SE%2F30") &&
            strstr(vu, "Motorola 68030"), "résultat : l'article simplifié par FrogFind (read.php), en http");
    VERIFIE(img_n == 2 && strstr(img_tous, "https://upload.wikimedia.org/wikipedia/commons/a/aa/Macintosh_SE_30.jpg\n") &&
            strstr(img_tous, "https://vintage.example/se30/logic-board.png\n") && (img_drapeaux & IMG_FILTRE) &&
            !(img_drapeaux & IMG_TOUT), "liens « [1] [2] » de FrogFind : les images elles-mêmes à l'onglet Images");
    k = nb_images_montrees;
    cliquer("[1]");
    VERIFIE(nb_images_montrees == k + 1 && !strcmp(img_premier, "https://upload.wikimedia.org/wikipedia/commons/a/aa/Macintosh_SE_30.jpg") &&
            img_drapeaux == 0, "clic sur [1] : l'image originale, directement (pas la copie réduite de FrogFind)");
    saisie = "https://frogfind.com/?q=plume";
    web_aller(); tourner();
    VERIFIE(!strcmp(hote_dem, "frogfind.com") && clair_dem && !strcmp(adr, "http://frogfind.com/?q=plume"),
            "https://frogfind.com tapé : lu en http (son certificat ne vaut rien)");
    saisie = "";
    demandes[0] = 0;
    choisir(S_ESPACE);
    VERIFIE(!strcmp(hote_dem, "www.espacelollini.com") && !clair_dem && !strcmp(chemin_dem, "/") &&
            GetControlValue(gPop) == S_ESPACE && strstr(vu, "Nouveautés"), "Espace Lollini : son accueil, en https");
    VERIFIE(img_n == 2 && strstr(img_tous, "1/US.jpg") && strstr(img_tous, "20261128_080423_36212800.jpg") &&
            (img_drapeaux & IMG_TOUT) && (img_drapeaux & IMG_FILTRE),
            "<IMG SRC=...> en majuscules lues ; toutes les images demandées par l'onglet Images");
    VERIFIE(strstr(demandes, "visite www.espacelollini.com /style.css\n") &&
            strstr(demandes, "visite www.espacelollini.com /print.css\n") &&
            strstr(demandes, "visite www.espacelollini.com /polices/optima.woff2\n") &&
            strstr(demandes, "visite www.espacelollini.com /polices/titre.woff2\n") &&
            strstr(demandes, "visite www.espacelollini.com /1/fond.gif\n") &&
            strstr(demandes, "visite www.espacelollini.com /1/bande.gif\n") &&
            strstr(demandes, "visite www.espacelollini.com /favicon.ico\n") &&
            strstr(demandes, "visite www.espacelollini.com /1/oeil.gif\n") &&
            strstr(demandes, "visite espacelollini.com /fichiers_drapeaux/FRA.GIF\n") &&
            strstr(demandes, "visite www.espacelollini.com /puce.gif\n"),
            "visite complète : feuilles de style, polices, icône, fonds, petites images");
    VERIFIE(!strstr(demandes, "piege.gif") && !strstr(demandes, "commente.gif") && !strstr(demandes, "optima.eot") &&
            !strstr(demandes, "titre.ttf") && !strstr(demandes, "commentaire.css") && !strstr(demandes, "visite espacelollini.com /1/US.jpg"),
            "ni scripts, ni commentaires, une police par @font-face (woff2), images de la liste laissées à l'onglet Images");
    {
        const char *a = strstr(demandes, "/style.css"), *b = strstr(demandes, "/polices/optima.woff2");
        VERIFIE(a && b && a < b, "feuille de style demandée avant le reste");
    }
    VERIFIE(gVisN == 0 && !web_occupe(), "visite finie : rien de gardé");
    cliquer("Timbres personnalis");            /* texte MacRoman : sans le « é » */
    VERIFIE(!strcmp(chemin_dem, "/prod/produit.php"), "<A HREF=...> en majuscules : lien suivi");
    demandes[0] = 0;
    saisie = "";
    choisir(S_ESPACE);
    k = 0;
    while (web_occupe() && gVisN == 0 && k++ < 3) web_tache();
    saisie = "Falcon 9";
    choisir(S_WIKI_FR);
    VERIFIE(gVisN == 0 && gRV.etat == REQ_LIBRE && !gDocTout, "autre page demandée : la visite s'arrête");
}

int main(int argc, char **argv)
{
    WebRappels r;
    Rect c = { 42, 20, 700, 1000 };
    int k, d0;

    if (argc < 2) return 2;
    strcpy(rep_jeu, argv[1]);
    g_langue = LANGUE_FR;
    r.etat = r_etat; r.texte = r_texte; r.adresse = r_adresse; r.afficher = r_afficher;
    r.defil = r_defil; r.images = r_images;
    web_creer(NULL, NULL, &r);
    web_placer(&c);
    VERIFIE(GetControlValue(gPop) == S_WIKI_FR && menu_rec.n == 6 && !IsControlActive(gBtnRetour),
            "départ : Wikipédia en français, 6 sources, pas de Retour");
    web_accueil();
    VERIFIE(strstr(vu, "Pour commencer") && strstr(vu, "Spaceflight Now"), "page d'accueil");
    cliquer("Prochains lancements");
    VERIFIE(!strcmp(hote_dem, "fdo.rocketlaunch.live") && GetControlValue(gPop) == S_RLL && gNH == 0,
            "accueil : lien vers RocketLaunch.Live (l'accueil n'entre pas dans l'historique)");
    web_accueil();
    VERIFIE(strstr(vu, "Prochains lancements") && !strstr(vu, "Pour commencer"), "accueil : plus montré une fois une page lue");
    SetControlValue(gPop, S_WIKI_FR);

    /* 1. Des mots : l'article de Wikipédia, par l'API */
    aller("Falcon 9");
    VERIFIE(!strcmp(hote_dem, "fr.wikipedia.org") && strstr(chemin_dem, "action=parse") && strstr(chemin_dem, "&page=Falcon%209"),
            "mots tapés : article demandé à l'API de Wikipédia");
    VERIFIE(strstr(vu, "est un lanceur") && !strcmp(adr, "https://fr.wikipedia.org/wiki/Falcon_9"),
            "article montré, adresse lisible dans le champ");
    VERIFIE(strstr(chemin_dem, "prop=text%7Clanglinks") && strstr(vu, "Version anglaise : Falcon 9"),
            "d17 : lien vers l'article anglais sous le titre");
    VERIFIE(img_appels == 1 && img_wiki && img_n == 2 && !strcmp(img_premier, "File:Falcon 9 Demo-2 Launch.jpg") &&
            !strcmp(img_nom, "Falcon 9"), "ses 2 images passées à l'onglet Images (titres de Commons)");
    VERIFIE(strstr(dernier_etat, "Falcon 9") && strstr(dernier_etat, "2 images"), "ligne d'état : titre et images");

    /* 2. Lien vers un article absent : recherche ; Retour au même endroit */
    defil_actuel = 120;
    demandes[0] = 0;
    VERIFIE(cliquer("Elon Musk"), "clic sur un lien de l'article");
    VERIFIE(strstr(chemin_dem, "list=search") && strstr(chemin_dem, "srsearch=Elon%20Musk"),
            "article absent : recherche lancée d'elle-même");
    VERIFIE(strstr(demandes, "en.wikipedia.org /w/api.php?action=parse") && strstr(demandes, "fr.wikipedia.org /w/api.php?action=query") &&
            strstr(demandes, "en.wikipedia.org /w/api.php?action=query") && strstr(vu, "Wikipédia en anglais") &&
            strstr(vu, "Starship HLS") && strstr(vu, "Wikipédia en français"),
            "d17 : absent en français et en anglais -> recherche dans les deux, les deux listes");
    VERIFIE(strstr(vu, "Recherche : Elon Musk") && strstr(vu, "Starship (SpaceX)") &&
            !strcmp(adr, "https://fr.wikipedia.org/w/index.php?search=Elon%20Musk"), "résultats montrés");
    VERIFIE(gNH == 2 && IsControlActive(gBtnRetour), "historique : 2 pages (RocketLaunch.Live, Falcon 9), Retour actif");
    defil_actuel = 0;
    web_retour();
    tourner();
    VERIFIE(strstr(chemin_dem, "&page=Falcon%209") && strstr(vu, "est un lanceur") && defil_vu == 120 && gNH == 1,
            "Retour : l'article revient, défilé comme avant");
    VERIFIE(!strcmp(adr, "https://fr.wikipedia.org/wiki/Falcon_9"), "Retour : adresse rétablie");

    /* 3. Résultat de recherche : lien « wiki: » vers le même Wikipédia */
    aller("starship");
    VERIFIE(strstr(vu, "Recherche : starship"), "recherche de mots sans article");
    demandes[0] = 0;
    cliquer("Starship (SpaceX)");
    VERIFIE(strstr(demandes, "fr.wikipedia.org /w/api.php?action=parse") && strstr(demandes, "page=Starship%20%28SpaceX%29"),
            "résultat cliqué : article du même Wikipédia");

    /* 4. Adresses de Wikipédia tapées ou venues du chat */
    web_ouvrir("https://en.m.wikipedia.org/wiki/Falcon_9#History");
    tourner();
    VERIFIE(!strcmp(hote_dem, "en.wikipedia.org") && strstr(chemin_dem, "&page=Falcon%209") &&
            GetControlValue(gPop) == S_WIKI_FR && !strcmp(adr, "https://en.wikipedia.org/wiki/Falcon_9"),
            "adresse mobile anglaise : article par l'API ; la liste garde Wikipédia en français (choix gardé)");
    /* d17 : absent en français, présent en anglais */
    demandes[0] = 0;
    aller("Starship HLS");
    VERIFIE(strstr(demandes, "fr.wikipedia.org /w/api.php?action=parse") && !strcmp(hote_dem, "en.wikipedia.org") &&
            strstr(vu, "is a lunar lander") && !strcmp(adr, "https://en.wikipedia.org/wiki/Starship_HLS"),
            "d17 : absent en français -> l'article anglais");
    VERIFIE(strstr(dernier_etat, "Pas d'article de ce nom sur Wikipédia en français") && GetControlValue(gPop) == S_WIKI_FR,
            "dit dans la ligne d'état ; la liste reste sur le français");
    aller("Falcon 9");
    VERIFIE(!strstr(dernier_etat, "Pas d'article"), "la note ne reste pas sur la page suivante");
    demandes[0] = 0;
    {   /* clic sur « Version anglaise : Falcon 9 » */
        long i, l = 27;
        for (i = 0; i + l <= gVue.n && memcmp(gVue.t + i, "Version anglaise : Falcon 9", (size_t)l); i++) ;
        web_clic(i + 22);
        tourner();
    }
    VERIFIE(strstr(demandes, "en.wikipedia.org /w/api.php?action=parse") && strstr(demandes, "page=Falcon%209"),
            "clic sur « Version anglaise » : l'article anglais");
    aller("http://fr.wikipedia.org/w/index.php?search=fus%C3%A9e+r%C3%A9utilisable");
    VERIFIE(strstr(chemin_dem, "list=search") && strstr(chemin_dem, "srsearch=fus%C3%A9e%20r%C3%A9utilisable"),
            "http:// et recherche dans l'adresse : décodée puis demandée à l'API");

    /* 5. RocketLaunch.Live */
    choisir(S_RLL);
    VERIFIE(!strcmp(hote_dem, "fdo.rocketlaunch.live") && !strcmp(chemin_dem, "/json/launches/next/5"),
            "RocketLaunch.Live choisi : son API, tout de suite");
    VERIFIE(strstr(vu, "Prochains lancements") && strstr(vu, "Data by RocketLaunch.Live") &&
            !strcmp(adr, "https://www.rocketlaunch.live/"), "prochains lancements montrés, avec la mention demandée");

    /* 6. Spaceflight Now : flux gardé, articles sans réseau */
    choisir(S_SFN);
    VERIFIE(!strcmp(hote_dem, "spaceflightnow.com") && !strcmp(chemin_dem, "/feed/") && strstr(vu, "Starship flight 12"),
            "Spaceflight Now : liste des articles par le flux RSS");
    d0 = nb_demandes;
    cliquer("Starship flight 12");
    VERIFIE(nb_demandes == d0 && strstr(vu, "SpaceX targets December") &&
            !strcmp(adr, "https://spaceflightnow.com/2026/11/26/starship-12/"), "article ouvert sans réseau (flux en mémoire)");
    web_retour();
    tourner();
    VERIFIE(nb_demandes == d0 && strstr(vu, "Starship flight 12") && strstr(vu, "Will Robinson-Smith"),
            "Retour à la liste sans réseau");
    cliquer("Live coverage");
    cliquer("Lire sur le site");
    VERIFIE(nb_demandes == d0 + 1 && !strcmp(chemin_dem, "/2026/11/27/live-coverage-falcon-9/") &&
            strstr(vu, "SpaceX is preparing"), "« Lire sur le site » : la vraie page");
    VERIFIE(!img_wiki && img_n == 2 && strstr(img_premier, "Falcon9-Starlink-1-scaled.jpg") && strstr(img_petit, "300x200"),
            "images de la page : adresses et vignettes passées à l'onglet Images");
    aller("https://spaceflightnow.com/");
    VERIFIE(nb_demandes == d0 + 1 && strstr(vu, "Starship flight 12"), "adresse d'accueil du site : la liste (flux frais)");
    ticks += FLUX_DUREE + 60;
    aller("https://spaceflightnow.com/");
    VERIFIE(nb_demandes == d0 + 2 && !strcmp(chemin_dem, "/feed/"), "après 15 min : flux relu");

    /* 7. Redirections, types, erreurs */
    aller("https://exemple.fr/ancien");
    VERIFIE(strstr(vu, "Fusée") && !strcmp(adr, "https://exemple.fr/nouveau"), "redirection 301 suivie (adresse relative)");
    k = nb_affichages;
    aller("https://exemple.fr/boucle");
    VERIFIE(strstr(dernier_etat, "Trop de redirections") && nb_affichages == k && strstr(vu, "Fusée"),
            "boucle de redirections : arrêt, la page reste");
    aller("https://exemple.fr/vers-wiki");
    VERIFIE(!strcmp(hote_dem, "fr.wikipedia.org") && strstr(chemin_dem, "action=parse"), "redirection vers Wikipédia : par l'API");
    aller("https://exemple.fr/doc");
    VERIFIE(strstr(dernier_etat, "application/pdf"), "PDF : refusé, type dit");
    k = img_appels;
    aller("https://exemple.fr/photo");
    VERIFIE(img_appels == k + 1 && nb_images_montrees == 1 && !strcmp(img_premier, "https://exemple.fr/photo"),
            "image (type image/jpeg) : à l'onglet Images");
    d0 = nb_demandes;
    aller("https://exemple.fr/a/b.JPG?v=2");
    VERIFIE(nb_demandes == d0 && nb_images_montrees == 2, "adresse d'image : à l'onglet Images, sans la charger ici");
    aller("https://exemple.fr/notes.txt");
    VERIFIE(strstr(vu, "ligne 1\nligne 2"), "texte brut : lignes gardées");
    aller("https://exemple.fr/inconnu");
    VERIFIE(strstr(dernier_etat, "HTTP 404") && strstr(dernier_etat, "introuvable"), "404 : dit dans la ligne d'état");
    aller("https://mauvais.fr/");
    VERIFIE(strstr(dernier_etat, "mauvais.fr") && strstr(dernier_etat, "29"), "certificat inconnu : expliqué (29 autorités)");
    aller("exemple.fr/nouveau");
    VERIFIE(!strcmp(hote_dem, "exemple.fr") && !strcmp(chemin_dem, "/nouveau"), "adresse sans https:// reconnue");
    aller("https://exemple.fr/page avec é");
    VERIFIE(!strcmp(chemin_dem, "/page%20avec%20%C3%A9"), "espaces et accents de l'adresse encodés");
    aller("node.js");
    VERIFIE(strstr(hote_dem, "wikipedia.org"), "« node.js » : des mots (Wikipédia), pas un site");
    aller("ftp://exemple.fr/x");
    VERIFIE(strstr(dernier_etat, "https://"), "ftp:// refusé");

    /* 8. Longue page : pages de 28 000 caractères, Retour à la bonne page */
    aller("https://exemple.fr/long");
    VERIFIE(gNP > 1 && strstr(vu, "Page 1 sur") && strstr(vu, "Suivante") && !strstr(vu, "Précédente"),
            "longue page coupée, liens de pages");
    d0 = nb_demandes;
    cliquer("Suivante");
    VERIFIE(nb_demandes == d0 && gPg == 1 && strstr(vu, "Page 2 sur") && strstr(vu, "Précédente"),
            "page suivante sans réseau");
    VERIFIE(vue_montree && vue_montree->n < 32000, "page montrée : moins de 32 000 caractères (TextEdit)");
    defil_actuel = 300;
    aller("https://exemple.fr/nouveau");
    defil_actuel = 0;
    web_retour();
    tourner();
    VERIFIE(gPg == 1 && strstr(vu, "Page 2 sur") && defil_vu == 300, "Retour : même page du document, même défilement");

    /* 9. Arrêt, Retour pendant un chargement */
    k = gNH;
    aller("https://lent.fr/");
    VERIFIE(web_occupe() && (**gBtnAller).titre[0] && !memcmp((**gBtnAller).titre + 1, "Arr", 3), "chargement : Aller devient Arrêter");
    web_annuler();
    VERIFIE(!web_occupe() && strstr(dernier_etat, "Arrêté") && gNH == k, "Cmd-point : arrêté, historique intact");
    web_retour();
    VERIFIE(web_occupe() || gNH == k - 1, "Retour lancé");
    saisie = "https://lent.fr/";
    web_aller();
    web_annuler();
    VERIFIE(gNH == k, "Retour interrompu par une autre demande : la page rendue à l'historique");
    tourner();

    /* 10. Historique : 16 pages au plus */
    for (k = 0; k < 20; k++) {
        char u[64];
        sprintf(u, "https://exemple.fr/page%d", k);
        aller(u);
    }
    VERIFIE(gNH == HIST, "historique : 16 pages au plus");

    /* 11. Langue */
    g_langue = LANGUE_EN;
    web_langue();
    VERIFIE(!memcmp(menu_rec.art[0] + 1, "Wikipedia (French)", 18) && !memcmp((**gBtnRetour).titre + 1, "Back", 4),
            "anglais : liste et boutons");
    g_langue = LANGUE_FR;

    web_fin();
    VERIFIE(gNH == 0 && !gFlux && !gDoc.t, "fin : tout est rendu");
    nouveaux_sites();
    printf("\n%d essais, %d échec(s)\n", essais, echecs);
    return echecs != 0;
}
