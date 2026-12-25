/* Bouchons pour compiler reglages.c sur Linux (essais). */
#ifndef STUB_MACTYPES_H
#define STUB_MACTYPES_H
#include <stdint.h>
typedef unsigned char Boolean;
typedef short OSErr;
typedef uint32_t OSType;
typedef unsigned char Str255[256], Str63[64], Str31[32];
typedef struct { short v, h; } Point;
typedef struct { short top, left, bottom, right; } Rect;
typedef void *WindowRef;
typedef const unsigned char *ConstStr255Param;
typedef char *Ptr;
enum { true = 1, false = 0 };
#define noErr 0
#define eofErr (-39)
#define fnfErr (-43)
#define dupFNErr (-48)
#define resNotFound (-192)
#define fsRdPerm 1
#define fsRdWrPerm 3
#define smSystemScript (-1)
#define NULL ((void *)0)
#endif
