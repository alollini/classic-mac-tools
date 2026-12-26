/* recherche_test.c - formulaires (POST, cases tenues par une image) et planches d'images.
 * Depuis la racine du dépôt :
 *   gcc -fsanitize=address,undefined -Icommun/web -Icommun plumeweb/tests/recherche_test.c commun/web/nav_interne.c \
 *       commun/web/nav_url.c commun/web/nav_html.c commun/web/nav_doc.c commun/web/nav_css.c plume/src/texte.c -o /tmp/rech_t && /tmp/rech_t */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nav_page.h"
void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void *cv_mem_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }
void cv_mem_free(void *p) { free(p); }

static int echecs, faits;
static void ok(int v, const char *quoi) { faits++; if (!v) { echecs++; printf("ÉCHEC : %s\n", quoi); } }
static void egal(const char *a, const char *b, const char *quoi) { faits++; if (strcmp(a, b)) { echecs++; printf("ÉCHEC : %s\n   obtenu « %s »\n   voulu  « %s »\n", quoi, a, b); } }

/* La page de vérification de DuckDuckGo, en petit : neuf cases cachées par le style, chacune derrière une image */
static const char PAGE[] =
    "<style>.c{display:none}.m{display:none}img{width:100%}.b{width:96px}</style>"
    "<form action=\"//ddg.test/a.js?q=deux mots\" method=\"POST\"><input type=hidden name=jeton value=\"a-1\"><input type=text name=miel class=m>"
    "<label><input type=checkbox class=c name=i_1><div class=b><img src=\"/1.jpg\"></div></label>"
    "<label><input type=checkbox class=c name=i_2><div class=b><img src=\"/2.jpg\"></div></label>"
    "<input type=radio name=t value=p id=tp><label for=tp>Petite</label> <input type=radio name=t value=g id=tg checked><label for=tg>Grande</label>"
    "<input type=checkbox class=c id=menu><label for=menu>Menu</label><button name=envoi value=42>Envoyer</button></form>"
    "<form method=get action=/x><input name=q value=1></form>";

static void formulaires(void)
{
    NavReduit r; NavDoc d; NavCss *css = nav_css_creer(); char *s; char u[NAV_URL * 2]; long k, bouton = -1; int n = 0;
    ok(!nav_reduire(&r, PAGE, sizeof PAGE - 1, NULL), "réduction");
    if (r.css) nav_css_lire(css, r.css, r.css_n, NULL, NULL);
    ok(!nav_doc_lire(&d, r.t, r.n, css), "lecture");
    ok(d.nf == 2 && d.form[0].poste == 1 && d.form[1].poste == 0, "method=\"POST\" est un envoi par POST, get non");
    for (k = 0; k < d.nc; k++) { if (d.ch[k].genre == CH_CASE) n++; if (d.ch[k].genre == CH_BOUTON) bouton = k; }
    ok(n == 2, "les deux cases à image se montrent, celle du menu (sans nom) non");
    ok(d.ne == 4 && d.etiq[0].i1 - d.etiq[0].i0 == 1 && d.ch[d.etiq[0].ch].genre == CH_CASE && d.ch[d.etiq[2].ch].genre == CH_RADIO, "chaque <label> a son contrôle");
    s = nav_form_donnees(&d, 0, bouton);
    egal(s ? s : "", "jeton=a-1&miel=&t=g&envoi=42", "rien de coché"); free(s);
    d.ch[d.etiq[1].ch].coche = 1;
    s = nav_form_donnees(&d, 0, bouton);
    egal(s ? s : "", "jeton=a-1&miel=&i_2=on&t=g&envoi=42", "seconde image cochée"); free(s);
    ok(!nav_absolue("https://lite.ddg.test/lite/?q=a", d.pool + d.form[0].action, u, sizeof u), "adresse du formulaire");
    egal(u, "https://ddg.test/a.js?q=deux%20mots", "son espace est encodé");
    nav_doc_liberer(&d); nav_css_liberer(css); nav_reduit_liberer(&r);
}

static void planche(const char *url, const char *recu, const char *quoi, const char *const *mots)
{
    const char *jeu = ""; size_t n = strlen(recu); char *b = malloc(n), *h; int k;
    memcpy(b, recu, n); h = nav_resultats(url, b, n, &jeu);          /* sans zéro final : comme une réponse */
    ok(h != NULL, quoi);
    for (k = 0; h && mots[k]; k++) { faits++; if (!strstr(h, mots[k])) { echecs++; printf("ÉCHEC : %s, il manque « %s » dans :\n%s\n", quoi, mots[k], h); } }
    for (; n > 0; n = n * 9 / 10) { char *c = malloc(n), *z; memcpy(c, recu, n); z = nav_resultats(url, c, n, &jeu); free(z); free(c); }     /* réponse coupée */
    free(h); free(b);
}
#define L(...) (const char *const[]){ __VA_ARGS__, NULL }

static void moteurs(void)
{
    char u[NAV_URL * 2]; char *h;
    nav_recherche("crew-12 é&", u, sizeof u); egal(u, "http://frogfind.com/?q=crew-12+%C3%A9%26", "mots tapés dans le champ d'adresse : FrogFind");
    strcpy(nav_page_recherche, "https://www.mojeek.com/search?q=");
    nav_recherche("a b", u, sizeof u); egal(u, "https://www.mojeek.com/search?q=a+b", "ou le moteur des Préférences"); nav_page_recherche[0] = 0;
    h = nav_interne("chercher?q=a+b&ou=esa", u, sizeof u); ok(!h, "la page de recherche mène au moteur choisi"); free(h);
    egal(u, "https://www.esa.int/api/search?category=multimedia&contentType=image&pageSize=40&q=a+b", "ESA");
    h = nav_interne("recherche", u, sizeof u); ok(h && strstr(h, "value=\"esa\" selected"), "le choix reste d'une recherche à l'autre"); free(h);
}

