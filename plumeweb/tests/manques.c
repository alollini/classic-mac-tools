/* manques.c - fonctions du système absentes d'Executor (émulateur d'essai, -DESSAI=ON) */
#include <Dialogs.h>
#include <Events.h>
#include <Files.h>
#include <Script.h>
#include <OSUtils.h>
#include <Timer.h>
#include <string.h>
pascal void GetDateTime(unsigned long *s) { *s = *(volatile unsigned long *)0x20C; }
pascal UInt32 GetDblTime(void) { return *(volatile UInt32 *)0x2F0; }
pascal void ReadLocation(MachineLocation *l) { memset(l, 0, sizeof *l); }        /* Greenwich */
pascal OSErr GetVRefNum(short r, short *v)
{
    FCBPBRec p; memset(&p, 0, sizeof p); p.ioRefNum = r;
    { OSErr e = PBGetFCBInfoSync(&p); *v = p.ioFCBVRefNum; return e; }
}
pascal void Microseconds(UnsignedWide *t)
{
    static UInt32 g = 12345, n, avant;                    /* entre deux tops, des pas inégaux : Certainly y cherche du hasard */
    UInt32 base = TickCount() * 16667UL;
    g = g * 1103515245UL + 12345; n = base == avant ? n + 1 + (g >> 28) : 0; avant = base;
    t->hi = 0; t->lo = base + n;
}
pascal Boolean EqualString(ConstStr255Param a, ConstStr255Param b, Boolean c, Boolean d) { int k; (void)d; if (a[0] != b[0]) return false; for (k = 1; k <= a[0]; k++) { int x = a[k], y = b[k]; if (!c) { if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; } if (x != y) return false; } return true; }
pascal Boolean StdFilterProc(DialogPtr d, EventRecord *e, DialogItemIndex *i)
{
    char c = (char)(e->message & charCodeMask); (void)d;
    if (e->what == keyDown && (c == '\r' || c == 3)) { *i = 1; return true; }
    if (e->what == keyDown && c == 27) { *i = 2; return true; }
    return false;
}
#undef DialogCut
#undef DialogCopy
#undef DialogPaste
pascal void DialogCut(DialogPtr d) { (void)d; }
pascal void DialogCopy(DialogPtr d) { (void)d; }
pascal void DialogPaste(DialogPtr d) { (void)d; }
#include <Aliases.h>
pascal OSErr NewAlias(const FSSpec *a, const FSSpec *b, AliasHandle *h) { (void)a; (void)b; *h = NULL; return paramErr; }      /* arrête Executor net ; sert à prévenir le Finder (image_mac.c) */
