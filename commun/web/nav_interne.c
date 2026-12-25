/* nav_interne.c - pages internes (plume:...), moteurs de recherche, planches d'images, flux RSS.
 *
 * Ces pages sont du HTML ordinaire, lu par le même moteur que le web : la
 * planche de vignettes n'a donc aucun code d'affichage à elle. */
#include <string.h>
#include <stdlib.h>
#include "nav_page.h"
#include "../../plume/src/texte.h"

char nav_page_recherche[NAV_URL] = "";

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

static const struct { const char *code, *fr, *en, *url; } MOT[] = {
    {"ddg",     "DuckDuckGo",                 "DuckDuckGo",                "https://lite.duckduckgo.com/lite/?q="},
    {"frog",    "FrogFind",                   "FrogFind",                  "http://frogfind.com/?q="},
    {"bing",    "Bing",                       "Bing",                      "https://www.bing.com/search?q="},
    {"wiki",    "Wikipédia",        "Wikipedia",                 "https://fr.wikipedia.org/w/index.php?search="},
    {"bingimg", "Images : Bing",              "Images: Bing",              "https://www.bing.com/images/search?q="},
    {"commons", "Images : Wikimedia Commons", "Images: Wikimedia Commons",
     "https://commons.wikimedia.org/w/api.php?action=query&format=json&formatversion=2&generator=search&gsrnamespace=6"
     "&gsrlimit=40&prop=imageinfo&iiprop=url%7Csize%7Cmime&iiurlwidth=250&gsrsearch="},
};
#define NB_MOT ((int)(sizeof MOT / sizeof MOT[0]))
static char dernier[12] = "ddg";                    /* le choix reste d'une recherche à l'autre */

