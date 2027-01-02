/* nav_interne.c - pages internes (plume:...), moteurs de recherche, planches d'images, flux RSS.
 *
 * Ces pages sont du HTML ordinaire, lu par le même moteur que le web : la
 * planche de vignettes n'a donc aucun code d'affichage à elle. */
#include <string.h>
#include <stdlib.h>
#include "nav_page.h"
#include "../../plume/src/texte.h"

char nav_page_recherche[NAV_URL] = "";
const char *nav_page_avis;                           /* une phrase en haut de la page de recherche (b9 : Firefox absent), ou NULL */

/* --- Texte qui grandit --------------------------------------------------------- */

typedef struct { char *t; size_t n, cap; } Txt;
static void ajn(Txt *x, const char *s, size_t n)
{
    if (x->n + n + 1 > x->cap) {
        size_t cap = (x->n + n + 1) * 3 / 2 + 1024;
        char *q = (char *)realloc(x->t, cap);
        if (!q) return;
        x->t = q; x->cap = cap;
    }
    memcpy(x->t + x->n, s, n); x->n += n; x->t[x->n] = 0;
}
static void aj(Txt *x, const char *s) { ajn(x, s, strlen(s)); }
static void ajh(Txt *x, const char *s)              /* texte -> HTML */
{
    for (; *s; s++) {
        if (*s == '<') aj(x, "&lt;"); else if (*s == '&') aj(x, "&amp;"); else if (*s == '"') aj(x, "&quot;"); else ajn(x, s, 1);
    }
}
static void ajd(Txt *x, long v) { char t[14]; int k = 13; t[13] = 0; if (v < 0) { aj(x, "-"); v = -v; } do { t[--k] = (char)('0' + v % 10); v /= 10; } while (v); aj(x, t + k); }

/* Valeur d'un paramètre « nom= » d'une adresse, décodée */
static int parametre(const char *url, const char *nom, char *o, size_t cap)
{
    const char *p = strchr(url, '?');
    size_t l = strlen(nom), k = 0;
    o[0] = 0;
    while (p && *p) {
        p++;
        if (!strncmp(p, nom, l) && p[l] == '=') {
            for (p += l + 1; *p && *p != '&' && *p != '#' && k + 1 < cap; p++) {
                if (*p == '+') o[k++] = ' ';
                else if (*p == '%' && p[1] && p[2]) {
                    int a = p[1] | 32, b = p[2] | 32;
                    o[k++] = (char)((a >= 'a' ? a - 'a' + 10 : a - '0') * 16 + (b >= 'a' ? b - 'a' + 10 : b - '0'));
                    p += 2;
                } else o[k++] = *p;
            }
            o[k] = 0;
            return 1;
        }
        p = strchr(p, '&');
    }
    return 0;
}

/* --- Moteurs --------------------------------------------------------------------- */

/* Ceux qui répondent juste à un navigateur sans JavaScript, qui dit son nom. Pas Bing (b4) :
 * à celui-là il ne répond que sur le premier mot (« crew-12 spacex patch » : tout sur « crew »),
 * pages et images, quoi qu'on lui envoie. Ni Google, Startpage, Brave, Ecosia : refus.
 * DuckDuckGo demande de cocher des images ; Mojeek a son propre index. */
static const struct { const char *code, *fr, *en, *url; } MOT[] = {
    {"frog",    "FrogFind",                   "FrogFind",                  "http://frogfind.com/?q="},
    {"mojeek",  "Mojeek",                     "Mojeek",                    "https://www.mojeek.com/search?q="},
    {"ddg",     "DuckDuckGo",                 "DuckDuckGo",                "https://lite.duckduckgo.com/lite/?q="},
    {"wiki",    "Wikipédia",                  "Wikipedia",                 "https://fr.wikipedia.org/w/index.php?search="},
    {"flickr",  "Images : Flickr",            "Images: Flickr",            "https://www.flickr.com/search/?text="},
    {"commons", "Images : Wikimedia Commons", "Images: Wikimedia Commons",
     "https://commons.wikimedia.org/w/api.php?action=query&format=json&formatversion=2&generator=search&gsrnamespace=6"
     "&gsrlimit=40&prop=imageinfo&iiprop=url%7Csize%7Cmime%7Cextmetadata&iiextmetadatafilter=LicenseShortName&iiurlwidth=250&gsrsearch="},
    {"nasa",    "Images : NASA",              "Images: NASA",              "https://images-api.nasa.gov/search?media_type=image&page_size=40&q="},
    {"esa",     "Images : ESA",               "Images: ESA",               "https://www.esa.int/api/search?category=multimedia&contentType=image&pageSize=40&q="},
};
#define NB_MOT ((int)(sizeof MOT / sizeof MOT[0]))
static char dernier[12] = "frog";                    /* le choix reste d'une recherche à l'autre */

