/* nav_glisser.c - voir nav_glisser.h */
#include <CodeFragments.h>
#include <Gestalt.h>
#include <string.h>
#include "nav_glisser.h"
#include "../../plume/src/journal.h"

Boolean g_drag = false;
struct NavGlisser g_gl;

void glisser_ouvrir(void)
{
    static const char *const NOMS[] = { "\pNewDrag", "\pDisposeDrag", "\pAddDragItemFlavor", "\pSetDragSendProc", "\pSetDragItemBounds",
        "\pTrackDrag", "\pGetDropLocation", "\pSetDragItemFlavorData", "\pWaitMouseMoved" };       /* dans l'ordre de NavGlisser */
    CFragConnectionID lien;
    Ptr adr;
    Str255 err;
    long g = 0;
    unsigned k;
    void **f = (void **)&g_gl;
    if (Gestalt(gestaltDragMgrAttr, &g) || !(g & (1L << gestaltDragMgrPresent))) { journal("Drag Manager absent."); return; }
    if (GetSharedLibrary((ConstStr63Param)"\pDragLib", kPowerPCCFragArch, kReferenceCFrag, &lien, &adr, err) &&
        GetSharedLibrary((ConstStr63Param)"\pInterfaceLib", kPowerPCCFragArch, kReferenceCFrag, &lien, &adr, err)) { journal("DragLib introuvable."); return; }
    for (k = 0; k < sizeof NOMS / sizeof NOMS[0]; k++) {
        CFragSymbolClass c;
        if (FindSymbol(lien, (ConstStr255Param)NOMS[k], &adr, &c) || !adr) { journal_n("DragLib : fonction absente, numero", (long)k); return; }
        f[k] = (void *)adr;                                   /* descripteur de fonction PowerPC : un pointeur de fonction */
    }
    g_drag = true;
}
