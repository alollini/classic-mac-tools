/* apercu_test.c - aperçus d'EPS (Iconizer d9) : « pict|tiff|eps fichier
 * sortie » décode et écrit « w h » puis les pixels RVB dans sortie ; « -f
 * fichier pict|tiff » : fichier abîmé de mille façons (coupé, octets
 * changés), aucun plantage (ASan) ni image incohérente. Voir apercu.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_apercu.h"

static unsigned char *lire(const char *f, long *n)
{
    FILE *e = fopen(f, "rb");
    unsigned char *b;
    if (!e) exit(2);
    fseek(e, 0, SEEK_END); *n = ftell(e); fseek(e, 0, SEEK_SET);
    b = malloc((size_t)*n + 1);
    if (fread(b, 1, (size_t)*n, e) != (size_t)*n) exit(2);
    fclose(e);
    return b;
}

static int decoder(const char *mode, const unsigned char *b, size_t n, cv_image *img)
{
    unsigned long off, lg;
    if (!strcmp(mode, "pict")) return cv_pict_decode(b, n, img);
    if (!strcmp(mode, "tiff")) return cv_tiff_decode(b, n, img);
    if (!cv_eps_tiff(b, n, &off, &lg) || off > n || lg > n - off) return -9;
    return cv_tiff_decode(b + off, (size_t)lg, img);
}

int main(int argc, char **argv)
{
    long n;
    unsigned char *b;
    cv_image img;
    int r;
    if (argc == 4 && !strcmp(argv[1], "-f")) {         /* abîmé */
        unsigned long graine = 7, k;
        int ok = 0, refus = 0;
        b = lire(argv[2], &n);
        for (k = 0; k < 1500; k++) {
            unsigned char *c = malloc((size_t)n + 1);
            size_t m = (size_t)n, j;
            memcpy(c, b, (size_t)n);
            graine = graine * 1103515245UL + 12345UL;
            if (k % 3 == 0) m = (size_t)((graine >> 8) % (unsigned long)n);          /* coupé */
            else for (j = 0; j < 1 + k % 7; j++) {                                    /* octets changés */
                graine = graine * 1103515245UL + 12345UL;
                c[(graine >> 8) % (unsigned long)n] = (unsigned char)(graine >> 3);
            }
            r = decoder(argv[3], c, m, &img);
            if (!r) {
                if (img.w < 1 || img.h < 1 || img.w > CV_APERCU_MAX || img.h > CV_APERCU_MAX || img.comp != 3 || !img.px) { printf("ÉCHEC : image incohérente\n"); return 1; }
                ok++; cv_free(&img);
            } else refus++;
            free(c);
        }
        printf("%s abîmé 1500 fois : %d lus, %d refusés, aucun plantage\n", argv[2], ok, refus);
        free(b);
        return 0;
    }
    if (argc != 4) return 2;
    b = lire(argv[2], &n);
    r = decoder(argv[1], b, (size_t)n, &img);
    if (r) { printf("%s REFUS %d\n", argv[2], r); return 0; }
    {
        FILE *o = fopen(argv[3], "wb");
        fprintf(o, "%d %d\n", img.w, img.h);
        fwrite(img.px, 1, (size_t)img.w * img.h * 3, o);
        fclose(o);
    }
    printf("%s %d %d\n", argv[2], img.w, img.h);
    cv_free(&img); free(b);
    return 0;
}