void nav_recherche(const char *mots, char *url, size_t cap)
{
    const char *b = !strncmp(nav_page_recherche, "http", 4) ? nav_page_recherche : MOT[0].url;
    if (strlen(b) + 1 >= cap) { url[0] = 0; return; }
    strcpy(url, b);
    nav_url_ajout(url, cap, mots);
}

static void formulaire(Txt *x, const char *mots, const char *choix)
{
    int k;
    aj(x, "<form action=\"plume:chercher\"><p><input type=\"text\" name=\"q\" size=\"40\" value=\""); ajh(x, mots); aj(x, "\"> <select name=\"ou\">");
    for (k = 0; k < NB_MOT; k++) {
        aj(x, "<option value=\""); aj(x, MOT[k].code); aj(x, !strcmp(MOT[k].code, choix) ? "\" selected>" : "\">");
        ajh(x, L(MOT[k].fr, MOT[k].en)); aj(x, "</option>");
    }
    aj(x, "</select> <input type=\"submit\" value=\""); aj(x, L("Chercher", "Search")); aj(x, "\"></p></form>\n");
}

/* --- Pages internes ------------------------------------------------------------------- */

static void page_recherche(Txt *x)
{
    aj(x, "<title>"); aj(x, L("Recherche", "Search")); aj(x, "</title><h1>PlumeWeb</h1>\n");
    formulaire(x, "", dernier);
    if (nav_page_avis) { aj(x, "<p><b>"); ajh(x, nav_page_avis); aj(x, "</b></p>"); }
    aj(x, L("<p>Le champ du haut prend aussi des mots (cherchés par FrogFind, ou par le moteur choisi dans les Préférences) ou une adresse.</p>"
            "<h3>Quelques sites</h3>",
            "<p>The field at the top also takes words (searched with FrogFind, or with the engine set in the Preferences) or an address.</p><h3>A few sites</h3>"));
    aj(x, "<ul><li><a href=\"https://www.espacelollini.com/\">Espace Lollini</a>"
          "<li><a href=\"https://www.esa.int/\">ESA</a>"
          "<li><a href=\"https://spaceflightnow.com/\">Spaceflight Now</a>"
          "<li><a href=\"https://www.rocketlaunch.live/\">RocketLaunch.Live</a>");
    aj(x, L("<li><a href=\"https://fr.wikipedia.org/wiki/Astrophilat%C3%A9lie\">Wikipédia : Astrophilatélie</a>",
            "<li><a href=\"https://en.wikipedia.org/wiki/Astrophilately\">Wikipedia: Astrophilately</a>"));
    aj(x, "<li><a href=\"http://frogfind.com/\">FrogFind</a>"
          "<li><a href=\"https://macos9lives.com/\">Mac OS 9 Lives</a>"
          "<li><a href=\"https://news.ycombinator.com/\">Hacker News</a></ul>");
    aj(x, L("<h3>Actualités en flux RSS : le texte seul, très vite</h3>", "<h3>News as RSS feeds: text only, very fast</h3>"));
    aj(x, "<ul><li><a href=\"https://www.esa.int/rssfeed/TopNews\">ESA</a>"
          "<li><a href=\"https://spaceflightnow.com/feed/\">Spaceflight Now</a>");
    aj(x, L("<li><a href=\"https://www.lemonde.fr/sciences/rss_full.xml\">Le Monde Sciences</a></ul>",
            "<li><a href=\"https://hnrss.org/frontpage\">Hacker News</a></ul>"));
    aj(x, L("<p><small><a href=\"plume:essais\">Page d'essais</a> : tout ce que PlumeWeb sait afficher, sans réseau.</small></p>",
            "<p><small><a href=\"plume:essais\">Test page</a>: everything PlumeWeb can show, without a network.</small></p>"));
}

