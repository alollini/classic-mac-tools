/* hote_lance.h - le module à brancher dans un émulateur (ShapeShiftShaver, Basilisk II, Ptolemy-Ports).
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2027 alollini (Espace Lollini), avec Claude.
 * Un seul fichier C, sans rien à lier. Comment le brancher : LISEZMOI.txt. */
#ifndef HOTE_LANCE_H
#define HOTE_LANCE_H
#include <stdint.h>
#include "contrat.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* Adresse du Mac -> pointeur, comme dans hote_web.h. *n : octets voulus, puis ceux qui
     * se suivent vraiment à partir de là. NULL : hors de sa mémoire vive. */
    unsigned char *(*adresse)(void *ctx, uint32_t a, uint32_t *n, int ecrire);
    void (*journal)(void *ctx, const char *ligne);      /* règle 5 ; ASCII ou UTF-8, sans fin de ligne */
    void *ctx;
} HlMac;

/* Au démarrage du Mac, une fois. liste : le dossier des .desktop ; partages : tous les dossiers
 * que le Mac peut écrire, n en tout. 1 : poser le Gestalt ; 0 : pas de porte, et le journal dit
 * pourquoi (rien n'est dit si la liste n'existe pas : c'est le cas ordinaire). */
int     hl_brancher(const HlMac *mac, const char *liste, const char *const *partages, int n);
/* La fonction du contrat, sur le fil de l'émulateur */
int32_t hl_appel(uint32_t op, uint32_t a, uint32_t b, uint32_t c, uint32_t d);

#ifdef __cplusplus
}
#endif
#endif
