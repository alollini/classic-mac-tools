/* coupe_test.c - JPEG coupés (Iconizer d6, Plume 1.0d21) : cv_decode_tronque
 * sur chaque fichier coupé à plusieurs longueurs (tampons à la taille
 * exacte, sous ASan), et coupé puis refermé par une marque de fin (FF D9)
 * en décodage ordinaire. Sortie : « fichier longueur[:fin] manque largeur
 * hauteur », et les pixels décodés dans fichier.longueur[:fin].rvb (voir
 * coupe.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
extern int stbi_jpeg_eof_ligne;   /* stb_image (ajout local) */
int main(int argc, char **argv)
{
    int k;
    for (k = 1; k < argc; k++) {
        FILE *f = fopen(argv[k], "rb");
        long n, c, pas;
        unsigned char *b;
        if (!f) return 2;
        fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
        b = malloc((size_t)n);
        if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) return 2;
        fclose(f);
        pas = n / 23 + 1;
        for (c = n; c > 600; c = (c == n ? n - 2 : c - pas)) {     /* entier, sans FFD9, puis de plus en plus court */
            unsigned char *t = malloc((size_t)c);
            cv_image img;
            long manque;
            int r;
            memcpy(t, b, (size_t)c);
            r = cv_decode_tronque(t, (size_t)c, CV_JPEG, &img, &manque);
            if (r) printf("%s %ld ERREUR 0 0\n", argv[k], c);
            else {
                char nom[700];
                printf("%s %ld %ld %d %d\n", argv[k], c, manque, img.w, img.h);
                snprintf(nom, sizeof nom, "%s.%ld.rvb", argv[k], c);
                f = fopen(nom, "wb");
                fwrite(img.px, 1, (size_t)img.w * img.h * 3, f);
                fclose(f);
                cv_free(&img);
            }
            if (c < n - 2) {        /* marque de fin ajoutée après la coupure (Plume 1.0d21) : coupure vue quand même, sans mode tolérant */
                unsigned char *t2 = malloc((size_t)c + 2);
                memcpy(t2, b, (size_t)c);
                t2[c] = 0xFF; t2[c + 1] = 0xD9;
                r = cv_decode_tronque(t2, (size_t)c + 2, CV_JPEG, &img, &manque);
                if (r) printf("%s %ld:fin ERREUR 0 0\n", argv[k], c);
                else {
                    char nom[700];
                    printf("%s %ld:fin %ld %d %d\n", argv[k], c, manque, img.w, img.h);
                    snprintf(nom, sizeof nom, "%s.%ld:fin.rvb", argv[k], c);
                    f = fopen(nom, "wb");
                    fwrite(img.px, 1, (size_t)img.w * img.h * 3, f);
                    fclose(f);
                    cv_free(&img);
                }
                free(t2);
            }
            free(t);
        }
        free(b);
    }
    {   /* décodage ordinaire inchangé : un JPEG coupé reste refusé hors de cv_decode_tronque */
        unsigned char z[4] = { 0xFF, 0xD8, 0xFF, 0xD9 };
        cv_image img;
        if (!cv_decode(z, 4, CV_JPEG, &img)) { printf("ÉCHEC : JPEG vide accepté\n"); cv_free(&img); }
    }
    return 0;
}