static void page_essais(Txt *x)
{
    aj(x, L("<title>Page d'essais</title><h1>Titre 1 : la page d'essais</h1>"
        "<p>Cette page est dans l'application. Elle montre ce que le moteur garde d'une page web : la <b>disposition</b>, "
        "les <i>styles de texte</i>, les <a href=\"plume:recherche\">liens</a>, le <code>code</code> et les formulaires.</p>"
        "<h2>Titre 2 : alignements</h2><p>À gauche, comme d'habitude.</p>"
        "<p style=\"text-align:center\">Centré.</p><p style=\"text-align:right\">À droite.</p>"
        "<p style=\"text-align:justify\">Justifié : les blancs s'élargissent pour que chaque ligne aille d'un bord à l'autre, sauf la dernière. "
        "Rétrécissez la fenêtre, ou déplacez le bord de la colonne des onglets : le texte coule et s'adapte, sans jamais défiler de côté. "
        "La mise en page est refaite entièrement à chaque fois, à partir de la même page.</p>"
        "<h2>Listes et citation</h2><ul><li>Premier point<li>Deuxième point<ul><li>un détail<li>un autre</ul><li>Troisième point</ul>"
        "<ol><li>D'abord<li>Ensuite<li>Enfin</ol><blockquote>« Sorry Steve, no coffin! »</blockquote>"
        "<h2>Tableau</h2><table border=1><tr><th>Lanceur<th>Premier vol<th>Pays<tr><td>Ariane 6<td>9 juillet 2024<td>Europe<tr><td>Falcon 9<td>4 juin 2010<td>États-Unis"
        "<tr><td>Soyouz<td>28 novembre 1966<td>URSS, Russie</table>"
        "<h2>Code</h2><pre>int main(void)\n{\n    return 0;    /* Monaco */\n}</pre>"
        "<h2>Formulaire</h2><form action=\"plume:recu\">"
        "<p>Texte : <input name=\"texte\" value=\"modifiable\"> Secret : <input type=\"password\" name=\"secret\" size=12></p>"
        "<p><input type=checkbox name=timbres checked> Timbres <input type=checkbox name=enveloppes> Enveloppes</p>"
        "<p><input type=radio name=taille value=petite> Petite <input type=radio name=taille value=moyenne checked> Moyenne <input type=radio name=taille value=grande> Grande</p>"
        "<p>Pays : <select name=pays><option>France<option selected>Italie<option>Allemagne<option>Suède<option>Pays-Bas</select></p>"
        "<p><textarea name=note rows=4 cols=50>Plusieurs lignes,\nmodifiables aussi.</textarea></p>"
        "<p><input type=submit value=\"Envoyer\"> <input type=reset value=\"Effacer\"></p></form>"
        "<hr><p>Accents : éèêë àâ îï ôö ùûü ç œ æ € « » … ; cyrillique lu en lettres latines : Союз.</p>",
        "<title>Test page</title><h1>Heading 1: the test page</h1>"
        "<p>This page is inside the application. It shows what the engine keeps of a web page: the <b>layout</b>, "
        "<i>text styles</i>, <a href=\"plume:recherche\">links</a>, <code>code</code> and forms.</p>"
        "<h2>Heading 2: alignment</h2><p>Left, as usual.</p>"
        "<p style=\"text-align:center\">Centered.</p><p style=\"text-align:right\">Right.</p>"
        "<p style=\"text-align:justify\">Justified: spaces widen so that each line runs from edge to edge, except the last one. "
        "Make the window narrower, or drag the edge of the tab column: the text flows and adapts, and never scrolls sideways. "
        "The layout is computed again each time, from the same page.</p>"
        "<h2>Lists and quote</h2><ul><li>First<li>Second<ul><li>a detail<li>another</ul><li>Third</ul>"
        "<ol><li>One<li>Two<li>Three</ol><blockquote>\"Sorry Steve, no coffin!\"</blockquote>"
        "<h2>Table</h2><table border=1><tr><th>Launcher<th>First flight<th>Country<tr><td>Ariane 6<td>9 July 2024<td>Europe<tr><td>Falcon 9<td>4 June 2010<td>United States"
        "<tr><td>Soyuz<td>28 November 1966<td>USSR, Russia</table>"
        "<h2>Code</h2><pre>int main(void)\n{\n    return 0;    /* Monaco */\n}</pre>"
        "<h2>Form</h2><form action=\"plume:recu\">"
        "<p>Text: <input name=\"text\" value=\"editable\"> Secret: <input type=\"password\" name=\"secret\" size=12></p>"
        "<p><input type=checkbox name=stamps checked> Stamps <input type=checkbox name=covers> Covers</p>"
        "<p><input type=radio name=size value=small> Small <input type=radio name=size value=medium checked> Medium <input type=radio name=size value=large> Large</p>"
        "<p>Country: <select name=country><option>France<option selected>Italy<option>Germany<option>Sweden<option>Netherlands</select></p>"
        "<p><textarea name=note rows=4 cols=50>Several lines,\neditable too.</textarea></p>"
        "<p><input type=submit value=\"Send\"> <input type=reset value=\"Reset\"></p></form>"));
}

/* Ce que le formulaire d'essai a envoyé */
static void page_recu(Txt *x, const char *chemin)
{
    const char *p = strchr(chemin, '?');
    aj(x, L("<title>Formulaire reçu</title><h1>Formulaire reçu</h1><table border=1><tr><th>Champ<th>Valeur", "<title>Form received</title><h1>Form received</h1><table border=1><tr><th>Field<th>Value"));
    while (p && *p) {
        char nom[80], v[600]; size_t k = strcspn(p + 1, "=&");
        if (k < sizeof nom) { memcpy(nom, p + 1, k); nom[k] = 0; if (parametre(chemin, nom, v, sizeof v)) { aj(x, "<tr><td>"); ajh(x, nom); aj(x, "<td>"); ajh(x, !strcmp(nom, "secret") ? "(...)" : v); } }
        p = strchr(p + 1, '&');
    }
    aj(x, "</table><p><a href=\"plume:essais\">"); aj(x, L("Retour à la page d'essais", "Back to the test page")); aj(x, "</a></p>");
}

