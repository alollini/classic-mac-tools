/* sim_mac.h - juste ce que super_alias.c demande à la Toolbox, simulé sous
 * Linux par essai_mac.c : fichiers et ressources en mémoire, dialogue joué
 * d'après une liste de frappes et de clics, AppleShare factice. */
#ifndef SIM_MAC_H
#define SIM_MAC_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define pascal

typedef unsigned char Boolean;
typedef int16_t OSErr;
typedef unsigned char Str255[256], Str63[64];
typedef unsigned char *StringPtr;
typedef const unsigned char *ConstStr255Param;
typedef char *Ptr;
typedef Ptr *Handle;
typedef uint32_t OSType, ResType;
typedef struct { int16_t top, left, bottom, right; } Rect;
typedef struct { int16_t v, h; } Point;
typedef struct { int16_t vRefNum; int32_t parID; Str63 name; } FSSpec;
typedef struct { OSType fdType, fdCreator; uint16_t fdFlags; Point fdLocation; int16_t fdFldr; } FInfo;
typedef struct { uint32_t highLongOfPSN, lowLongOfPSN; } ProcessSerialNumber;
typedef struct { uint32_t processInfoLength; StringPtr processName; FSSpec *processAppSpec; } ProcessInfoRec;
typedef struct { Ptr ioBuffer; int16_t ioVRefNum; } IOParam;
typedef union { IOParam ioParam; } ParamBlockRec;
typedef struct { StringPtr ioNamePtr; int16_t ioVRefNum; int16_t ioVolIndex; } HVolumeParam;
typedef union { HVolumeParam volumeParam; } HParamBlockRec;
typedef struct { StringPtr ioNamePtr; int16_t ioVRefNum; StringPtr ioNewName; int32_t ioNewDirID; int32_t ioDirID; } CMovePBRec;
typedef struct { uint16_t what; uint32_t message; uint32_t when; Point where; uint16_t modifiers; } EventRecord;
typedef struct { int16_t selStart, selEnd, teLength; unsigned char text[256]; } TERec, *TEPtr, **TEHandle;
typedef struct { TEHandle textH; int16_t editField; } DialogRecord, *DialogPeek, *DialogPtr, *WindowPtr;
typedef struct { int x; } Cursor, *CursPtr, **CursHandle;
typedef Boolean (*ModalFilterUPP)(DialogPtr, EventRecord *, short *);
#define NewModalFilterUPP(p) (p)
typedef struct UnsignedWide { uint32_t hi, lo; } UnsignedWide;
typedef struct { void *thePort; } QDGlobals;
extern QDGlobals qd;

enum {
    noErr = 0, eofErr = -39, fnfErr = -43, dupFNErr = -48, memFullErr = -108, userCanceledErr = -128,
    resNotFound = -192, fsRdPerm = 1, fsRdWrPerm = 3, smSystemScript = -1, kCurrentProcess = 2,
    keyDown = 3, autoKey = 5, charCodeMask = 0xFF, cmdKey = 0x100, everyEvent = -1, watchCursor = 4
};
#define kPreferencesFolderType 'pref'
#define kDesktopFolderType 'desk'
#define kTemporaryFolderType 'temp'

