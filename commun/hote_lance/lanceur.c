/* lanceur.c - un programme de l'hôte, vu du Mac : une petite application 68k qui donne SON NOM à l'hôte et quitte.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2027 alollini (Espace Lollini), avec Claude.
 *
 * Une seule, en 68k : elle marche dans Basilisk II, ShapeShiftShaver et Classic ; rien à gagner
 * d'une seconde en PowerPC. Dans un Power Mac, la fonction de 'SSSl' est du PowerPC : on y passe par
 * une fiche de Mixed Mode, remplie ici à la main (Mac OS 7.1.2 et plus la lisent telle quelle). */
#include <Multiverse.h>
#include "contrat.h"

typedef long (*Porte)(long, long, long, long, long);
static struct { unsigned short trap; unsigned char version, drapeaux; long r1; unsigned char r2, choix; short nombre;
                unsigned long info; unsigned char r3, isa; unsigned short rd; void *code; long r4, r5; } fiche;
/* long f(5 longs), à la façon du C : résultat de 4 octets, cinq paramètres de 4 octets */
#define INFO (1UL | 3UL << 4 | 3UL << 6 | 3UL << 8 | 3UL << 10 | 3UL << 12 | 3UL << 14)
static char nom[32];

static Porte porte(void)
{
    long v, p;
    if (Gestalt(HL_GESTALT, &p) != noErr || !p) return NULL;
    if (Gestalt('sysa', &v) != noErr || v != 2) return (Porte)p;             /* un 68k : la fonction est du 68k */
    fiche.trap = 0xAAFE; fiche.version = 7; fiche.info = INFO; fiche.isa = 1; fiche.rd = 4; fiche.code = (void *)p;
    FlushCodeCache();
    return (Porte)&fiche;
}

static Boolean francais(void) { long p = GetScriptManagerVariable(40); return p == 1 || p == 6 || p == 11 || p == 18 || p == 98; }

static void dire(short k)                            /* STR# 128 anglais, 129 français */
{
    Str255 t;
    GetIndString(t, francais() ? 129 : 128, k);
    ParamText(LMGetCurApName(), t, (StringPtr)"", (StringPtr)"");
    InitCursor();
    StopAlert(128, NULL);
}

/* Éteindre, comme le menu Spécial : le Finder fait quitter chaque programme, qui peut encore demander d'enregistrer */
static OSErr eteindre(void)
{
    AEAddressDesc a; AppleEvent e, r; OSType f = 'MACS'; OSErr k;
    if ((k = AECreateDesc('sign', (Ptr)&f, 4, &a)) != noErr) return k;
    k = AECreateAppleEvent('FNDR', 'shut', &a, -1, 0, &e);                   /* kAutoGenerateReturnID, kAnyTransactionID */
    AEDisposeDesc(&a);
    if (k) return k;
    k = AESend(&e, &r, 1 | 0x10, 0, -1, NULL, NULL);                         /* kAENoReply, kAENeverInteract */
    AEDisposeDesc(&e);
    return k;
}

int main(void)
{
    Porte f; register StringPtr n; long r; short i;
    InitGraf(&qd.thePort); InitFonts(); InitWindows(); InitMenus(); TEInit(); InitDialogs(NULL);
    n = LMGetCurApName();
    __asm__("" : "+r"(n));                            /* une adresse si basse : que le compilateur n'en déduise rien */
    for (i = 0; i < n[0] && i < 31; i++) nom[i] = (char)n[i + 1];
    f = porte();
    if (!f || f(HL_VERSION, 0, 0, 0, 0) < 1) { dire(1); return 0; }
    r = f(HL_LANCE, (long)nom, 0, 0, 0);
    if (r == HL_R_ETEINDRE) { if (eteindre()) dire(4); }
    else if (r == HL_E_PLEIN) ;                                              /* deux doubles-clics : le premier a servi */
    else if (r == HL_E_NOM) dire(2);
    else if (r < 0) dire(3);
    return 0;
}