char *nav_interne(const char *c, char *vers, size_t cap)
{
    Txt x = { NULL, 0, 0 };
    if (!strncmp(c, "chercher", 8)) {
        char q[400], ou[20];
        int k;
        if (!parametre(c, "q", q, sizeof q) || !q[0]) { page_recherche(&x); return x.t; }
        parametre(c, "ou", ou, sizeof ou);
        for (k = 0; k < NB_MOT && strcmp(ou, MOT[k].code); k++) ;
        if (k == NB_MOT) k = 0;
        strcpy(dernier, MOT[k].code);
        if (strlen(MOT[k].url) + 1 < cap) { strcpy(vers, MOT[k].url); if (g_langue == LANGUE_EN && !strcmp(MOT[k].code, "wiki")) memcpy(vers + 8, "en", 2); nav_url_ajout(vers, cap, q); }
        return NULL;
    }
    if (!strncmp(c, "essais", 6)) page_essais(&x);
    else if (!strncmp(c, "recu", 4)) page_recu(&x, c);
    else if (!strncmp(c, "vide", 4)) aj(&x, L("<title>Nouvel onglet</title>", "<title>New tab</title>"));
    else page_recherche(&x);
    return x.t;
}

/* --- Planches d'images -------------------------------------------------------------------- */

/* Valeur texte d'une clé JSON entre p et fin, échappements lus */
static int cle(const char *p, const char *fin, const char *nom, char *o, size_t cap)
{
    size_t l = strlen(nom), k = 0;
    o[0] = 0;
    for (; p + l + 3 < fin; p++)
        if (*p == '"' && !strncmp(p + 1, nom, l) && p[l + 1] == '"') {
            p += l + 2;
            while (p < fin && (*p == ' ' || *p == ':')) p++;
            if (p >= fin) return 0;
            if (*p != '"') { while (p < fin && *p != ',' && *p != '}' && k + 1 < cap) o[k++] = *p++; o[k] = 0; return 1; }
            for (p++; p < fin && *p != '"' && k + 5 < cap; p++) {
                if (*p == '\\' && p + 1 < fin) {
                    p++;
                    if (*p == 'u' && p + 4 < fin) {
                        unsigned long v = 0; int i;
                        for (i = 1; i <= 4; i++) { int c = p[i] | 32; v = v * 16 + (unsigned long)(c >= 'a' ? c - 'a' + 10 : c - '0'); }
                        k += (size_t)nav_utf8(v & 0xFFFF, o + k); p += 4;
                    } else o[k++] = *p == 'n' ? ' ' : *p;
                } else o[k++] = *p;
            }
            o[k] = 0;
            return 1;
        }
    return 0;
}

static const char *trouve(const char *p, const char *fin, const char *mot);
static void texte_seul(char *s, size_t cap, size_t max);

/* Une case : vignette (lien vers la page ou l'image ; « data-g » : celle qui s'enregistre ou se glisse),
 * titre, dimensions, licence, site. w négatif : proportions seulement (la vraie taille n'est pas dite). */
static void vignette(Txt *x, const char *mini, const char *grande, const char *page, char *titre, size_t ct, long w, long h, const char *licence)
{
    long tw = 160, th = 120;
    int dire = w > 0 && h > 0;
    char hote[200];
    NavAdresse a;
    if (w < 0) w = -w;
    if (w > 0 && h > 0) { if (w * 120 > h * 160) { tw = 160; th = 160 * h / w; } else { th = 120; tw = 120 * w / h; } if (th < 8) th = 8; if (tw < 8) tw = 8; }
    aj(x, "<div style=\"float:left;width:172px;text-align:center\"><a href=\""); ajh(x, page); aj(x, "\"><img src=\""); ajh(x, mini);
    aj(x, "\" data-g=\""); ajh(x, grande); aj(x, "\" width="); ajd(x, tw); aj(x, " height="); ajd(x, th);
    if (titre && titre[0]) { texte_seul(titre, ct, 100); aj(x, " alt=\""); ajh(x, titre); aj(x, "\""); }      /* nom du fichier enregistré */
    aj(x, "></a><br><small>");
    if (titre && titre[0]) { texte_seul(titre, ct, 42); ajh(x, titre); aj(x, "<br>"); }
    if (dire) { ajd(x, w); aj(x, " x "); ajd(x, h); }
    if (licence[0]) { if (dire) aj(x, "<br>"); ajh(x, licence); }
    hote[0] = 0;
    if (!nav_adresse(page, &a)) strcpy(hote, !strncmp(a.hote, "www.", 4) ? a.hote + 4 : a.hote);
    if (!titre) { if (strlen(hote) > 26) strcpy(hote + 24, ".."); aj(x, "<br><a href=\""); ajh(x, page); aj(x, "\">"); ajh(x, hote); aj(x, "</a>"); }
    aj(x, "</small></div>\n");
}

static void tete(Txt *x, const char *mots, const char *nom, const char *choix)
{
    aj(x, "<title>"); ajh(x, mots); aj(x, " - "); ajh(x, nom); aj(x, "</title>");
    formulaire(x, mots, choix);
}

