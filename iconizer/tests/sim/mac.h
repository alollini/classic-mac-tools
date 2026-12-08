/* mac.h - Toolbox simulée pour essayer iconizer.c sous Linux (voir
 * ../droplet.sh). Types et constantes repris des Universal Interfaces 3.4.2,
 * alignement 68k (2 octets) pour que hFileInfo et dirInfo se recouvrent
 * comme sur le Mac. Tous les en-têtes Mac du dossier incluent celui-ci. */
#ifndef SIM_MAC_H
#define SIM_MAC_H
#include <stdint.h>
#include <stddef.h>
typedef int16_t OSErr; typedef unsigned char Boolean; enum { false = 0, true = 1 };
typedef unsigned char *StringPtr; typedef const unsigned char *ConstStr255Param;
typedef unsigned char Str63[64]; typedef unsigned char Str255[256]; typedef unsigned char Str31[32];
typedef uint32_t OSType, DescType, AEKeyword; typedef long Size; typedef char *Ptr; typedef Ptr *Handle;
typedef uint32_t KeyMap[4];
#define FOUR(a) ((OSType)(a))
enum { noErr = 0, dskFulErr = -34, ioErr = -36, eofErr = -39, fnfErr = -43, wPrErr = -44, fLckdErr = -45, vLckdErr = -46,
       fBsyErr = -47, dupFNErr = -48, opWrErr = -49, paramErr = -50, permErr = -54, wrPermErr = -61, memFullErr = -108,
       fileBoundsErr = -1309 };
enum { fsRdPerm = 1, fsWrPerm = 2, fsRdWrPerm = 3, fsFromStart = 1, fsFromLEOF = 2, smSystemScript = -1 };
enum { afpAccessDenied = -5000, afpVolLocked = -5031,                        /* d8 : lecture seule */
       kioVAtrbHardwareLockedMask = 0x0080, kioVAtrbSoftwareLockedMask = 0x8000 };
#pragma pack(push, 2)
typedef struct { OSType fdType, fdCreator; uint16_t fdFlags; int16_t v, h; int16_t fdFldr; } FInfo;
typedef struct { int16_t r[4]; uint16_t frFlags; int16_t v, h, frView; } DInfo;
#define SIM_TETE void *qLink; int16_t qType, ioTrap; void *ioCmdAddr, *ioCompletion; OSErr ioResult; \
    StringPtr ioNamePtr; int16_t ioVRefNum, ioFRefNum; int8_t ioFVersNum, filler1; int16_t ioFDirIndex; \
    int8_t ioFlAttrib, ioACUser;
typedef struct { SIM_TETE FInfo ioFlFndrInfo; int32_t ioDirID; uint16_t ioFlStBlk; int32_t ioFlLgLen, ioFlPyLen;
                 uint16_t ioFlRStBlk; int32_t ioFlRLgLen, ioFlRPyLen; uint32_t ioFlCrDat, ioFlMdDat; } HFileInfo;
typedef struct { SIM_TETE DInfo ioDrUsrWds; int32_t ioDrDirID; uint16_t ioDrNmFls; int16_t filler3[9];
                 uint32_t ioDrCrDat, ioDrMdDat, ioDrBkDat; char x[16]; int32_t ioDrParID; } DirInfo;
#pragma pack(pop)
typedef union { HFileInfo hFileInfo; DirInfo dirInfo; } CInfoPBRec;
typedef struct { void *qLink; int16_t qType, ioTrap; void *ioCmdAddr, *ioCompletion; OSErr ioResult;
                 StringPtr ioNamePtr; int16_t ioVRefNum; int32_t filler4; int16_t ioVolIndex;
                 uint32_t ioVCrDate, ioVLsMod; int16_t ioVAtrb; } HVolumeParam;
typedef union { HVolumeParam volumeParam; } HParamBlockRec;
typedef struct { int16_t vRefNum; int32_t parID; Str63 name; } FSSpec;
typedef struct { int16_t year, month, day, hour, minute, second, dayOfWeek; } DateTimeRec;

/* fichiers (sim_fs.c) */
OSErr PBGetCatInfoSync(CInfoPBRec *pb); OSErr PBSetCatInfoSync(CInfoPBRec *pb);
OSErr FSMakeFSSpec(int16_t v, long d, ConstStr255Param n, FSSpec *fs);
OSErr FSpCreate(const FSSpec *fs, OSType cre, OSType type, int16_t script);
OSErr FSpDelete(const FSSpec *fs); OSErr FSpRename(const FSSpec *fs, ConstStr255Param n);
OSErr FSpGetFInfo(const FSSpec *fs, FInfo *fi); OSErr FSpSetFInfo(const FSSpec *fs, const FInfo *fi);
OSErr FSpOpenDF(const FSSpec *fs, int8_t perm, int16_t *ref); OSErr FSpOpenRF(const FSSpec *fs, int8_t perm, int16_t *ref);
OSErr PBHGetVInfoSync(HParamBlockRec *pb);
OSErr FSRead(int16_t ref, long *n, void *p); OSErr FSWrite(int16_t ref, long *n, const void *p);
OSErr GetEOF(int16_t ref, long *n); OSErr SetEOF(int16_t ref, long n); OSErr SetFPos(int16_t ref, int16_t m, long p);
OSErr FSClose(int16_t ref); OSErr FlushVol(void *n, int16_t v);
Boolean EqualString(ConstStr255Param a, ConstStr255Param b, Boolean casse, Boolean diacr);
enum { kOnSystemDisk = -32768, kCreateFolder = 1 };
#define kSystemFolderType FOUR('macs')
#define kDesktopFolderType FOUR('desk')
OSErr FindFolder(int16_t v, OSType t, Boolean c, int16_t *vr, long *d);
void GetDateTime(unsigned long *s); void SecondsToDate(unsigned long s, DateTimeRec *d);
unsigned long TickCount(void);
#define kHasCustomIcon 0x0400

