/* une image de l'animation de Gaia, dessinée par le processeur : son empreinte doit être la même partout */
#include "monde.h"
#include "maths.h"
#include "plateforme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned crc(const unsigned *p, long n) { unsigned c = ~0u; long i; int k; for (i = 0; i < n; i++) { unsigned v = p[i]; for (k = 0; k < 32; k++) { unsigned b = (v >> (31 - k)) & 1; c = (c << 1) ^ (((c >> 31) ^ b) & 1 ? 0x04c11db7u : 0); } } return ~c; }
int main(int ac, char **av) {
    static u8 m[400000]; FILE *f = fopen(av[1], "rb"); long n = f ? (long)fread(m, 1, sizeof m, f) : 0; int k, petit = ac > 2 ? atoi(av[2]) : 1;
    Ciel c; MondeBilan b; Rendu r; Params p; Camera cam; Temps t; double t0;
    if (monde_creer(&c, m, n, petit, 0, &b)) return puts("monde : erreur"), 1;
    memset(&p, 0, sizeof p); p.W = 640; p.H = 480; p.champ = 60.f; p.magLimite = 9.f; p.budget = 30000; p.K = (int)c.K; p.ciel = 1; p.lueurs = 0; p.anim = 1;
    if (rendu_creer(&r, &p) || anim_creer(&r, 0, 0)) return puts("rendu : erreur"), 1;
    for (k = 0; k < 3; k++) {
        float pos[3] = { 30.f * k, 12.f - 9.f * k, 4.f * k }, vers[3] = { 400.f, -120.f + 200.f * k, 30.f };
        camera_viser(&cam, pos, vers);
        t0 = pf_secondes();
        anim_ciel(&r, &c, &cam, p.champ, 1, 0, p.H); anim_echanger(&r); anim_image(&r, &c, &cam, &t);
        printf("image %d : empreinte %08x, %ld etoiles dessinees, %.2f s\n", k, crc(r.image, (long)p.W * p.H), t.dessinees, pf_secondes() - t0);
    }
    if (ac > 3) { FILE *g = fopen(av[3], "wb"); long i; for (i = 0; i < (long)p.W * p.H; i++) { unsigned v = r.image[i]; unsigned char q[3] = { v >> 16, v >> 8, v }; fwrite(q, 1, 3, g); } fclose(g); }
    return 0;
}
