/* huitieme_test.c - JPEG décodé au 1/8 (Iconizer d7) : pour chaque fichier,
 * l'image entière et l'image au 1/8 (fichier.plein.rvb, fichier.huit.rvb),
 * l'icône faite par cv_decode_icone et celle faite d'après le décodage entier
 * (fichier.icone8, fichier.icone1), et les durées. Sortie : « fichier w h w8
 * h8 ms_entier ms_huitieme ms_icone_entier ms_icone_huitieme » (voir
 * huitieme.sh). « -c fichier n » : le fichier coupé à n octets, cv_decode_icone
 * seul (« fichier n manque w8 h8 »). « -m 1|8 fichier » : un seul décodage
 * (pour mesurer la mémoire du processus). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cv_core.h"
#include "cv_icone.h"
extern int stbi_jpeg_huitieme;   /* stb_image (ajout local) */

static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void ecrire(const char *f, const char *suf, const void *p, size_t n)
{
    char nom[600]; FILE *o;
    snprintf(nom, sizeof nom, "%s.%s", f, suf);
    o = fopen(nom, "wb"); fwrite(p, 1, n, o); fclose(o);
}
static unsigned char *lire(const char *f, long *n)
{
    FILE *e = fopen(f, "rb"); unsigned char *b;
    if (!e) exit(2);
    fseek(e, 0, SEEK_END); *n = ftell(e); fseek(e, 0, SEEK_SET);
    b = malloc((size_t)*n);
    if (fread(b, 1, (size_t)*n, e) != (size_t)*n) exit(2);
    fclose(e);
    return b;
}

int main(int argc, char **argv)
{
    int k;
    if (argc == 4 && !strcmp(argv[1], "-c")) {          /* coupé : manque au 1/8 */
        long n, c = atol(argv[3]), manque;
        unsigned char *b = lire(argv[2], &n), *t = malloc((size_t)c);
        cv_image img;
        memcpy(t, b, (size_t)c);
        if (cv_decode_icone(t, (size_t)c, CV_JPEG, &img, &manque)) { printf("%s %ld ERREUR 0 0\n", argv[2], c); return 0; }
        printf("%s %ld %ld %d %d\n", argv[2], c, manque, img.w, img.h);
        { char suf[40]; snprintf(suf, sizeof suf, "%ld.huit.rvb", c); ecrire(argv[2], suf, img.px, (size_t)img.w * img.h * 3); }
        cv_free(&img); free(t); free(b);
        return 0;
    }
    if (argc == 4 && !strcmp(argv[1], "-m")) {          /* mémoire : un seul décodage, entier (1) ou au 1/8 (8) */
        long n;
        unsigned char *b = lire(argv[3], &n);
        cv_image img;
        stbi_jpeg_huitieme = atoi(argv[2]) == 8;
        if (cv_decode(b, (size_t)n, CV_JPEG, &img)) return 5;
        printf("%d %d\n", img.w, img.h);
        cv_free(&img); free(b);
        return 0;
    }
    for (k = 1; k < argc; k++) {
        long n, manque;
        unsigned char *b = lire(argv[k], &n), ic1[32 * 32 * 3], ic8[32 * 32 * 3];
        cv_image plein, huit, ic;
        double t0, t1, t2, t3, t4;
        t0 = ms();
        if (cv_decode(b, (size_t)n, CV_JPEG, &plein)) { printf("%s ERREUR\n", argv[k]); continue; }
        t1 = ms();
        stbi_jpeg_huitieme = 1;
        if (cv_decode(b, (size_t)n, CV_JPEG, &huit)) { printf("%s ERREUR8\n", argv[k]); stbi_jpeg_huitieme = 0; continue; }
        stbi_jpeg_huitieme = 0;
        t2 = ms();
        if (cv_icone_reduire(plein.px, plein.w, plein.h, plein.comp, ic1)) return 3;
        t3 = ms();
        if (cv_decode_icone(b, (size_t)n, CV_JPEG, &ic, &manque) || manque != -1 || cv_icone_reduire_forme(ic.px, ic.w, ic.h, ic.comp, plein.w, plein.h, ic8)) return 4;
        t4 = ms();
        printf("%s %d %d %d %d %.1f %.1f %.1f %.1f %d %d\n", argv[k], plein.w, plein.h, huit.w, huit.h,
               t1 - t0, t2 - t1, (t1 - t0) + (t3 - t2), t4 - t3, ic.w, ic.h);
        ecrire(argv[k], "plein.rvb", plein.px, (size_t)plein.w * plein.h * 3);
        ecrire(argv[k], "huit.rvb", huit.px, (size_t)huit.w * huit.h * 3);
        ecrire(argv[k], "icone1", ic1, sizeof ic1);
        ecrire(argv[k], "icone8", ic8, sizeof ic8);
        cv_free(&plein); cv_free(&huit); cv_free(&ic); free(b);
    }
    return 0;
}
