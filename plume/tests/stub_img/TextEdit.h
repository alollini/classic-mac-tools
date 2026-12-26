/* stub d'essai : TextEdit et presse-papiers, le peu que commun/menu_texte.c emploie */
#ifndef STUB_TEXTEDIT
#define STUB_TEXTEDIT
#include "macstub.h"
typedef struct { short selStart, selEnd, teLength; char t[300]; } TERec, *TEPtr, **TEHandle;
short TEGetOffset(Point p, TEHandle t); void TESetSelect(long a, long b, TEHandle t);
OSErr TEFromScrap(void); OSErr TEToScrap(void); long TEGetScrapLength(void);
void TECut(TEHandle t); void TECopy(TEHandle t); void TEPaste(TEHandle t);
#endif