/* « Suite -> » : la même adresse, où « nom » (« &page= ») vaut maintenant no */
static void suite(Txt *x, const char *url, const char *nom, long no)
{
    const char *p = strstr(url, nom);
    char *u = (char *)malloc(strlen(url) + 1);
    if (!u) return;
    strcpy(u, url);
    if (p) { size_t l = strlen(nom); strcpy(u + (p - url), p + l + strspn(p + l, "0123456789")); }
    aj(x, "<br clear=all><p><b><a href=\""); ajh(x, u); ajh(x, nom); ajd(x, no); aj(x, "\">"); aj(x, L("Suite ->", "More ->")); aj(x, "</a></b></p>");
    free(u);
}
static long page_apres(const char *url) { char v[12]; long k; parametre(url, "page", v, sizeof v); k = atol(v); return k < 1 ? 2 : k + 1; }
static void rien(Txt *x) { aj(x, L("<br clear=all><p>Aucune image trouvée.</p>", "<br clear=all><p>No pictures found.</p>")); }

/* Licences de Flickr, par numéro (flickr.photos.licenses.getInfo). À lire avant de publier. */
static const char *licence_flickr(const char *v)
{
    static const char *const T[] = { "", "CC BY-NC-SA", "CC BY-NC", "CC BY-NC-ND", "CC BY", "CC BY-SA", "CC BY-ND", "", "", "CC0", "", "CC BY", "CC BY-SA" };
    int k = atoi(v);
    if (v[0] < '0' || v[0] > '9') return "";
    if (!k) return L("tous droits réservés", "all rights reserved");
    if (k == 7) return L("sans droits connus", "no known copyright");
    if (k == 8 || k == 10) return L("domaine public", "public domain");
    return k > 0 && k <= 12 ? T[k] : L("CC : voir la page", "CC: see the page");
}

/* Flickr : sa page porte, pour ses propres scripts, la liste des photos en JSON */
static char *flickr(const char *url, const char *s, size_t n)
{
    static const char M[] = "\"_flickrModelRegistry\":\"photo-lite-models\"";
    static const char *const T[] = { "\"o\":{", "\"k\":{", "\"h\":{", "\"l\":{", "\"c\":{", "\"z\":{", "\"m\":{", "\"w\":{", "\"n\":{", "\"s\":{" };   /* de la plus grande à 240 pixels */
    Txt x = { NULL, 0, 0 };
    const char *fin = s + n, *p, *f;
    char q[400];
    int nb = 0;
    parametre(url, "text", q, sizeof q);
    tete(&x, q, "Images (Flickr)", "flickr");
    for (p = trouve(s, fin, M); p && nb < 60; p = f) {
        char mini[400] = "https:", grande[400] = "https:", page[300], titre[300], qui[80], v[12];
        const char *e, *t, *a = NULL, *z;
        long w = 0, h = 0;
        size_t l;
        int k;
        f = trouve(p + 20, fin, M);
        e = f ? f : fin;
        if (!(t = trouve(p, e, "\"sizes\":"))) continue;
        for (k = 0; k < 10 && !(a = trouve(t, e, T[k])); k++) ;
        if (!a || !cle(a, e, "displayUrl", grande + 6, sizeof grande - 6)) continue;
        if (cle(a, e, "width", v, sizeof v)) w = atol(v);
        if (cle(a, e, "height", v, sizeof v)) h = atol(v);
        a = trouve(t, e, T[9]);
        if (!a || !cle(a, e, "displayUrl", mini + 6, sizeof mini - 6)) strcpy(mini, grande);
        if (!strncmp(grande + 6, "http", 4)) memmove(grande, grande + 6, strlen(grande + 6) + 1);
        if (!strncmp(mini + 6, "http", 4)) memmove(mini, mini + 6, strlen(mini + 6) + 1);
        if (!cle(p, t, "pathAlias", qui, sizeof qui) || !qui[0] || !strcmp(qui, "null")) cle(p, t, "ownerNsid", qui, sizeof qui);
        if (!cle(p, t, "title", titre, sizeof titre)) titre[0] = 0;
        z = strrchr(grande, '/'); l = z ? strspn(z + 1, "0123456789") : 0;      /* « .../51565498498_fe94_b.jpg » : le numéro de la photo */
        if (l && l < 30 && qui[0]) { strcpy(page, "https://www.flickr.com/photos/"); strcat(page, qui); strcat(page, "/"); strncat(page, z + 1, l); strcat(page, "/"); }
        else strcpy(page, grande);
        cle(p, t, "license", v, sizeof v);
        vignette(&x, mini, grande, page, titre, sizeof titre, w, h, licence_flickr(v));
        nb++;
    }
    if (nb >= 20) suite(&x, url, "&page=", page_apres(url)); else if (!nb) rien(&x);
    return x.t;
}

/* NASA : https://images.nasa.gov, par son service pour programmes. Sa page de détail demande du
 * JavaScript : la vignette mène à l'image de 1920 pixels. Ce qui se glisse ou s'enregistre est
 * l'original, jusqu'à 25 Mo ; au-delà, ou en TIFF, l'image de 1920 pixels */
