/* cv_mem_mac.c - mémoire du droplet sous Mac OS 9 / Classic.
 *
 * Les gros blocs (64 Ko et plus : fichier lu, image décodée, tampons de
 * libwebp et de stb) sont pris dans la mémoire libre du Mac, hors de la
 * partition (« mémoire temporaire », TempNewHandle), et rendus après chaque
 * image. La partition reste donc petite et la taille des images n'est plus
 * bornée par elle, mais par la mémoire libre.
 * Si la mémoire temporaire manque, on se rabat sur la partition en y
 * laissant une réserve, pour que le résumé final puisse s'afficher.
 */
#include <MacMemory.h>
#include <stdlib.h>
#include <string.h>
#include "cv_core.h"
#include "cv_mem_mac.h"

#define SEUIL    (64L * 1024)      /* en dessous : malloc ordinaire (NewPtr) */
#ifndef MAX_GROS
#define MAX_GROS 64                /* gros blocs vivants en même temps (PlumeWeb : davantage) */
#endif
#define RESERVE  (512L * 1024)     /* gardés libres dans la partition */
#define TAILLE_MAX 0x7FFFFFF0UL

static Handle gros_h[MAX_GROS];
static void  *gros_p[MAX_GROS];

static int indice(const void *p)
{
    int i;
    for (i = 0; i < MAX_GROS; i++)
        if (gros_h[i] && gros_p[i] == p) return i;
    return -1;
}

void *cv_mem_malloc(size_t n)
{
    if (n == 0) n = 1;
    if (n > TAILLE_MAX) return NULL;
    if ((long)n >= SEUIL) {
        int i;
        for (i = 0; i < MAX_GROS && gros_h[i]; i++) ;
        if (i < MAX_GROS) {
            OSErr e = noErr;
            Handle h = TempNewHandle((Size)n, &e);
            if (h && e == noErr) {
                HLock(h);                       /* le bloc ne bouge plus */
                gros_h[i] = h;
                gros_p[i] = *h;
                return *h;
            }
            if (h) DisposeHandle(h);
        }
        if ((long)n > MaxBlock() - RESERVE) return NULL;
    }
    return malloc(n);
}

void *cv_mem_calloc(size_t n, size_t m)
{
    void *p;
    size_t t;
    if (m && n > TAILLE_MAX / m) return NULL;
    t = n * m;
    if (t == 0) t = 1;
    p = cv_mem_malloc(t);
    if (p) memset(p, 0, t);
    return p;
}

void cv_mem_free(void *p)
{
    int i;
    if (!p) return;
    i = indice(p);
    if (i >= 0) {
        DisposeHandle(gros_h[i]);
        gros_h[i] = NULL;
        gros_p[i] = NULL;
        return;
    }
    free(p);
}

void *cv_mem_realloc(void *p, size_t n)
{
    size_t ancien;
    void *q;
    int i;
    if (!p) return cv_mem_malloc(n);
    if (n == 0) n = 1;
    i = indice(p);
    if (i >= 0) {
        ancien = (size_t)GetHandleSize(gros_h[i]);
    } else {
        if ((long)n < SEUIL) return realloc(p, n);   /* petit bloc : comme d'habitude */
        ancien = (size_t)GetPtrSize((Ptr)p);
    }
    q = cv_mem_malloc(n);                            /* nouveau bloc, copie, ancien rendu */
    if (!q) return NULL;
    memcpy(q, p, ancien < n ? ancien : n);
    cv_mem_free(p);
    return q;
}

unsigned long cv_mem_libre_ko(void)
{
    long part = MaxBlock() - RESERVE, temp = TempFreeMem() - 2L * 1024 * 1024;
    unsigned long ko = 0;
    if (part > 0) ko += (unsigned long)part / 1024;
    if (temp > 0) ko += (unsigned long)temp / 1024;
    return ko;
}
