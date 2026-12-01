/* fuzz_web.c - web_doc.c face à des pages coupées, abîmées ou extrêmes (voir web.sh) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_doc.h"
static char *lire(const char *f, size_t *n){FILE*e=fopen(f,"rb");long l;char*b;fseek(e,0,SEEK_END);l=ftell(e);fseek(e,0,SEEK_SET);b=malloc(l+1);*n=fread(b,1,l,e);b[*n]=0;fclose(e);return b;}
static long total, runs;
static void un(int k, const char *s, size_t n){
  WebDoc d, v; int m; long a, b;
  char *c = malloc(n + 1); memcpy(c, s, n); c[n] = 0;       /* copie exacte : ASan voit les débordements */
  web_init(&d);
  switch (k) {
  case 0: web_wiki_article(&d, c, n, &m, "en"); break;
  case 1: web_html(&d, c, n, "https://spaceflightnow.com/a/b/", WEB_PAGE); break;
  case 2: web_rss_liste(&d, c, n, "SFN"); web_rss_article(&d, c, n, 0); web_rss_article(&d, c, n, 1); break;
  case 3: web_rll(&d, c, n); break;
  case 4: web_wiki_resultats(&d, c, n, "x", NULL, NULL); web_wiki_resultats(&d, c, n, "x", "en.wikipedia.org", "EN"); break;
  case 5: web_html(&d, c, n, "https://e.fr/", WEB_FRAGMENT | WEB_WIKI); break;
  }
  for (a = 0; a < d.n; a = b) { b = web_fin_page(&d, a); if (b <= a) { printf("fin_page bloquée\n"); abort(); } web_tranche(&d, a, b, &v); web_liberer(&v); }
  for (a = 0; a < d.n; a += 7) web_lien(&d, a);
  total += d.n + d.nl + d.ni; runs++;
  web_liberer(&d); free(c);
}
int main(int argc, char **argv){
  const char *f[6] = {"wiki_parse.json","article.html","feed.xml","rll.json","wiki_search.json","article.html"};
  int k, i; size_t n, j; char ch[300];
  srand(1);
  for (k = 0; k < 6; k++) {
    char *s; snprintf(ch, sizeof ch, "%s/%s", argv[1], f[k]); s = lire(ch, &n);
    for (j = 0; j <= n; j++) un(k, s, j);                      /* toutes les coupures */
    for (i = 0; i < 3000; i++) {                               /* octets changés au hasard */
      char *t = malloc(n + 1); int q; memcpy(t, s, n + 1);
      for (q = 0; q < 1 + rand() % 8; q++) t[rand() % n] = "<>&;\"'/= \x00\xC3\xE2" "#x9ab"[rand() % 17];
      un(k, t, n); free(t);
    }
    free(s);
  }
  {   /* cas extrêmes : 5000 balises imbriquées, attribut énorme, commentaire et script sans fin */
    static char g[400000]; size_t o = 0; int q;
    for (q = 0; q < 5000; q++) o += sprintf(g + o, "<div><ul><li><a href=\"/x%d\">", q);
    un(1, g, o); un(5, g, o);
    o = 0; o += sprintf(g, "<p><img src=\""); memset(g + o, 'a', 200000); o += 200000; o += sprintf(g + o, "\">fin");
    un(1, g, o);
    un(1, "<p>a<!-- jamais fermé", 21); un(1, "<script>var a='<p>'", 19); un(1, "<", 1); un(1, "&", 1); un(1, "&#", 2);
    un(1, "&#x110000;&#0;&#xD800;&#99999999999;", 36);
    for (q = 0; q < 60000; q++) g[q] = (q % 3) ? 'x' : ' ';
    un(1, g, 60000);                                   /* long texte sans fin de ligne */
    for (q = 0; q < 200000; q++) g[q] = (char)(rand() & 255);
    un(1, g, 200000); un(0, g, 200000); un(2, g, 200000); un(3, g, 200000);
  }
  printf("fuzz : aucun plantage (%ld essais, %ld octets produits)\n", runs, total);
  return 0;
}
