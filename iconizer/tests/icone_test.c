/* icone_test.c - cv_icone.c hors Mac (voir icone.sh).
 *   icone_test image.rvb w h comp sortie   -> sortie.carre (32x32x3) et sortie.fourche
 *   icone_test -c fichier type              -> « complet » ou « coupé » (type : 3 PNG, 4 JPEG, 5 GIF)
 *   icone_test -p fourche                   -> « oui » si l'icône y est */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_icone.h"
#include "cv_core.h"

void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void  cv_mem_free(void *p) { free(p); }

static unsigned char *lire(const char *chemin, size_t *n)
{
    FILE *f = fopen(chemin, "rb");
    unsigned char *b;
    long l;
    if (!f) { perror(chemin); exit(2); }
    fseek(f, 0, SEEK_END); l = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(l ? (size_t)l : 1);
    *n = fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}

static void ecrire(const char *base, const char *suffixe, const unsigned char *p, size_t n)
{
    char c[512];
    FILE *f;
    snprintf(c, sizeof c, "%s.%s", base, suffixe);
    f = fopen(c, "wb");
    if (!f || fwrite(p, 1, n, f) != n) { perror(c); exit(2); }
    fclose(f);
}

int main(int argc, char **argv)
{
    size_t n;
    unsigned char *b;
    if (argc == 4 && !strcmp(argv[1], "-c")) {
        b = lire(argv[2], &n);
        puts(cv_complet(b, n, atoi(argv[3])) ? "complet" : "coupé");
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "-p")) {
        b = lire(argv[2], &n);
        puts(cv_icone_presente(b, n) ? "oui" : "non");
        return 0;
    }
    if (argc == 6) {
        unsigned char carre[32 * 32 * 3], f[CV_ICONE_MAX];
        int w = atoi(argv[2]), h = atoi(argv[3]), comp = atoi(argv[4]);
        size_t nf;
        b = lire(argv[1], &n);
        if (n != (size_t)w * h * comp) { fprintf(stderr, "taille\n"); return 2; }
        if (cv_icone_reduire(b, w, h, comp, carre)) { fprintf(stderr, "mémoire\n"); return 2; }
        nf = cv_icone_fourche(carre, f);
        if (nf > CV_ICONE_MAX) { fprintf(stderr, "débordement\n"); return 2; }
        ecrire(argv[5], "carre", carre, sizeof carre);
        ecrire(argv[5], "fourche", f, nf);
        return 0;
    }
    fprintf(stderr, "usage : voir l'en-tête\n");
    return 2;
}