/* interface : rien n'est affiché */
typedef struct { int16_t top, left, bottom, right; } Rect;
typedef struct { int16_t v, h; } Point;
typedef struct { void *visRgn; Rect portRect; } GrafPort, *GrafPtr, *WindowPtr;
typedef struct { int dummy; } **ControlHandle, **CursHandle;
typedef struct { uint16_t what; unsigned long message; uint32_t when; Point where; uint16_t modifiers; } EventRecord;
typedef struct { Rect bounds; } BitMap;
struct QDGlobals { BitMap screenBits; GrafPtr thePort; }; extern struct QDGlobals qd;
enum { everyEvent = 0xFFFF, highLevelEventMask = 0x0400, mouseDown = 1, keyDown = 3, updateEvt = 6,
       kHighLevelEvent = 23, inDrag = 4, inContent = 3, cmdKey = 0x0100, charCodeMask = 0xFF,
       movableDBoxProc = 5, kThemeBrushDialogBackgroundActive = 1, kControlProgressBarProc = 80,
       kControlPushButtonProc = 368, kControlEntireControl = 0, kFontIDGeneva = 3, watchCursor = 4 };
#define kControlProgressBarIndeterminateTag FOUR('inde')
#define gestaltPowerPCProcessorFeatures FOUR('ppcf')
enum { gestaltPowerPCHasVectorInstructions = 4 };
void ParamText(ConstStr255Param a, ConstStr255Param b, ConstStr255Param c, ConstStr255Param d);
void InitCursor(void); int16_t NoteAlert(int16_t id, void *f); int16_t CautionAlert(int16_t id, void *f);
typedef void *DialogPtr;                                                  /* d9 : question des EPS */
DialogPtr GetNewDialog(int16_t id, void *s, WindowPtr derriere);
OSErr SetDialogDefaultItem(DialogPtr d, int16_t i); OSErr SetDialogCancelItem(DialogPtr d, int16_t i);
void ModalDialog(void *filtre, int16_t *item); void DisposeDialog(DialogPtr d);
void GetPort(GrafPtr *p); void SetPort(GrafPtr p); void SetRect(Rect *r, int16_t l, int16_t t, int16_t ri, int16_t b);
void OffsetRect(Rect *r, int16_t h, int16_t v); void EraseRect(const Rect *r); void TextFont(int16_t f);
void TextSize(int16_t s); void MoveTo(int16_t h, int16_t v); void DrawString(ConstStr255Param s);
WindowPtr NewCWindow(void *s, const Rect *r, ConstStr255Param t, Boolean v, int16_t p, WindowPtr b, Boolean g, long rc);
OSErr SetThemeWindowBackground(WindowPtr w, int16_t b, Boolean u);
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param t, Boolean v, int16_t va, int16_t mi, int16_t ma, int16_t p, long rc);
OSErr SetControlData(ControlHandle c, int16_t part, OSType tag, Size n, Ptr d);
void SetControlValue(ControlHandle c, int16_t v); void DisposeWindow(WindowPtr w);
Boolean WaitNextEvent(uint16_t m, EventRecord *e, uint32_t s, void *r);
int16_t FindWindow(Point p, WindowPtr *w); void DragWindow(WindowPtr w, Point p, const Rect *r);
void GlobalToLocal(Point *p); int16_t FindControl(Point p, WindowPtr w, ControlHandle *c);
int16_t TrackControl(ControlHandle c, Point p, void *a); void BeginUpdate(WindowPtr w); void EndUpdate(WindowPtr w);
void UpdateControls(WindowPtr w, void *r); void IdleControls(WindowPtr w);
OSErr Gestalt(OSType s, long *r); void GetKeys(KeyMap k); void SetCursor(void *c); CursHandle GetCursor(int16_t id);
/* Apple Events : non utilisés par l'essai (la liste est remplie directement) */
typedef struct { int d; } AEDesc, AEDescList, AppleEvent;
typedef OSErr (*AEEventHandlerUPP)(const AppleEvent *, AppleEvent *, long);
#define kCoreEventClass FOUR('aevt')
#define kAEOpenDocuments FOUR('odoc')
#define kAEOpenApplication FOUR('oapp')
#define kAEQuitApplication FOUR('quit')
#define keyDirectObject FOUR('----')
#define typeAEList FOUR('list')
#define typeFSS FOUR('fss ')
#define pascal
OSErr AEGetParamDesc(AppleEvent *e, AEKeyword k, DescType t, AEDescList *l); OSErr AECountItems(AEDescList *l, long *n);
OSErr AEGetNthPtr(AEDescList *l, long i, DescType t, AEKeyword *k, DescType *ty, void *p, Size m, Size *s);
OSErr AEDisposeDesc(AEDesc *d); AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerUPP f);
OSErr AEInstallEventHandler(OSType c, OSType i, AEEventHandlerUPP h, long r, Boolean s);
OSErr AEProcessAppleEvent(const EventRecord *e);
void SetApplLimit(Ptr p); Ptr GetApplLimit(void); void MaxApplZone(void); void MoreMasters(void);
void InitGraf(void *p); void InitFonts(void); void InitWindows(void); void InitMenus(void); void TEInit(void);
void InitDialogs(void *p); void FlushEvents(uint16_t a, uint16_t b);
#endif