static char *nasa(const char *url, const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    const char *fin = s + n, *p, *f;
    char q[400];
    int nb = 0;
    parametre(url, "q", q, sizeof q);
    tete(&x, q, "Images (NASA)", "nasa");
    for (p = trouve(s, fin, "/collection.json\""); p && nb < 60; p = f) {
        char mini[NAV_URL], vue[NAV_URL], grande[NAV_URL], u[NAV_URL], titre[400], v[12];
        const char *e, *a, *t;
        long w = 0, h = 0, vw = 0, vh = 0;
        f = trouve(p + 10, fin, "/collection.json\"");
        e = f ? f : fin;
        mini[0] = vue[0] = grande[0] = 0;
        if (!cle(p, e, "title", titre, sizeof titre)) titre[0] = 0;
        t = trouve(p, e, "\"links\"");
        for (a = t ? trouve(t, e, "\"href\"") : NULL; a; ) {
            const char *b = trouve(a + 6, e, "\"href\""), *c = b ? b : e;
            long lw = 0, lh = 0, oct = 0;
            if (cle(a, c, "href", u, sizeof u) && strstr(u, "nasa.gov/")) {
                const char *m = strrchr(u, '~');
                if (cle(a, c, "width", v, sizeof v)) lw = atol(v);
                if (cle(a, c, "height", v, sizeof v)) lh = atol(v);
                if (cle(a, c, "size", v, sizeof v)) oct = atol(v);
                if (m && !strncmp(m, "~thumb", 6)) strcpy(mini, u);
                if (m && (!strcmp(m, "~orig.jpg") || !strcmp(m, "~orig.png")) && oct <= 25L * 1024 * 1024) { strcpy(grande, u); w = lw; h = lh; }
                else if (m && (!strncmp(m, "~large", 6) || (!strncmp(m, "~medium", 7) && !strstr(vue, "~large")))) { strcpy(vue, u); vw = lw; vh = lh; }
            }
            a = b;
        }
        if (!mini[0]) continue;
        if (!vue[0]) strcpy(vue, grande[0] ? grande : mini);
        if (!grande[0]) { strcpy(grande, vue); w = vw; h = vh; }
        if (w <= 0 || h <= 0) { w = -vw; h = vh; }                  /* original sans dimensions : celles de l'autre, sans les dire */
        vignette(&x, mini, grande, vue, titre, sizeof titre, w, h, "");
        nb++;
    }
    if (nb >= 40) suite(&x, url, "&page=", page_apres(url)); else if (!nb) rien(&x);
    return x.t;
}

/* ESA : la recherche de www.esa.int, sans son JavaScript ; l'original se télécharge */
static char *esa(const char *url, const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    const char *fin = s + n, *p, *f;
    char q[400];
    int nb = 0;
    parametre(url, "q", q, sizeof q);
    tete(&x, q, "Images (ESA)", "esa");
    for (p = trouve(s, fin, "\"contentType\":\"image\""); p && nb < 60; p = f) {
        char mini[NAV_URL], grande[NAV_URL], page[NAV_URL], titre[400], v[12];
        const char *e, *a, *b;
        long w = 0, h = 0;
        f = trouve(p + 10, fin, "\"contentType\":\"image\"");
        e = f ? f : fin;
        if (!cle(p, e, "title", titre, sizeof titre)) titre[0] = 0;
        a = trouve(p, e, "\"thumbnail\"");
        b = trouve(p, e, "\"cta\"");
        if (!a || !cle(a, e, "url", mini, sizeof mini)) continue;
        if (cle(a, e, "width", v, sizeof v)) w = atol(v);
        if (cle(a, e, "height", v, sizeof v)) h = atol(v);
        strcpy(grande, mini); strcpy(page, mini);
        if (b) for (a = trouve(b, e, "\"url\""); a; a = trouve(a + 5, e, "\"url\"")) {      /* « .../Hera.jpg?dl » : l'original ; « /media/hera » : la page */
            char u[NAV_URL];
            if (!cle(a, e, "url", u, sizeof u)) break;
            if (!strncmp(u, "https://", 8) && strstr(u, "?dl")) { *strstr(u, "?dl") = 0; strcpy(grande, u); }
            else if (u[0] == '/' && strlen(u) + 20 < sizeof page) { strcpy(page, "https://www.esa.int"); strcat(page, u); }
        }
        vignette(&x, mini, grande, page, titre, sizeof titre, -w, h, "");       /* celles de la vignette */
        nb++;
    }
    if (nb >= 40) suite(&x, url, "&page=", page_apres(url)); else if (!nb) rien(&x);
    return x.t;
}

/* FrogFind : ses résultats mènent à ses pages simplifiées, faites pour des navigateurs plus vieux
 * que celui-ci. Le lien va droit au site ; la page simplifiée reste à un clic, à côté. */
