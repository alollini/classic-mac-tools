/* noms_test.c - titres et noms montrés (nav_lisible, nav_nom_fichier).
 * Depuis la racine du dépôt :
 *   gcc -fsanitize=address,undefined -Icommun/web -Icommun plumeweb/tests/noms_test.c commun/web/nav_url.c \
 *       commun/web/nav_html.c commun/web/nav_doc.c commun/web/nav_css.c -o /tmp/noms && /tmp/noms */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nav_url.h"
void *cv_mem_malloc(size_t n) { return malloc(n); }
void *cv_mem_realloc(void *p, size_t n) { return realloc(p, n); }
void cv_mem_free(void *p) { free(p); }

static int echecs;
static void lisible(const char *s, const char *voulu)
{
    char o[256];
    nav_lisible(s, o, sizeof o);
    if (strcmp(o, voulu)) { echecs++; printf("ÉCHEC lisible : « %s »\n   obtenu « %s »\n   voulu  « %s »\n", s, o, voulu); }
}
static void fichier(const char *s, const char *voulu)
{
    char o[256];
    nav_nom_fichier(s, o, sizeof o);
    if (strcmp(o, voulu)) { echecs++; printf("ÉCHEC fichier : « %s »\n   obtenu « %s »\n   voulu  « %s »\n", s, o, voulu); }
}

static void image(const char *url, const char *alt, const char *voulu)
{
    char o[256];
    nav_nom_image(url, alt, o, sizeof o);
    if (strcmp(o, voulu)) { echecs++; printf("ÉCHEC image : « %s », « %s »\n   obtenu « %s »\n   voulu  « %s »\n", url, alt, o, voulu); }
}
int main(void)
{
    image("https://live.staticflickr.com/65535/51565498498_fe94f358bd_b.jpg", "Apollo 11 patch", "Apollo 11 patch");
    image("https://images-assets.nasa.gov/image/GRC-2012-C-01689/GRC-2012-C-01689~orig.jpg", "Ariane 5 Payload Fairing Test", "Ariane 5 Payload Fairing Test");
    image("https://media.esa.int/x/Ariane_6_takes_flight.jpg", "autre", "Ariane_6_takes_flight.jpg");
    image("https://a.fr/IMG_4821.JPG", "", "IMG_4821.JPG");
    image("https://a.fr/IMG_4821.JPG", "12", "IMG_4821.JPG");
    image("https://a.fr/i/1.png", "Logo &amp; fus\303\251e", "Logo & fus\303\251e");
    image("https://a.fr/", "Terre", "Terre");

    char o[12];
    int k;
    lisible("ESA - Homepage", "ESA - Homepage");
    lisible("Mars%202020%20Perseverance", "Mars 2020 Perseverance");
    lisible("Jusqu'à -50%de remise", "Jusqu'à -50%de remise");
    lisible("100%", "100%");
    lisible("Rock &amp; Roll", "Rock & Roll");
    lisible("L&#039;espace&nbsp;: \xE2\x80\x8B l&rsquo;ESA", "L'espace : l\xE2\x80\x99""ESA");
    lisible("  deux   blancs\n et\tdu vide ", "deux blancs et du vide");
    lisible("https://www.esa.int/Science_Exploration/Space%20Science/?x=1&y=%20#haut", "esa.int/Science_Exploration/Space Science");
    lisible("https://www.rocketlaunch.live/", "rocketlaunch.live");
    lisible("http://frogfind.com/?q=mars%202020", "frogfind.com");
    lisible("https://fr.wikipedia.org/wiki/Fus%C3%A9e_Ariane", "fr.wikipedia.org/wiki/Fus\xC3\xA9""e_Ariane");
    lisible("https://vieux.fr/%E9t%E9.html", "vieux.fr/\xC3\xA9t\xC3\xA9.html");
    lisible("Caf\xE9 latin", "Caf\xC3\xA9 latin");
    lisible("www.esa.int/Mars%20Express", "www.esa.int/Mars Express");           /* onglet nommé par la b2 */
    lisible("%zz %2", "%zz %2");
    lisible("", "");
    fichier("https://www.esa.int/var/images/Mars%202020%20%C3%A9t%C3%A9.jpg?w=300", "Mars 2020 \xC3\xA9t\xC3\xA9.jpg");
    fichier("https://site.fr", "");
    fichier("https://site.fr/", "");
    fichier("https://site.fr/dossier/", "");
    fichier("Mon%20archive.sit", "Mon archive.sit");
    fichier("https://a.fr/x%2Fy%00z.png", "x/y z.png");                           /* le « / » est ôté plus loin (cv_name31) */
    for (k = 0; k < 12; k++) {                                                    /* jamais de caractère coupé, jamais au-delà de cap */
        memset(o, 'X', sizeof o);
        nav_lisible("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", o, (size_t)k);
        if (k && (strlen(o) >= (size_t)k || strlen(o) % 2)) { echecs++; printf("ÉCHEC coupe à %d\n", k); }
        if (k < 11 && o[k] != 'X') { echecs++; printf("ÉCHEC débordement à %d\n", k); }
    }
    printf(echecs ? "%d ÉCHEC(S)\n" : "noms : tout est bon\n", echecs);
    return echecs != 0;
}