void Microseconds(UnsignedWide *t);
void GetDateTime(unsigned long *t);
unsigned long TickCount(void);
long FreeMem(void);
void GetMouse(Point *p);
void GetIndString(StringPtr s, short id, short i);
void ParamText(ConstStr255Param a, ConstStr255Param b, ConstStr255Param c, ConstStr255Param d);
void InitCursor(void);
short StopAlert(short id, void *f);
short NoteAlert(short id, void *f);
void NumToString(long n, StringPtr s);
OSErr FindFolder(short v, OSType t, Boolean creer, short *vr, long *d);
OSErr FSMakeFSSpec(short v, long d, ConstStr255Param nom, FSSpec *fs);
OSErr FSpCreate(FSSpec *fs, OSType createur, OSType type, short script);
OSErr FSpOpenDF(FSSpec *fs, char perm, short *ref);
OSErr FSWrite(short ref, long *n, const void *p);
OSErr FSRead(short ref, long *n, void *p);
OSErr FSClose(short ref);
OSErr GetEOF(short ref, long *n);
OSErr FSpDelete(FSSpec *fs);
OSErr FlushVol(void *nom, short v);
CursHandle GetCursor(short id);
void SetCursor(const Cursor *c);
OSErr PBVolumeMount(ParamBlockRec *pb);
OSErr PBHGetVInfoSync(HParamBlockRec *pb);
OSErr PBCatMoveSync(CMovePBRec *pb);
void GetDialogItem(DialogPtr d, short i, short *t, Handle *h, Rect *r);
void GetDialogItemText(Handle h, StringPtr s);
void SetDialogItemText(Handle h, ConstStr255Param s);
void SelectDialogItemText(DialogPtr d, short i, short a, short b);
void TESetSelect(long a, long b, TEHandle te);
void DialogCut(DialogPtr d);
void DialogCopy(DialogPtr d);
void DialogPaste(DialogPtr d);
Ptr NewPtr(long n);
void DisposePtr(Ptr p);
Handle NewHandle(long n);
long GetHandleSize(Handle h);
void HLock(Handle h);
void HUnlock(Handle h);
OSErr HandToHand(Handle *h);
void UseResFile(short r);
short CurResFile(void);
short Count1Types(void);
void Get1IndType(ResType *t, short i);
short Count1Resources(ResType t);
Handle Get1IndResource(ResType t, short i);
Handle Get1Resource(ResType t, short id);
void GetResInfo(Handle h, short *id, ResType *t, StringPtr nom);
void AddResource(Handle h, ResType t, short id, ConstStr255Param nom);
OSErr ResError(void);
void FSpCreateResFile(FSSpec *fs, OSType createur, OSType type, short script);
short FSpOpenResFile(FSSpec *fs, char perm);
void UpdateResFile(short r);
void CloseResFile(short r);
OSErr FSpGetFInfo(FSSpec *fs, FInfo *fi);
OSErr FSpSetFInfo(FSSpec *fs, FInfo *fi);
OSErr GetProcessInformation(ProcessSerialNumber *psn, ProcessInfoRec *pi);
DialogPtr GetNewDialog(short id, void *m, WindowPtr derriere);
void SetDialogDefaultItem(DialogPtr d, short i);
void SetDialogCancelItem(DialogPtr d, short i);
void SetDialogTracksCursor(DialogPtr d, Boolean b);
void ModalDialog(ModalFilterUPP f, short *item);
void DisposeDialog(DialogPtr d);
OSErr Gestalt(OSType s, long *r);
void MaxApplZone(void);
void InitGraf(void *p);
void InitFonts(void);
void InitWindows(void);
void InitMenus(void);
void TEInit(void);
void InitDialogs(void *p);
void FlushEvents(short a, short b);

/* MacTCP (pilote .IPP) : ce que demande la sonde de d3. Les décalages sont
 * vérifiés à la compilation pour le Mac (super_alias.c), pas ici. */
typedef uint32_t ip_addr;
typedef uint16_t tcp_port;
typedef Ptr StreamPtr;
typedef void *ParmBlkPtr;
typedef struct { Ptr rcvBuff; uint32_t rcvBuffLen; void *notifyProc; Ptr userDataPtr; } TCPCreatePB;
typedef struct {
    uint8_t ulpTimeoutValue, ulpTimeoutAction, validityFlags, commandTimeoutValue;
    ip_addr remoteHost; tcp_port remotePort; ip_addr localHost; tcp_port localPort;
    uint8_t tosFlags, precedence, dontFrag, timeToLive, security, optionCnt, options[40];
    Ptr userDataPtr;
} TCPOpenPB;
typedef struct {
    void *qLink; int16_t qType, ioTrap; Ptr ioCmdAddr; void *ioCompletion; OSErr ioResult;
    StringPtr ioNamePtr; int16_t ioVRefNum, ioCRefNum, csCode; StreamPtr tcpStream;
    union { TCPCreatePB create; TCPOpenPB open; } csParam;
} TCPiopb;
enum {
    TCPCreate = 30, TCPActiveOpen = 32, TCPRelease = 42, timeoutValue = 0x80, timeoutAction = 0x40,
    insufficientResources = -23009, connectionTerminated = -23012, openFailed = -23015, commandTimeout = -23016
};
OSErr OpenDriver(ConstStr255Param nom, short *ref);
OSErr PBControlSync(ParmBlkPtr pb);
OSErr PBControlAsync(ParmBlkPtr pb);
void SystemTask(void);
#endif
