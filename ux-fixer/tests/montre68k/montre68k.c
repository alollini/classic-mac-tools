/* montre68k.c : le tableau de bord d'UX fixer, vu par un 68k (d13). Une application
 * d'essai, pour Executor (outils/banc) : les ressources de « UX fixer » sont
 * ajoutées à la sienne (essai_montre.py) ; elle ouvre le DITL du tableau de bord
 * dans un dialogue, appelle le code 'cdev' comme le fait Mac OS (initDev), puis le
 * code 'INIT' comme au démarrage. Touches : c, le cdev ; i, l'INIT ; q, la fin. */
#include <Multiverse.h>

typedef pascal long (*Cdev)(short, short, short, short, EventRecord *, long, DialogPtr);

int main(void)
{
    Rect r = { 30, 10, 460, 540 };
    DialogPtr d;
    EventRecord e;
    Handle h;
    short item, i;
    long v = 3;
    Boolean fini = false;
    InitGraf(&qd.thePort); InitFonts(); InitWindows(); InitMenus(); TEInit(); InitDialogs(0); InitCursor();
    d = NewDialog(NULL, &r, "\pUX fixer", true, documentProc, (WindowPtr)-1, false, 0, Get1Resource('DITL', -4064));
    DrawDialog(d);
    while (!fini) {
        if (!WaitNextEvent(everyEvent, &e, 5, NULL)) continue;
        if (e.what == keyDown) switch (e.message & 0xFF) {
        case 'c':
            h = Get1Resource('cdev', -4064); HLock(h);
            v = ((Cdev)*h)(0, 0, 0, -4064, &e, v, d);
            if (v != 3) SysBeep(1);
            break;
        case 'i':
            h = Get1Resource('INIT', -4048); HLock(h);
            for (i = 0; i < 3; i++) ((void (*)(void))*h)();
            break;
        case 'q': fini = true; break;
        }
        if (IsDialogEvent(&e)) DialogSelect(&e, &d, &item);
    }
    return 0;
}
