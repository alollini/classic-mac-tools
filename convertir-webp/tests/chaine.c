/* Chaîne du droplet 1.2 hors Mac : décodage, sortie au fil de l'eau (64 Ko),
 * CRC, relecture par morceaux, vérification complète. Usage : chaine entree.webp sortie */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
#include "cv_jpeg.h"
typedef struct { cv_sortie s; FILE *f; unsigned char t[65536]; size_t n; } sortie_fichier;
static int vers_fichier(cv_sortie *s, const unsigned char *p, size_t n) {
    sortie_fichier *o = (sortie_fichier *)s;
    while (n) { size_t k = sizeof o->t - o->n; if (k > n) k = n; memcpy(o->t + o->n, p, k); o->n += k; p += k; n -= k;
        if (o->n == sizeof o->t) { if (fwrite(o->t, 1, o->n, o->f) != o->n) return -1; o->n = 0; } }
    return 0; }
int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); long n; unsigned char *buf, *mem; size_t mn; cv_image img; cv_infos inf;
    static sortie_fichier o; int r, w, h, png; unsigned long crc = CV_CRC_DEPART, total = 0; unsigned char t[65536]; size_t k;
    if (getenv("CV_ALTIVEC")) cv_altivec = 1;          /* blocs JPEG par AltiVec */
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    buf = cv_mem_malloc(n); fread(buf, 1, n, f); fclose(f);
    if (cv_webp_infos(buf, n, &inf)) { printf("illisible\n"); cv_mem_free(buf); return 0; }
    r = cv_decode(buf, n, CV_WEBP, &img);
    if (r) { printf(r == CV_MEMOIRE ? "memoire\n" : "illisible\n"); cv_mem_free(buf); return 0; }
    cv_mem_free(buf);
    png = img.alpha; w = img.w; h = img.h;
    o.s.ecrire = vers_fichier; o.f = fopen(argv[2], "wb");
    r = cv_encode_vers(&img, png, &o.s);
    if (!r && o.n && fwrite(o.t, 1, o.n, o.f) != o.n) r = -1;
    fclose(o.f);
    if (r) { printf("encodage %d\n", r); return 0; }
    /* chemin mémoire (enveloppe Unix) : doit donner les mêmes octets */
    if (cv_encode(&img, png, &mem, &mn) || mn != o.s.total) { printf("ENCODE MEMOIRE DIFFERENT\n"); return 1; }
    cv_free(&img);
    f = fopen(argv[2], "rb");
    while ((k = fread(t, 1, sizeof t, f)) > 0) { crc = cv_crc32(crc, t, k); total += k; }
    if (crc != o.s.crc || total != o.s.total || cv_crc32(CV_CRC_DEPART, mem, mn) != crc) { printf("CRC FAUX\n"); return 1; }
    fseek(f, 0, SEEK_SET); fread(mem, 1, mn, f); fclose(f);
    printf("%dx%d alpha %d %s, verif %d\n", w, h, png, png ? "png" : "jpg", cv_verify(mem, mn, w, h));
    printf("  besoins : decodage %lu Ko, encodage %lu Ko, verification %lu Ko\n",
           cv_besoin_decodage(&inf, n), cv_besoin_encodage(w, h, png), cv_besoin_verification(w, h, png, mn));
    cv_mem_free(mem); return 0; }