int main(void)
{
    formulaires();
    moteurs();
    planche("https://www.flickr.com/search/?text=apollo+11",
        "x\"_flickrModelRegistry\":\"photo-lite-models\",\"pathAlias\":null,\"ownerNsid\":\"8313@N05\",\"title\":\"Apollo \\\"11\\\" & <b>\",\"license\":5,\"sizes\":{\"data\":{"
        "\"s\":{\"data\":{\"displayUrl\":\"\\/\\/live.test\\/65\\/5156_fe_m.jpg\",\"width\":180,\"height\":240}},"
        "\"l\":{\"data\":{\"displayUrl\":\"\\/\\/live.test\\/65\\/5156_fe_b.jpg\",\"width\":768,\"height\":1024}}}},\"id\":\"5156\"", "Flickr",
        L("<a href=\"https://www.flickr.com/photos/8313@N05/5156/\">", "src=\"https://live.test/65/5156_fe_m.jpg\"", "data-g=\"https://live.test/65/5156_fe_b.jpg\"", "768 x 1024<br>CC BY-SA", "&quot;11&quot; &amp; ", "Images (Flickr)"));
    planche("https://images-api.nasa.gov/search?media_type=image&q=crew",
        "{\"collection\":{\"items\":[{\"href\":\"https://a.nasa.gov/image/K1/collection.json\",\"data\":[{\"title\":\"Crew-12\"}],\"links\":["
        "{\"href\":\"https://a.nasa.gov/image/K1/K1~thumb.jpg\",\"width\":640},{\"href\":\"https://a.nasa.gov/image/K1/K1~large.jpg\",\"width\":1920,\"height\":1280,\"size\":9},"
        "{\"href\":\"https://a.nasa.gov/image/K1/K1~orig.jpg\",\"width\":6000,\"height\":4000,\"size\":9000}]},"
        "{\"href\":\"https://a.nasa.gov/image/K2/collection.json\",\"data\":[{\"title\":\"Lourde\"}],\"links\":["
        "{\"href\":\"https://a.nasa.gov/image/K2/K2~thumb.jpg\"},{\"href\":\"https://a.nasa.gov/image/K2/K2~large.jpg\",\"width\":1920,\"height\":1000},"
        "{\"href\":\"https://a.nasa.gov/image/K2/K2~orig.tif\",\"width\":9000,\"height\":4000}]}]}}", "NASA",
        L("<a href=\"https://a.nasa.gov/image/K1/K1~large.jpg\">", "data-g=\"https://a.nasa.gov/image/K1/K1~orig.jpg\"", "6000 x 4000", "Crew-12",
          "data-g=\"https://a.nasa.gov/image/K2/K2~large.jpg\"", "1920 x 1000"));
    planche("https://www.esa.int/api/search?contentType=image&q=hera",
        "{\"hits\":{\"images\":{\"results\":[{\"contentType\":\"image\",\"title\":\"H\\u00e9ra\",\"thumbnail\":{\"single\":{\"url\":\"https:\\/\\/m.esa.int\\/t.webp\",\"width\":462,\"height\":660}},"
        "\"cta\":[{\"url\":\"https:\\/\\/m.esa.int\\/Hera.jpg?dl\"},{\"label\":\"Open\",\"url\":\"\\/media\\/hera\"}]}]}}}", "ESA",
        L("<a href=\"https://www.esa.int/media/hera\">", "data-g=\"https://m.esa.int/Hera.jpg\"", "src=\"https://m.esa.int/t.webp\"", "H\303\251ra", "width=84 height=120"));
    planche("https://commons.wikimedia.org/w/api.php?gsrsearch=a+b&gsroffset=40",
        "{\"continue\":{\"gsroffset\":80},\"query\":{\"pages\":["
        "{\"index\":42,\"imageinfo\":[{\"width\":20,\"height\":10,\"thumburl\":\"https://u/2t\",\"url\":\"https://u/2\",\"descriptionurl\":\"https://c.test/2\"}]},"
        "{\"index\":41,\"imageinfo\":[{\"width\":20,\"height\":10,\"thumburl\":\"https://u/1t\",\"url\":\"https://u/1\",\"descriptionurl\":\"https://c.test/1\",\"extmetadata\":{\"LicenseShortName\":{\"value\":\"CC0\"}}}]}]}}", "Commons, page suivante",
        L("data-g=\"https://u/1\"", "data-g=\"https://u/2\"", "20 x 10<br>CC0<br>", "20 x 10<br><a", "gsrsearch=a+b&amp;gsroffset=80\""));
    planche("http://frogfind.com/?q=se", "<hr><a href='/read.php?a=https%3A%2F%2Fa.test%2Fx%3Fy%3D1%26z'><b>Titre</b></a> suite <a href=\"about.php\">?</a>", "FrogFind",
        L("<a href='https://a.test/x?y=1&amp;z'><b>Titre</b></a> <small><a href=\"/read.php?a=https%3A%2F%2Fa.test%2Fx%3Fy%3D1%26z\">", " suite <a href=\"about.php\">"));
    printf("recherche_test : %d vérifications, %d échec(s)\n", faits, echecs);
    return echecs != 0;
}
