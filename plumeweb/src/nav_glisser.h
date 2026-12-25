/* nav_glisser.h - Drag Manager, cherché au lancement : s'il manquait, l'application
 * s'ouvrirait quand même (Ctrl-clic > Enregistrer l'image reste possible). */
#ifndef NAV_GLISSER_H
#define NAV_GLISSER_H
#include <Drag.h>

extern Boolean g_drag;                   /* présent */
void glisser_ouvrir(void);

extern struct NavGlisser {
    pascal OSErr   (*NewDrag)(DragReference *);
    pascal OSErr   (*DisposeDrag)(DragReference);
    pascal OSErr   (*AddDragItemFlavor)(DragReference, ItemReference, FlavorType, const void *, Size, FlavorFlags);
    pascal OSErr   (*SetDragSendProc)(DragReference, DragSendDataUPP, void *);
    pascal OSErr   (*SetDragItemBounds)(DragReference, ItemReference, const Rect *);
    pascal OSErr   (*TrackDrag)(DragReference, const EventRecord *, RgnHandle);
    pascal OSErr   (*GetDropLocation)(DragReference, AEDesc *);
    pascal OSErr   (*SetDragItemFlavorData)(DragReference, ItemReference, FlavorType, const void *, Size, UInt32);
    pascal Boolean (*WaitMouseMoved)(Point);
} g_gl;
#endif
