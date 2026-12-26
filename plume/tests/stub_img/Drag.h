/* stub d'essai : Drag Manager, Apple events et fragments, le peu que commun/glisser.c emploie */
#ifndef STUB_DRAG
#define STUB_DRAG
#include "macstub.h"
typedef struct Glisse *DragReference; typedef uint32_t ItemReference, FlavorType, FlavorFlags;
typedef struct { OSType descriptorType; Handle dataHandle; } AEDesc;
typedef struct { OSType fileType, fileCreator; unsigned short fdFlags; FlavorType promisedFlavor; } PromiseHFSFlavor;
typedef OSErr (*DragSendDataUPP)(FlavorType, void *, ItemReference, DragReference);
#define NewDragSendDataUPP(f) (f)
enum { flavorNotSaved = 4, userCanceledErr = -128, badDragFlavorErr = -1852, dragNotAcceptedErr = -1857, dirNFErr = -120, vLckdErr = -46, wPrErr = -44, ioDirMask = 0x10 };
#define flavorTypePromiseHFS 'phfs'
#define typeFSS 'fss '
#define gestaltDragMgrAttr 'drag'
enum { gestaltDragMgrPresent = 0 };
OSErr AECoerceDesc(const AEDesc *a, OSType t, AEDesc *b); OSErr AEDisposeDesc(AEDesc *a);
typedef struct { struct { unsigned char *ioNamePtr; short ioVRefNum; long ioDrDirID; unsigned char ioFlAttrib; } dirInfo; } CInfoPBRec;
OSErr PBGetCatInfoSync(CInfoPBRec *p);
typedef Rect **RgnHandle; RgnHandle NewRgn(void); void DisposeRgn(RgnHandle r); void RectRgn(RgnHandle r, const Rect *q); void DiffRgn(RgnHandle a, RgnHandle b, RgnHandle c);
typedef void *CFragConnectionID; typedef int CFragSymbolClass; typedef const unsigned char *ConstStr63Param;
enum { kPowerPCCFragArch, kReferenceCFrag };
OSErr GetSharedLibrary(ConstStr63Param n, int a, int b, CFragConnectionID *c, Ptr *p, Str255 e); OSErr FindSymbol(CFragConnectionID c, ConstStr255Param n, Ptr *p, CFragSymbolClass *k);
short Gestalt(unsigned long s, long *r);
#endif
