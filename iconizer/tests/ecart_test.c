/* ecart_test.c - marge du contrôle « la copie montre la même image ».
 * Pour chaque image : JPEG qualité 99 par l'encodeur juste, puis par un
 * encodeur faussé comme celui de SheepShaver (4 pixels sur 16 à zéro dans
 * les 3 couches), et faussé à peine (4 pixels sur 64, une couche) ;
 * chaque JPEG est décodé, réduit en 32 x 32 et comparé à l'original. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
#include "cv_jpeg.h"
#include "cv_icone.h"

static int panne = 0;                     /* 0 juste, 1 SheepShaver, 2 à peine */
int cv_av_debut(void) { return 1; }
void cv_av_fin(void) {}
void cv_jpeg_bloc_av(const unsigned char *r, const unsigned char *g, const unsigned char *b,
                     const float *fy, const float *fuv, int *dy, int *du, int *dv)
{
    static unsigned char R[64] __attribute__((aligned(16))), G[64] __attribute__((aligned(16))), B[64] __attribute__((aligned(16)));
    int i;
    memcpy(R, r, 64); memcpy(G, g, 64); memcpy(B, b, 64);
    for (i = 0; i < 64; i++) {
        if (panne == 1 && (i & 15) >= 4 && (i & 15) < 8) R[i] = G[i] = B[i] = 0;
        if (panne == 2 && i >= 4 && i < 8) R[i] = 0;
    }
    cv_jpeg_bloc_c(R, G, B, fy, fuv, dy, du, dv);
}

static unsigned char *sortie; static size_t n_sortie;
static void ecrire(void *c, void *d, int n) { (void)c; sortie = realloc(sortie, n_sortie + n); memcpy(sortie + n_sortie, d, n); n_sortie += n; }

int main(int argc, char **argv)
{
    int a, k, mauvais = 0, pire_juste = 0, pire_point = 0;
    for (a = 1; a + 2 < argc; a += 3) {
        int w = atoi(argv[a + 1]), h = atoi(argv[a + 2]), e[3], mx[3];
        size_t n = (size_t)w * h * 3;
        unsigned char *px = malloc(n), ref[3072], cc[3072];
        FILE *f = fopen(argv[a], "rb");
        if (!f || fread(px, 1, n, f) != n) return 2;
        fclose(f);
        if (cv_icone_reduire(px, w, h, 3, ref)) return 2;
        for (panne = 0; panne < 3; panne++) {
            cv_image d;
            cv_altivec = panne > 0;
            n_sortie = 0;
            if (!cv_jpeg_ecrire(ecrire, NULL, w, h, 3, px, 99) || cv_decode(sortie, n_sortie, CV_JPEG, &d)) return 2;
            cv_icone_reduire(d.px, d.w, d.h, d.comp, cc);
            e[panne] = cv_icone_ecart(ref, cc, &mx[panne]);
            cv_free(&d);
        }
        printf("%-18s juste %5.2f (max %3d)  SheepShaver %6.2f (max %3d)  à peine %5.2f (max %3d)\n",
               strrchr(argv[a], '/') + 1, e[0] / 100.0, mx[0], e[1] / 100.0, mx[1], e[2] / 100.0, mx[2]);
        if (e[0] > SEUIL || mx[0] > SEUIL_POINT) { mauvais++; puts("  ^ copie juste refusée à tort"); }
        for (k = 1; k < 3; k++)
            if ((e[k] || mx[k]) && e[k] <= SEUIL && mx[k] <= SEUIL_POINT) { mauvais++; puts("  ^ copie fausse acceptée"); }
        if (e[0] > pire_juste) pire_juste = e[0];
        if (mx[0] > pire_point) pire_point = mx[0];
        free(px);
    }
    printf("copies justes : écart moyen au plus %.2f (seuil %.2f), point au plus %d (seuil %d)\n",
           pire_juste / 100.0, SEUIL / 100.0, pire_point, SEUIL_POINT);
    puts(mauvais ? "ÉCHEC" : "Toutes les copies justes acceptées, toutes les copies fausses (visibles) refusées");
    return mauvais;
}
