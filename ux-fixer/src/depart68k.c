/* UX fixer - le début des deux codes, INIT et cdev, en 68k (d13).
 * Les deux codes de d12 commençaient par le PowerPC, que seul un Power Mac sait
 * lire : ouvert sur un 68k, d12 figeait Mac OS (Alex, Basilisk II, 29 déc. 2026).
 * Ici : sur un Power Mac avec Mac OS 8.5 ou plus, on saute au PowerPC, rangé
 * juste après (faire_tdb.py), sans rien toucher à la pile. Sinon :
 *   INIT : l'icône barrée de rouge, au bas de l'écran, et c'est tout ;
 *   cdev : le tableau de bord dit pourquoi, à la place de ses cases.
 * Compilé deux fois (POUR_INIT ou non), pour 68000, sans variable ni
 * bibliothèque : seulement des appels à Mac OS par A-line (essai_depart.py). */
#include <Multiverse.h>

#ifdef POUR_INIT
#define ICI "pas_ici"
#else
#define ICI "PAS_ICI"                      /* une fonction « pascal » : gcc met son nom en capitales */
#endif

__asm__(
"   .text\n"
"   move.l #0x73797361,%d0\n"                  /* Gestalt 'sysa' : 2 = PowerPC */
"   .short 0xA1AD\n"
"   tst.w  %d0\n"
"   bne.s  1f\n"
"   move.l %a0,%d0\n"
"   subq.l #2,%d0\n"
"   bne.s  1f\n"
"   move.l #0x73797376,%d0\n"                  /* 'sysv' : le PowerPC demande 8.5 (NewGestaltValue) */
"   .short 0xA1AD\n"
"   move.l %a0,%d0\n"
"   cmpi.w #0x0850,%d0\n"
"   blt.s  1f\n"
"   bra.w  fin68k\n"
"1: bra.w  " ICI "\n"
"   .even\n");

#ifdef POUR_INIT

/* Où dessiner : la règle des icônes de démarrage (ShowInitIcon 1.0.1, 1995, de
 * Peter N Lewis, Jim Walker et François Pottier) : chacun laisse à ces adresses
 * la place du suivant, avec un nombre de contrôle. */
#define CONTROLE_V (*(volatile unsigned short *)0x928)
#define PLACE_V    (*(volatile short *)0x92A)
#define PLACE_H    (*(volatile short *)0x92C)
#define CONTROLE_H (*(volatile unsigned short *)0x92E)
static inline unsigned short controle(short x)
{
    unsigned short u = (unsigned short)x;
    return (unsigned short)(((u << 1) | (x < 0 ? 0xFFFF : 0)) ^ 0x1021);      /* x signé, comme dans l'original */
}

static inline long gestalt(long quoi)           /* la réponse, ou 0 */
{
    register long d0 __asm__("d0") = quoi;
    register long a0 __asm__("a0");
    __asm__ volatile(".short 0xA1AD" : "+d"(d0), "=a"(a0) : : "d1", "d2", "a1", "cc", "memory");
    return (short)d0 ? 0 : a0;
}

static __attribute__((used)) void pas_ici(void)      /* static : les deux sauts du début se résolvent sans éditeur de liens */
{
    struct { QDGlobals qd; long a5; } g;       /* un monde QuickDraw à nous : au démarrage, il n'y en a pas */
    union { GrafPort simple; CGrafPort couleur; } port;
    Rect r;
    long garde;
    if (gestalt('sysv') < 0x700) return;       /* PlotIconID vient avec System 7 ; pas Gestalt 'icon' : Executor n'y répond pas, l'essai ne verrait rien */
    __asm__ volatile("move.l %%a5,%0\n move.l %1,%%a5" : "=d"(garde) : "d"(&g.a5));
    InitGraf(&g.qd.thePort);
    if (controle(PLACE_H) != CONTROLE_H) PLACE_H = 8;
    if (controle(PLACE_V) != CONTROLE_V) PLACE_V = (short)(g.qd.screenBits.bounds.bottom - 40);
    r.left = PLACE_H;
    r.top = PLACE_V;
    if (r.left + 34 > g.qd.screenBits.bounds.right) { r.left = 8; r.top -= 40; }
    r.right = (short)(r.left + 32);
    r.bottom = (short)(r.top + 32);
    if (gestalt('qd  ') > 0) OpenCPort(&port.couleur);
    else OpenPort(&port.simple);               /* pas de QuickDraw en couleurs : la croix sera noire */
    __asm__ volatile(                          /* OSErr PlotIconID(&r, 0, 0, -4048) : _IconDispatch, System 7 */
        "clr.w -(%%sp)\n move.l %0,-(%%sp)\n clr.l -(%%sp)\n move.w #-4048,-(%%sp)\n"
        "move.w #0x0500,%%d0\n .short 0xABC9\n addq.l #2,%%sp"
        : : "d"(&r) : "d0", "d1", "d2", "a0", "a1", "cc", "memory");
    ClosePort(&port.simple);                   /* le même appel pour les deux */
    PLACE_H = (short)(r.left + 40);
    PLACE_V = r.top;
    CONTROLE_H = controle(PLACE_H);
    CONTROLE_V = controle(PLACE_V);
    __asm__ volatile("move.l %0,%%a5" : : "d"(garde));
}

#else

enum { iEtat = 12, iVersion = 14, NB = 15, TEXTE = -4064 };    /* comme panneau.c ; TEXTE : la ressource 'STR ' */

static __attribute__((used)) pascal long pas_ici(short message, short item, short n, short id, EventRecord *ev, long valeur, DialogPtr d)
{
    short i, type;
    Handle h, t;
    Rect r;
    (void)item; (void)id; (void)ev;
    if (message != 0) return valeur;           /* initDev seulement */
    for (i = 1; i <= NB; i++) if (i != iEtat && i != iVersion) HideDialogItem(d, n + i);
    t = Get1Resource('STR ', TEXTE);
    if (!t) return valeur;
    HLock(t);
    GetDialogItem(d, n + iEtat, &type, &h, &r);
    r.bottom = 200;
    r.top = 24;                                /* en haut, à la place des cases */
    SetDialogItem(d, n + iEtat, type, h, &r);
    SetDialogItemText(h, (ConstStr255Param)*t);
    HUnlock(t);
    return valeur;
}

#endif

__asm__("   .text\n   .balign 16,0\nfin68k:\n");      /* ici, le PowerPC */
