/* pas68k.c : ce que voit un 68k qui ouvre une application PowerPC. Sans lui, Mac OS dit « l'application est endommagée »
 * (Alex, Basilisk II, 29 déc. 2026). C'est tout le 68k de Plume, PlumeWeb, Iconizer et GaiaBench_Altivec : une alerte en
 * anglais, puis on quitte. Un Power Mac ne lit jamais ces quelques centaines d'octets : il suit la ressource 'cfrg'.
 * Rangé par outils/porte68k.py (CODE 0 et 1, ALRT et DITL 6868). Ni bibliothèque ni variable ; pour 68000.
 *   bash outils/pas68k/construire.sh        refait pas68k.bin (image ghcr.io/autc04/retro68) */
#include <Multiverse.h>

__asm__("   .text\n   bra.w pas68k\n   .even\n");

static __attribute__((used)) void pas68k(void)
{
    QDGlobals qd;
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    TEInit();
    InitDialogs(0);
    __asm__ volatile(".short 0xA850" : : : "d0", "d1", "d2", "a0", "a1", "cc", "memory");       /* InitCursor */
    __asm__ volatile("clr.w -(%%sp)\n move.w #6868,-(%%sp)\n clr.l -(%%sp)\n .short 0xA986\n addq.l #2,%%sp"      /* StopAlert(6868, nil) */
        : : : "d0", "d1", "d2", "a0", "a1", "cc", "memory");
    __asm__ volatile(".short 0xA9F4");                                                          /* ExitToShell */
}
