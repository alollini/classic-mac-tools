/* porte.c - le vrai module hote_web, au bout du pont de tests/porte_pont.c.
 *   gcc -I../commun/hote_web tests/hote/porte.c ../commun/hote_web/hw_commun.c ../commun/hote_web/hw_curl.c -ldl -lpthread
 *   porte <dossier pont> */
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "hote_web.h"
#define BASE 0x00400000u
static unsigned char ram[24 << 20];
static unsigned char *adresse(void *x, uint32_t a, uint32_t *n, int e)
{
    (void)x; (void)e;
    if (a < BASE || a - BASE >= sizeof ram) return NULL;
    if (*n > sizeof ram - (a - BASE)) *n = (uint32_t)(sizeof ram - (a - BASE));
    return ram + (a - BASE);
}
int main(int c, char **v)
{
    static HwMac m; long no = 1; long appels[8] = { 0 };
    if (c < 2) return 2;
    m.adresse = adresse; hw_brancher(&m); setvbuf(stdout, NULL, _IOLBF, 0);
    for (;; no++) {
        char p[300], t[300]; FILE *f; uint32_t q[8], r[2] = { 0, 0 }; int k; int32_t e; size_t n;
        snprintf(p, sizeof p, "%s/p%ld.q", v[1], no);
        while (!(f = fopen(p, "rb"))) usleep(200);
        if (fread(q, 4, 8, f) != 8) { printf("demande %ld illisible\n", no); return 1; }
        for (k = 0; k < 8; k++) q[k] = ntohl(q[k]);
        n = fread(ram, 1, sizeof ram, f); fclose(f); unlink(p);
        if (q[0] < 8) appels[q[0]]++;
        if (q[0] == HW_OUVRE) {
            if (n != q[5] + q[6] + q[7]) printf("taille fausse\n");
            e = hw_appel(HW_OUVRE, BASE, q[6] ? BASE + q[5] : 0, q[7] ? BASE + q[5] + q[6] : 0, q[7]);
            printf("%d : %.120s\n", (int)e, (char *)ram);
        } else if (q[0] == HW_ETAT) { e = hw_appel(HW_ETAT, q[1], q[2] ? BASE : 0, 0, 0); if (q[2]) r[1] = 16; }
        else if (q[0] == HW_LIT || q[0] == HW_ENTETES || q[0] == HW_MESSAGE) { e = hw_appel(q[0], q[1], q[2] ? BASE : 0, q[3], 0); if (q[2] && e >= 0) r[1] = (uint32_t)e + (q[0] == HW_MESSAGE); }
        else { e = hw_appel(q[0], q[1], q[2], q[3], q[4]); if (q[0] == HW_FERME) printf("fermée %u ; appels : ouvre %ld, etat %ld, lit %ld\n", q[1], appels[1], appels[2], appels[4]); }
        r[0] = htonl((uint32_t)e); k = (int)r[1]; r[1] = htonl(r[1]);
        snprintf(t, sizeof t, "%s/p%ld.x", v[1], no); f = fopen(t, "wb"); fwrite(r, 4, 2, f); if (k) fwrite(ram, 1, (size_t)k, f); fclose(f);
        snprintf(p, sizeof p, "%s/p%ld.r", v[1], no); rename(t, p);
    }
}
