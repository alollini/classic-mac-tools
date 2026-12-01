/* test_web.c - web_doc.c sous Linux (voir web.sh) : pages types et attentes.
 * Les échantillons imitent fidèlement ce que renvoient les vrais serveurs :
 * API de Wikipédia (action=parse, formatversion=2), page WordPress (comme
 * Spaceflight Now), flux RSS avec content:encoded, JSON de RocketLaunch.Live. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_doc.h"
#include "texte.h"

static int echecs, essais;
#define VERIFIE(c, m) do { essais++; if (c) printf("ok   : %s\n", m); else { printf("ÉCHEC : %s\n", m); echecs++; } } while (0)

static char u8[300000];
static const char *texte(const WebDoc *d)               /* MacRoman -> UTF-8, CR -> LF */
{
    size_t m = mr_vers_utf8(d->t, (size_t)d->n, u8, sizeof u8 - 1), i;
    u8[m] = 0;
    for (i = 0; i < m; i++) if (u8[i] == '\r') u8[i] = '\n';
    return u8;
}
static int a(const WebDoc *d, const char *s) { return strstr(texte(d), s) != NULL; }
static long ou(const WebDoc *d, const char *s)          /* décalage MacRoman du texte s (ASCII) */
{
    long i, l = (long)strlen(s);
    for (i = 0; i + l <= d->n; i++) if (!memcmp(d->t + i, s, (size_t)l)) return i;
    return -1;
}
static int style_a(const WebDoc *d, long off)
{
    long i;
    int st = 0;
    for (i = 0; i < d->nr && d->runs[i].debut <= off; i++) st = d->runs[i].style;
    return st;
}
static const char *lien_de(const WebDoc *d, const char *s) { long o = ou(d, s); return o < 0 ? NULL : web_lien(d, o + 1); }
static int image(const WebDoc *d, const char *g)
{
    int i;
    for (i = 0; i < d->ni; i++) if (strstr(d->pool + d->img[i].grand, g)) return i;
    return -1;
}

static char *lire(const char *f, size_t *n)
{
    FILE *e = fopen(f, "rb");
    char *b;
    long l;
    if (!e) { perror(f); exit(2); }
    fseek(e, 0, SEEK_END); l = ftell(e); fseek(e, 0, SEEK_SET);
    b = malloc((size_t)l + 1);
    *n = fread(b, 1, (size_t)l, e);
    b[*n] = 0;
    fclose(e);
    return b;
}

