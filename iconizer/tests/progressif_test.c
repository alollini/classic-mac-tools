/* progressif_test.c - cv_decode sur des JPEG progressifs : chaque fichier
 * donné est décodé en RVB et écrit à côté (.rvb), pour comparaison avec
 * libjpeg (voir progressif.sh). Sortie : « nom OK » ou « nom ÉCHEC ». */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
int main(int argc, char **argv)
{
    int k;
    for (k = 1; k < argc; k++) {
        FILE *f = fopen(argv[k], "rb");
        long n;
        unsigned char *b;
        cv_image img;
        char sortie[600];
        if (!f) return 2;
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        b = malloc((size_t)n);
        if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) return 2;
        fclose(f);
        if (cv_decode(b, (size_t)n, CV_JPEG, &img)) { printf("%s ÉCHEC\n", argv[k]); free(b); continue; }
        snprintf(sortie, sizeof sortie, "%s.rvb", argv[k]);
        f = fopen(sortie, "wb");
        fwrite(img.px, 1, (size_t)img.w * img.h * 3, f);
        fclose(f);
        printf("%s OK\n", argv[k]);
        cv_free(&img);
        free(b);
    }
    return 0;
}
