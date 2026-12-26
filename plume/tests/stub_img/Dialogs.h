/* stub d'essai : un dialogue à champs de texte */
#ifndef STUB_DIALOGS
#define STUB_DIALOGS
#include "TextEdit.h"
typedef struct { WindowRecord window; TEHandle textH; short editField; } DialogRecord, *DialogPeek; typedef DialogRecord *DialogPtr;
enum { editText = 16, statText = 8, itemDisable = 128, keyDown = 3, mouseDown = 1, cmdKey = 256, controlKey = 4096, charCodeMask = 255, inContent = 3, inDrag = 4 };
short FindWindow(Point p, WindowPtr *w); void GlobalToLocal(Point *p);
short FindDialogItem(DialogPtr d, Point p); void GetDialogItem(DialogPtr d, short i, short *ty, Handle *h, Rect *r);
void SelectDialogItemText(DialogPtr d, short i, short a, short b);
#endif