static char *frogfind(const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    const char *fin = s + n, *p = s, *q;
    while ((q = trouve(p, fin, "read.php?")) != NULL) {
        const char *d = q, *f;
        char v[NAV_URL * 2], u[NAV_URL];
        char g;
        while (d > p && d[-1] != '\'' && d[-1] != '"' && d[-1] != '>' && d[-1] != '<') d--;
        g = d > p ? d[-1] : 0;
        f = g == '\'' || g == '"' ? (const char *)memchr(q, g, (size_t)(fin - q)) : NULL;
        if (!f || (size_t)(f - d) >= sizeof v) { ajn(&x, p, (size_t)(q + 9 - p)); p = q + 9; continue; }
        nav_decoder(d, (size_t)(f - d), v, sizeof v);
        if (!parametre(v, "a", u, sizeof u) || strncmp(u, "http", 4) || strpbrk(u, "\"'<> ")) { ajn(&x, p, (size_t)(f - p)); p = f; continue; }
        ajn(&x, p, (size_t)(d - p)); ajh(&x, u);
        q = trouve(f, fin, "</a>");
        if (!q) { p = f; continue; }
        ajn(&x, f, (size_t)(q + 4 - f));
        aj(&x, " <small><a href=\""); ajh(&x, v); aj(&x, L("\">[texte seul]</a></small>", "\">[text only]</a></small>"));
        p = q + 4;
    }
    if (p == s) return NULL;                                        /* rien de reconnu : la page telle quelle */
    ajn(&x, p, (size_t)(fin - p));
    return x.t;
}

static long nombre(const char *p, const char *fin) { long v = 0; while (p < fin && *p >= '0' && *p <= '9' && v < 100000000L) v = v * 10 + (*p++ - '0'); return v; }

static char *commons(const char *url, const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    char q[400], v[16];
    const char *fin = s + n, *p;
    long rang, un = 0;
    int nb = 0;
    parametre(url, "gsrsearch", q, sizeof q);
    tete(&x, q, "Images (Wikimedia Commons)", "commons");
    for (p = s; (p = trouve(p, fin, "\"index\":")) != NULL; p += 8) if (!un || nombre(p + 8, fin) < un) un = nombre(p + 8, fin);     /* 1, ou 41 page suivante */
    for (rang = un; rang <= un + 50; rang++) {                      /* le JSON n'est pas dans l'ordre : on suit "index" */
        for (p = s; p + 10 < fin; p++) {
            char mini[NAV_URL], grande[NAV_URL], page[NAV_URL], lic[60];
            const char *f, *f2;
            if (*p != '"' || strncmp(p, "\"index\":", 8) || nombre(p + 8, fin) != rang) continue;
            for (f = p + 8; f + 8 < fin && strncmp(f, "\"index\":", 8); f++) ;
            if (f + 8 >= fin) f = fin;
            if (cle(p, f, "thumburl", mini, sizeof mini) && cle(p, f, "url", grande, sizeof grande)) {
                long w = 0, h = 0;
                if (cle(p, f, "width", v, sizeof v)) w = atol(v);
                if (cle(p, f, "height", v, sizeof v)) h = atol(v);
                if (!cle(p, f, "descriptionurl", page, sizeof page)) strcpy(page, grande);
                f2 = trouve(p, f, "\"LicenseShortName\"");
                if (!f2 || !cle(f2, f, "value", lic, sizeof lic)) lic[0] = 0;
                vignette(&x, mini, grande, page, NULL, 0, w, h, lic);
                nb++;
            }
            break;
        }
    }
    if (!nb) rien(&x);
    else if (cle(s, fin, "gsroffset", v, sizeof v) && atol(v) > 0) suite(&x, url, "&gsroffset=", atol(v));
    return x.t;
}

/* --- Flux RSS et Atom : une liste d'articles --------------------------------------------- */

static const char *trouve(const char *p, const char *fin, const char *mot)
{
    size_t l = strlen(mot);
    while (p + l <= fin && (p = (const char *)memchr(p, mot[0], (size_t)(fin - p) - l + 1)) != NULL) { if (!memcmp(p, mot, l)) return p; p++; }
    return NULL;
}

/* Contenu du premier élément « nom » entre p et fin, CDATA ou entités lus ; href : son attribut href (Atom) */
static int element(const char *p, const char *fin, const char *nom, char *o, size_t cap, char *href, size_t hc)
{
    char ouvre[24], ferme[24];
    const char *a, *b;
    size_t l = strlen(nom), n;
    o[0] = 0;
    strcpy(ouvre, "<"); strcat(ouvre, nom); strcpy(ferme, "</"); strcat(ferme, nom);
    for (;; p++) {
        if (!(p = trouve(p, fin, ouvre))) return 0;
        if (p + l + 1 < fin && strchr(">/ \t\r\n", p[l + 1])) break;
    }
    if (!(a = (const char *)memchr(p, '>', (size_t)(fin - p)))) return 0;
    if (href) nav_att(p + l + 1, a, "href", href, hc);
    if (a[-1] == '/') return 1;
    for (a++; a < fin && (unsigned char)*a <= ' '; a++) ;
    if (fin - a > 9 && !memcmp(a, "<![CDATA[", 9)) {
        a += 9;
        if (!(b = trouve(a, fin, "]]>"))) return 0;
        n = (size_t)(b - a) < cap ? (size_t)(b - a) : cap - 1;
        memcpy(o, a, n); o[n] = 0;
    } else { if (!(b = trouve(a, fin, ferme))) return 0; nav_decoder(a, (size_t)(b - a), o, cap); }
    return 1;
}