void nav_recherche(const char *mots, char *url, size_t cap)
{
    const char *b = nav_page_recherche[0] ? nav_page_recherche : MOT[0].url;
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
    aj(x, L("<p>Tapez aussi vos mots, ou une adresse, directement dans le champ du haut.</p>"
            "<h3>Quelques sites</h3>",
            "<p>You can also type words, or an address, straight into the field at the top.</p><h3>A few sites</h3>"));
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

/* Une case : vignette (lien vers l'image, gardée pour l'enregistrement en pleine taille), dimensions, site */
static void vignette(Txt *x, const char *mini, const char *grande, const char *page, long w, long h)
{
    long tw = 160, th = 120;
    char hote[200];
    NavAdresse a;
    if (w > 0 && h > 0) { if (w * 120 > h * 160) { tw = 160; th = 160 * h / w; } else { th = 120; tw = 120 * w / h; } if (th < 8) th = 8; if (tw < 8) tw = 8; }
    aj(x, "<div style=\"float:left;width:172px;text-align:center\"><a href=\""); ajh(x, grande); aj(x, "\"><img src=\"");
    /* Bing répartit ses vignettes sur quatre serveurs identiques : toutes au même,
     * deux liaisons suffisent au lieu de vingt-cinq (autant de poignées de main en moins) */
    if (strstr(mini, ".mm.bing.net/")) { aj(x, "https://tse1"); ajh(x, strstr(mini, ".mm.bing.net/")); } else ajh(x, mini);
    if (strstr(mini, "bing.net/")) { aj(x, "&amp;w="); ajd(x, tw * 5 / 4); aj(x, "&amp;h="); ajd(x, th * 5 / 4); }
    aj(x, "\" data-g=\""); ajh(x, grande); aj(x, "\" width="); ajd(x, tw); aj(x, " height="); ajd(x, th); aj(x, "></a><br><small>");
    if (w > 0 && h > 0) { ajd(x, w); aj(x, " x "); ajd(x, h); aj(x, "<br>"); }
    hote[0] = 0;
    if (!nav_adresse(page, &a)) strcpy(hote, !strncmp(a.hote, "www.", 4) ? a.hote + 4 : a.hote);
    if (strlen(hote) > 26) strcpy(hote + 24, "..");
    aj(x, "<a href=\""); ajh(x, page); aj(x, "\">"); ajh(x, hote); aj(x, "</a></small></div>\n");
}

static void tete(Txt *x, const char *mots, const char *nom, const char *choix)
{
    aj(x, "<title>"); ajh(x, mots); aj(x, " - "); ajh(x, nom); aj(x, "</title>");
    formulaire(x, mots, choix);
}

static char *bing(const char *url, const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    char q[400], prem[12];
    const char *p = s, *fin = s + n;
    int nb = 0;
    long debut;
    parametre(url, "q", q, sizeof q); parametre(url, "first", prem, sizeof prem);
    debut = atol(prem); if (debut < 1) debut = 1;
    tete(&x, q, "Images (Bing)", "bingimg");
    while (p + 20 < fin && nb < 60) {
        const char *m, *f;
        char *js; size_t k;
        char mini[600], grande[NAV_URL], page[NAV_URL];
        long w = 0, h = 0;
        p = (const char *)memchr(p, 'm', (size_t)(fin - p));       /* attribut m="{...}" */
        if (!p || p + 10 >= fin) break;
        if (strncmp(p, "m=\"{&quot;", 10)) { p++; continue; }
        m = p + 3;
        f = (const char *)memchr(m, '"', (size_t)(fin - m));
        if (!f) break;
        js = (char *)malloc((size_t)(f - m) + 1);
        if (!js) break;
        k = nav_decoder(m, (size_t)(f - m), js, (size_t)(f - m) + 1);
        if (cle(js, js + k, "murl", grande, sizeof grande) && cle(js, js + k, "turl", mini, sizeof mini)) {
            const char *z = f, *zf = fin - f > 1600 ? f + 1600 : fin;
            if (!cle(js, js + k, "purl", page, sizeof page)) strcpy(page, grande);
            for (; z + 6 < zf; z++) { if (!strncmp(z, "expw=", 5)) w = atol(z + 5); else if (!strncmp(z, "exph=", 5)) h = atol(z + 5); if (w && h) break; }
            vignette(&x, mini, grande, page, w, h);
            nb++;
        }
        free(js);
        p = f;
    }
    aj(&x, "<br clear=all>");
    if (nb) {
        aj(&x, "<p><b><a href=\"https://www.bing.com/images/search?q=");
        { char u[1300]; u[0] = 0; nav_url_ajout(u, sizeof u, q); aj(&x, u); }
        aj(&x, "&amp;first="); ajd(&x, debut + nb); if (strstr(url, "setlang=en")) aj(&x, "&amp;setlang=en"); aj(&x, "\">"); aj(&x, L("Suite ->", "More ->")); aj(&x, "</a></b></p>");
    } else if (!strstr(url, "setlang=")) {              /* rien dans cette langue : une seconde demande, élargie à l'anglais */
        aj(&x, "<meta http-equiv=refresh content=\"0;url="); ajh(&x, url); aj(&x, "&amp;setlang=en\">");
        aj(&x, L("<p>Rien pour le moment : recherche élargie...</p>", "<p>Nothing yet: widening the search...</p>"));
    } else aj(&x, L("<p>Bing n'a donné aucune image. Il refuse parfois un navigateur qu'il ne connaît pas : essayez Wikimedia Commons dans la liste.</p>",
                    "<p>Bing returned no pictures. It sometimes refuses a browser it does not know: try Wikimedia Commons in the list.</p>"));
    return x.t;
}

static char *commons(const char *url, const char *s, size_t n)
{
    Txt x = { NULL, 0, 0 };
    char q[400];
    const char *fin = s + n, *p;
    int rang, nb = 0;
    parametre(url, "gsrsearch", q, sizeof q);
    tete(&x, q, "Images (Wikimedia Commons)", "commons");
    for (rang = 1; rang <= 50; rang++) {                            /* le JSON n'est pas dans l'ordre : on suit "index" */
        for (p = s; p + 10 < fin; p++) {
            char mini[NAV_URL], grande[NAV_URL], page[NAV_URL], v[16];
            const char *f;
            if (*p != '"' || strncmp(p, "\"index\":", 8) || atoi(p + 8) != rang) continue;
            for (f = p + 8; f + 8 < fin && strncmp(f, "\"index\":", 8); f++) ;
            if (f + 8 >= fin) f = fin;
            if (cle(p, f, "thumburl", mini, sizeof mini) && cle(p, f, "url", grande, sizeof grande)) {
                long w = 0, h = 0;
                if (cle(p, f, "width", v, sizeof v)) w = atol(v);
                if (cle(p, f, "height", v, sizeof v)) h = atol(v);
                if (!cle(p, f, "descriptionurl", page, sizeof page)) strcpy(page, grande);
                vignette(&x, mini, grande, page, w, h);
                nb++;
            }
            break;
        }
    }
    aj(&x, "<br clear=all>");
    if (!nb) aj(&x, L("<p>Aucune image trouvée.</p>", "<p>No pictures found.</p>"));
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
    if (strstr(url, "bing.com/images/search")) h = bing(url, s, n);
    else if (strstr(url, "commons.wikimedia.org/w/api.php")) h = commons(url, s, n);
    if (h) *jeu = "utf-8";
    return h;
}