int main(int argc, char **argv)
{
    WebDoc d, v;
    size_t n;
    char *s, chemin[512];
    int manque;
    const char *x;
    const char *rep = argc > 1 ? argv[1] : "tests/web";

    /* 1. Wikipédia : article par l'API ------------------------------------ */
    snprintf(chemin, sizeof chemin, "%s/wiki_parse.json", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_wiki_article(&d, s, n, &manque, "en") == 0 && !manque, "Wikipédia : article lu");
    VERIFIE(a(&d, "Falcon 9") && style_a(&d, ou(&d, "Falcon 9")) == ST_GRAND, "titre de l'article en grand");
    VERIFIE(a(&d, "est un lanceur") && a(&d, "réutilisable"), "texte et accents (MacRoman)");
    VERIFIE(!a(&d, ".mw-parser-output") && !a(&d, "modifier le code"), "styles et liens « modifier » sautés");
    VERIFIE(!a(&d, "[1]") && !a(&d, "Notes et références"), "appels de notes et liste des références sautés");
    VERIFIE(a(&d, "Historique") && a(&d, "Débuts"), "intertitre suivi d'un sous-intertitre gardé");
    VERIFIE(!a(&d, "Palette Lanceurs"), "boîte de navigation sautée");
    VERIFIE(a(&d, "Constructeur | SpaceX"), "infobox : cellules séparées par |");
    VERIFIE(style_a(&d, ou(&d, "Historique")) == ST_TITRE, "intertitre en gras");
    x = lien_de(&d, "SpaceX est");
    VERIFIE(lien_de(&d, "Elon Musk") && !strcmp(lien_de(&d, "Elon Musk"), "wiki:Elon Musk"), "lien interne -> wiki:Elon Musk");
    VERIFIE(lien_de(&d, "Cap Canaveral") && !strcmp(lien_de(&d, "Cap Canaveral"), "wiki:Cap Canaveral"), "lien ./Titre (Parsoid) -> wiki:");
    VERIFIE(!lien_de(&d, "Merlin 2"), "lien rouge (article absent) : texte seul");
    VERIFIE(lien_de(&d, "site officiel") && !strcmp(lien_de(&d, "site officiel"), "https://www.spacex.com/vehicles/falcon-9/"),
            "lien externe absolu");
    VERIFIE(style_a(&d, ou(&d, "Elon Musk") + 2) == ST_LIEN, "lien souligné (style lien)");
    VERIFIE(image(&d, "File:Falcon 9 Demo-2 Launch.jpg") >= 0, "image de vignette -> titre de fichier (Commons)");
    VERIFIE(image(&d, "File:Logo SpaceX.svg") >= 0, "SVG gardé pour Wikipédia (rendu PNG par Commons)");
    VERIFIE(image(&d, "Flag") < 0, "petites icônes (drapeaux) écartées");
    VERIFIE(a(&d, "Premier vol d'un Falcon 9"), "légende d'image gardée");
    VERIFIE(a(&d, "\xE2\x80\xA2 Falcon 9 v1.0") && a(&d, "\xE2\x80\xA2 Falcon 9 Block 5"), "liste à puces");
    {   /* d17 : même article dans l'autre langue, sous le titre */
        long o = ou(&d, "Version anglaise : Falcon 9");
        const char *c = o >= 0 ? web_lien(&d, o + 20) : NULL;
        VERIFIE(c && !strcmp(c, "https://en.wikipedia.org/wiki/Falcon_9") && o < ou(&d, "est un lanceur"),
                "lien « Version anglaise » sous le titre");
        VERIFIE(!a(&d, "Deutsch"), "les autres langues ne sont pas listées");
    }
    (void)x;
    {   /* pages : tranche et liens recalés */
        long b = web_fin_page(&d, 0);
        VERIFIE(b == d.n, "article court : une seule page");
        VERIFIE(web_tranche(&d, 10, d.n, &v) == 0 && v.n == d.n - 10, "tranche copiée");
        x = lien_de(&v, "Elon Musk");
        VERIFIE(x && !strcmp(x, "wiki:Elon Musk"), "tranche : liens recalés");
        web_liberer(&v);
        web_init(&v);
        web_lien_texte(&v, "Suivante", "page:2");
        web_ligne(&v, 2);
        VERIFIE(web_ajouter(&v, &d, 10, d.n) == 0 && v.n == d.n - 10 + 10, "ajout après une barre de navigation");
        x = lien_de(&v, "Elon Musk");
        VERIFIE(x && !strcmp(x, "wiki:Elon Musk") && !strcmp(lien_de(&v, "Suivante"), "page:2"),
                "ajout : liens recalés, barre gardée");
        web_liberer(&v);
    }
    {   /* long document : pages contiguës, chacune assez courte pour TextEdit */
        WebDoc g;
        char *h = malloc(400000);
        long a0 = 0, b0, pages = 0, liens = 0, i;
        int ok = 1;
        size_t o = 0;
        for (i = 0; i < 1500; i++)
            o += (size_t)sprintf(h + o, "<p>Paragraphe %ld : le lanceur <a href=\"/wiki/L%ld\">lien %ld</a> vole.</p>", i, i, i);
        web_init(&g);
        web_html(&g, h, o, "https://fr.wikipedia.org/wiki/X", WEB_FRAGMENT | WEB_WIKI);
        while (a0 < g.n) {
            b0 = web_fin_page(&g, a0);
            if (b0 <= a0 || b0 - a0 > WEB_PAGE_MAX || (b0 < g.n && g.t[b0 - 1] != '\r')) ok = 0;
            web_tranche(&g, a0, b0, &v);
            liens += v.nl;
            web_liberer(&v);
            a0 = b0; pages++;
        }
        VERIFIE(ok && pages > 1 && a0 == g.n, "long document : pages contiguës, coupées en fin de ligne");
        VERIFIE(liens >= 1500 && liens <= 1500 + pages, "long document : aucun lien perdu");
        web_liberer(&g);
        free(h);
    }
    web_liberer(&d);
    free(s);

    snprintf(chemin, sizeof chemin, "%s/wiki_absent.json", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_wiki_article(&d, s, n, &manque, "en") < 0 && manque, "article absent reconnu (pour chercher)");
    web_liberer(&d); free(s);

    snprintf(chemin, sizeof chemin, "%s/wiki_search.json", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_wiki_resultats(&d, s, n, "starship", NULL, NULL) == 0 && a(&d, "Recherche : starship"), "recherche Wikipédia");
    VERIFIE(lien_de(&d, "Starship (SpaceX)") && !strcmp(lien_de(&d, "Starship (SpaceX)"), "wiki:Starship (SpaceX)"), "résultat -> lien wiki:");
    VERIFIE(a(&d, "lanceur super-lourd") && !a(&d, "searchmatch"), "extrait sans balises");
    free(s);
    snprintf(chemin, sizeof chemin, "%s/wiki_search_en.json", rep);
    s = lire(chemin, &n);
    VERIFIE(web_wiki_resultats(&d, s, n, "starship", "en.wikipedia.org", "Wikipedia en anglais") == 0 &&
            style_a(&d, ou(&d, "Wikipedia en anglais")) == ST_TITRE && ou(&d, "Wikipedia en anglais") > ou(&d, "Super Heavy"),
            "d17 : résultats anglais ajoutés à la suite, sous leur titre");
    VERIFIE(lien_de(&d, "Starship HLS") && !strcmp(lien_de(&d, "Starship HLS"), "https://en.wikipedia.org/wiki/Starship_HLS"),
            "résultat anglais -> adresse entière (l'autre Wikipédia)");
    VERIFIE(ou(&d, "Recherche : starship") == 0 && ou(&d, "Recherche :") == ou(&d, "Recherche : starship"), "un seul titre « Recherche »");
    web_liberer(&d); free(s);
    snprintf(chemin, sizeof chemin, "%s/wiki_parse.json", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_wiki_article(&d, s, n, &manque, NULL) == 0 && !a(&d, "Version anglaise"), "sans autre langue demandée : pas de lien");
    web_liberer(&d); free(s);

    /* 2. Page WordPress (Spaceflight Now) ---------------------------------- */
    snprintf(chemin, sizeof chemin, "%s/article.html", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_html(&d, s, n, "https://spaceflightnow.com/2026/11/27/live-coverage-falcon-9/", WEB_PAGE) == 0, "page lue");
    VERIFIE(!strcmp(d.titre, "Live coverage: SpaceX to launch Starlink satellites \xE2\x80\x93 Spaceflight Now"), "titre de la page (entités)");
    VERIFIE(a(&d, "SpaceX is preparing") && a(&d, "Liftoff is set"), "contenu principal");
    VERIFIE(!a(&d, "Subscribe to our newsletter") && !a(&d, "Home | News") && !a(&d, "All rights reserved"),
            "menus, pied de page, encarts sautés");
    VERIFIE(!a(&d, "var ga") && !a(&d, "font-family"), "scripts et styles sautés");
    VERIFIE(!a(&d, "Share this:"), "boutons de partage sautés");
    x = lien_de(&d, "Starlink mission");
    VERIFIE(x && !strcmp(x, "https://spaceflightnow.com/tag/starlink/"), "lien relatif /tag/... rendu absolu");
    x = lien_de(&d, "launch schedule");
    VERIFIE(x && !strcmp(x, "https://spaceflightnow.com/2026/11/27/launch-schedule/"), "lien relatif au dossier");
    VERIFIE(image(&d, "Falcon9-Starlink-1-scaled.jpg") >= 0, "image : l'original vient du lien <a href>");
    {
        int k = image(&d, "Falcon9-Starlink-1-scaled.jpg");
        VERIFIE(k >= 0 && strstr(d.pool + d.img[k].petit, "-300x200.jpg"), "vignette tirée du srcset (300w)");
    }
    VERIFIE(image(&d, "pixel.gif") < 0, "pixel espion 1x1 écarté");
    VERIFIE(image(&d, "lazy-photo.webp") >= 0, "image chargée plus tard (data-src) trouvée");
    VERIFIE(a(&d, "1. Static fire") && a(&d, "2. Rollout"), "liste numérotée");
    VERIFIE(a(&d, "Falcon 9 lifts off from pad 40.") && style_a(&d, ou(&d, "lifts off")) == ST_AVIS, "légende en discret");
    VERIFIE(a(&d, "T-0 | 03:14 UTC"), "tableau");
    VERIFIE(style_a(&d, ou(&d, "$ launch --now")) == ST_CODE && a(&d, "$ launch --now\n  --pad 40"), "bloc <pre> : Monaco, lignes gardées");
    VERIFIE(a(&d, "Weather is 90% \xE2\x80\x9C" "go\xE2\x80\x9D"), "guillemets typographiques (entités)");
    web_liberer(&d); free(s);

    /* 3. Flux RSS --------------------------------------------------------- */
    snprintf(chemin, sizeof chemin, "%s/feed.xml", rep);
    s = lire(chemin, &n);
    VERIFIE(web_rss_nombre(s, n) == 2, "flux : 2 articles");
    web_init(&d);
    VERIFIE(web_rss_liste(&d, s, n, "Spaceflight Now") == 0, "liste des articles");
    x = lien_de(&d, "Starship flight 12");
    VERIFIE(x && !strcmp(x, "sfn:01"), "titre -> lien vers l'article (sfn:01)");
    VERIFIE(a(&d, "SpaceX\xE2\x80\x99s Falcon 9") && a(&d, "Fri, 27 Nov 2026 22:10:00 \xE2\x80\x94 Will Robinson-Smith"),
            "titre (entités), date et auteur");
    VERIFIE(a(&d, "A Falcon 9 rocket will launch") && !a(&d, "mh-excerpt-more"), "résumé sans balises");
    web_liberer(&d);
    web_init(&d);
    VERIFIE(web_rss_article(&d, s, n, 0) == 0, "article 0 en entier");
    VERIFIE(a(&d, "The rocket\xE2\x80\x99s first stage") && image(&d, "booster-landing.jpg") >= 0, "corps de l'article (CDATA) et son image");
    VERIFIE(lien_de(&d, "Liste des articles") && !strcmp(lien_de(&d, "Liste des articles"), "sfn:liste"), "retour à la liste");
    x = lien_de(&d, "Lire sur le site");
    VERIFIE(x && !strcmp(x, "https://spaceflightnow.com/2026/11/27/live-coverage-falcon-9/"), "lien vers le site");
    VERIFIE(!a(&d, "youtube"), "vidéo (iframe) sautée");
    {
        char u[300];
        VERIFIE(!web_rss_lien(s, n, 1, u, sizeof u) && !strcmp(u, "https://spaceflightnow.com/2026/11/26/starship-12/"),
                "adresse de l'article 1");
        VERIFIE(web_rss_trouver(s, n, "https://spaceflightnow.com/2026/11/26/starship-12/") == 1 &&
                web_rss_trouver(s, n, "https://spaceflightnow.com/autre/") == -1, "article retrouvé par son adresse");
    }
    web_liberer(&d); free(s);

    /* 4. RocketLaunch.Live ------------------------------------------------ */
    snprintf(chemin, sizeof chemin, "%s/rll.json", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_rll(&d, s, n) == 0, "RocketLaunch.Live lu");
    VERIFIE(a(&d, "Dec 01 \xE2\x80\x94 Starlink Group 12-7") && style_a(&d, ou(&d, "Starlink Group")) == ST_TITRE, "date et nom");
    VERIFIE(a(&d, "Lanceur : Falcon 9 (SpaceX)") && a(&d, "Site : SLC-40, Cape Canaveral SFS, United States"), "lanceur, site");
    VERIFIE(a(&d, "Heure (UTC) : 2026-12-01T03:14Z") && a(&d, "Mission : Starlink Group 12-7"), "heure et mission");
    VERIFIE(a(&d, "Dec 04 \xE2\x80\x94 CSG-3") && a(&d, "Lanceur : Vega-C (Arianespace)"), "second lancement (sans heure)");
    VERIFIE(a(&d, "Data by RocketLaunch.Live"), "mention demandée par RocketLaunch.Live");
    web_liberer(&d); free(s);

    {   /* adresses relatives */
        char o[300];
        VERIFIE(!web_absolu("https://a.fr/x/y.html?p=1", "?p=2", 4, o, sizeof o) && !strcmp(o, "https://a.fr/x/y.html?p=2") &&
                !web_absolu("https://a.fr/x/", "?p=2", 4, o, sizeof o) && !strcmp(o, "https://a.fr/x/?p=2") &&
                !web_absolu("https://a.fr", "b.html", 6, o, sizeof o) && !strcmp(o, "https://a.fr/b.html") &&
                !web_absolu("https://a.fr/x/y", "//cdn.b.fr/i.jpg", 16, o, sizeof o) && !strcmp(o, "https://cdn.b.fr/i.jpg") &&
                !web_absolu("https://a.fr/x/y", "/z#t", 4, o, sizeof o) && !strcmp(o, "https://a.fr/z") &&
                web_absolu("https://a.fr/", "javascript:void(0)", 18, o, sizeof o) != 0, "adresses relatives (?, //, /, fragment)");
    }

    /* 5. Windows-1252, listes imbriquées, adresses --------------------------- */
    snprintf(chemin, sizeof chemin, "%s/latin.html", rep);
    s = lire(chemin, &n);
    web_init(&d);
    VERIFIE(web_html(&d, s, n, "https://exemple.fr/a/b/page.html", WEB_PAGE) == 0, "page Windows-1252 lue");
    VERIFIE(a(&d, "Fus\xC3\xA9" "e \xE2\x80\x93 \xC2\xAB essai \xC2\xBB \xE2\x82\xAC"), "Windows-1252 -> MacRoman (é, –, « », €)");
    VERIFIE(a(&d, "\xE2\x80\xA2 un\n\xC2\xA0\xC2\xA0\xC2\xA0\xE2\x80\xA2 un-a"), "liste imbriquée en retrait");
    x = lien_de(&d, "haut");
    VERIFIE(x && !strcmp(x, "https://exemple.fr/a/index.html"), "lien ../index.html");
    VERIFIE(!lien_de(&d, "ancre") && !lien_de(&d, "courriel"), "ancre et mailto : pas des liens");
    web_liberer(&d); free(s);

    printf("\n%d essais, %d échec(s)\n", essais, echecs);
    return echecs != 0;
}