/* HTML -> texte court sur une ligne, coupé entre deux mots */
static void texte_seul(char *s, size_t cap, size_t max)
{
    char *t = (char *)malloc(strlen(s) + 1), *o = s;
    const char *p;
    int blanc = 1;
    if (!t) { s[0] = 0; return; }
    for (p = s, o = t; *p; ) {
        if (*p == '<' && (p[1] == '/' || p[1] == '!' || (p[1] | 32) >= 'a')) { while (*p && *p != '>') p++; if (*p) p++; if (!blanc) { *o++ = ' '; blanc = 1; } continue; }
        if ((unsigned char)*p <= ' ') { if (!blanc) { *o++ = ' '; blanc = 1; } p++; continue; }
        *o++ = *p++; blanc = 0;
    }
    *o = 0;
    nav_decoder(t, strlen(t), s, cap);
    free(t);
    if (strlen(s) > max) { size_t k = max; while (k && s[k] != ' ') k--; strcpy(s + k, "..."); }
}

static char *flux(const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    const char *fin = s + n, *p, *f;
    const char *bal = trouve(s, fin, "<item") ? "<item" : "<entry", *ferme = bal[1] == 'i' ? "</item" : "</entry";
    size_t cap = 6000;
    char *v = (char *)malloc(cap), lien[NAV_URL], date[60];
    int nb = 0;
    if (!v) return NULL;
    p = trouve(s, fin, bal);
    element(s, p ? p : fin, "title", v, cap, NULL, 0); texte_seul(v, cap, 120);
    aj(&x, "<title>"); ajh(&x, v); aj(&x, "</title><h1>"); ajh(&x, v); aj(&x, "</h1>\n");
    for (; p && nb < 60; p = trouve(f, fin, bal), nb++) {
        if (!(f = trouve(p, fin, ferme))) f = fin;
        lien[0] = 0;
        element(p, f, "link", v, cap, lien, sizeof lien);
        if (!lien[0]) { texte_seul(v, cap, NAV_URL - 8); strncpy(lien, v, sizeof lien - 1); lien[sizeof lien - 1] = 0; }
        element(p, f, "title", v, cap, NULL, 0); texte_seul(v, cap, 200);
        aj(&x, "<h3><a href=\""); ajh(&x, lien); aj(&x, "\">"); ajh(&x, v[0] ? v : lien); aj(&x, "</a></h3><p>");
        if (element(p, f, "pubDate", date, sizeof date, NULL, 0) || element(p, f, "dc:date", date, sizeof date, NULL, 0) ||
            element(p, f, "updated", date, sizeof date, NULL, 0) || element(p, f, "published", date, sizeof date, NULL, 0)) {
            const char *d = strstr(date, ", ") ? strstr(date, ", ") + 2 : date;      /* « Thu, 25 Dec 2026 08:00 » ; « 2026-12-25T08:00Z » */
            aj(&x, "<small>"); { char c[12]; size_t k = strcspn(d, "T"); if (d == date && k > 10) k = 10; if (d != date || k > 11) k = 11; strncpy(c, d, k); c[k] = 0; ajh(&x, c); } aj(&x, "</small><br>");
        }
        if (element(p, f, "description", v, cap, NULL, 0) || element(p, f, "summary", v, cap, NULL, 0) || element(p, f, "content", v, cap, NULL, 0)) { texte_seul(v, cap, 320); ajh(&x, v); }
        aj(&x, "</p>\n");
    }
    free(v);
    return x.t;
}

/* jeu : le « charset » annoncé ; à la sortie, celui du HTML rendu */
char *nav_resultats(const char *url, const char *s, size_t n, const char **jeu)
{
    const char *f = s + (n < 1500 ? n : 1500);
    char *h = NULL;
    if (trouve(s, f, "<rss") || trouve(s, f, "<feed") || trouve(s, f, "<rdf:RDF")) return flux(s, n);
    if (strstr(url, "www.flickr.com/search/")) h = flickr(url, s, n);
    else if (strstr(url, "images-api.nasa.gov/search")) h = nasa(url, s, n);
    else if (strstr(url, "www.esa.int/api/search")) h = esa(url, s, n);
    else if (strstr(url, "commons.wikimedia.org/w/api.php")) h = commons(url, s, n);
    else if (strstr(url, "frogfind.com/?")) return frogfind(s, n);  /* même jeu de caractères */
    if (h) *jeu = "utf-8";
    return h;
}
