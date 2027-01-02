/* mise_test.c - essai du moteur sous Linux : page -> réduction -> styles -> mise en page.
 * Usage : mise_test page.html largeur hauteur polices.bin sortie.txt [feuille.css ...]
 * La sortie (un segment par ligne) est dessinée par rendu.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "nav_html.h"
#include "nav_doc.h"
#include "nav_mise.h"
#include "cv_core.h"
void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void *cv_mem_realloc(void *p, size_t n) { return realloc(p, n ? n : 1); }
void cv_mem_free(void *p) { free(p); }

static char *lire(const char *nom, size_t *n)
{
    FILE *f = fopen(nom, "rb"); char *b; long l;
    if (!f) { perror(nom); exit(2); }
    fseek(f, 0, SEEK_END); l = ftell(f); rewind(f);
    b = malloc((size_t)l + 1); *n = fread(b, 1, (size_t)l, f); b[*n] = 0; fclose(f);
    return b;
}
static const char *teintes(const NavDoc *d, const NavSeg *s)      /* « encre,fond », - : rien de dit */
{
    static char t[24];
    if (s->coul) sprintf(t, "%06lx,", d->coul[s->coul]); else strcpy(t, "-,");
    if (s->fond) sprintf(t + strlen(t), "%06lx", d->coul[s->fond]); else strcat(t, "-");
    return t;
}
static double ms(clock_t t) { return (clock() - t) * 1000.0 / CLOCKS_PER_SEC; }

int main(int c, char **v)
{
    size_t n, pn; char *h, *pb; int k;
    static NavPolices pol; NavReduit r; NavCss *css = nav_css_creer(); NavDoc d; NavMise m;
    clock_t t; double a, b, e, g; long i; FILE *o;
    if (c < 6) return 2;
    h = lire(v[1], &n); pb = lire(v[4], &pn);
    if (pn != sizeof pol) { fprintf(stderr, "polices : %zu octets, attendu %zu\n", pn, sizeof pol); return 2; }
    memcpy(&pol, pb, sizeof pol); free(pb);
    t = clock(); if (nav_reduire(&r, h, n, NULL)) return 3; a = ms(t);
    free(h);
    t = clock(); if (r.css) nav_css_lire(css, r.css, r.css_n, NULL, NULL);
    for (k = 6; k < c; k++) { size_t q; char *s = lire(v[k], &q); nav_css_lire(css, s, q, NULL, NULL); free(s); }
    b = ms(t);
    t = clock(); if (nav_doc_lire(&d, r.t, r.n, css)) return 3; e = ms(t);
    memset(&m, 0, sizeof m);
    t = clock(); if (nav_mise(&m, &d, &pol, atoi(v[2]), atoi(v[3]))) return 3; g = ms(t);
    fprintf(stderr, "%-22.22s %7zu -> %6zu o ; %5d regles ; %6ld lettres, %5ld instr., %4ld liens, %3ld images, %3ld champs ; %5ld segments, %6ld px ; ms : reduire %.1f styles %.1f lire %.1f mise %.2f\n",
            strrchr(v[1], '/') ? strrchr(v[1], '/') + 1 : v[1], n, r.n, nav_css_nombre(css), d.n, d.nop, d.nl, d.ni, d.nc, m.ns, m.haut, a, b, e, g);
    o = fopen(v[5], "wb");
    fprintf(o, "%d %ld %06lx\n", m.larg, m.haut, d.fond ? d.coul[d.fond] : 0xffffffUL);
    for (i = 0; i < m.ns; i++) {
        NavSeg *s = &m.s[i]; long q;
        fprintf(o, "%d %d %ld %d %d %d %d %d %d %d %d %s ", s->genre, s->x, s->y, s->l, s->h, s->base, s->police, s->style, s->lien, s->extra, s->reste, teintes(&d, s));
        if (s->genre == SG_TEXTE) for (q = 0; q < s->n; q++) fprintf(o, "%02x", d.t[s->a + q]);
        else if (s->genre == SG_IMAGE) fprintf(o, "%s", d.img[s->a].src ? d.pool + d.img[s->a].src : "-");
        else if (s->genre == SG_CHAMP) { NavChamp *q2 = &d.ch[s->a]; fprintf(o, "%d|%s", q2->genre, q2->genre == CH_LISTE ? d.pool + q2->options : q2->indice > 0 ? d.pool + q2->indice : ""); }
        else fprintf(o, "%ld", s->a);
        fprintf(o, "\n");
    }
    fclose(o);
    if (getenv("REDUIT")) { o = fopen(getenv("REDUIT"), "wb"); fwrite(r.t, 1, r.n, o); fclose(o); }
    nav_mise_liberer(&m); nav_doc_liberer(&d); nav_css_liberer(css); nav_reduit_liberer(&r);
    return 0;
}
