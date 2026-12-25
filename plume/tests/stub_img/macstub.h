/* Boîte à outils Mac réduite au strict nécessaire pour compiler images.c
 * sous Linux (tests/test_images.c). Rien n'est dessiné ; le disque est en mémoire. */
#ifndef MACSTUB_H
#define MACSTUB_H
#include <stddef.h>
#include <stdint.h>
#define pascal
typedef unsigned char Boolean;
typedef short SInt16; typedef short OSErr; typedef uint32_t OSType; typedef uint32_t UInt32;
typedef long Size; typedef char *Ptr; typedef Ptr *Handle;
typedef unsigned char Str255[256]; typedef const unsigned char *ConstStr255Param;
typedef unsigned char Str63[64];
enum { false = 0, true = 1 };
typedef struct { short top, left, bottom, right; } Rect;
typedef struct { short v, h; } Point;
typedef struct { unsigned short red, green, blue; } RGBColor;
typedef struct { unsigned char pat[8]; } Pattern;
typedef struct { Ptr baseAddr; short rowBytes; Rect bounds; } BitMap;
typedef struct { Ptr baseAddr; short rowBytes; Rect bounds; short pixelSize; } PixMap, *PixMapPtr, **PixMapHandle;
typedef struct { BitMap portBits; Rect portRect; } GrafPort, *GrafPtr, *WindowPtr;
typedef struct { GrafPort port; Boolean hilited; } WindowRecord, *WindowPeek;
typedef struct { PixMapHandle pm; unsigned char *px; } GWorld, *GWorldPtr;
typedef struct { PixMapHandle gdPMap; } GDevice, **GDHandle;
typedef struct { Rect contrlRect; int actif; unsigned char titre[64]; short valeur; } ControlRecord, **ControlHandle;
typedef short ControlPartCode;
typedef void (*ControlUserPaneDrawUPP)(ControlHandle, SInt16);
typedef struct { short what; unsigned long message, when; Point where; short modifiers; } EventRecord;
typedef struct { short vRefNum; long parID; unsigned char name[64]; } FSSpec;
typedef struct { unsigned char *ioNamePtr; short ioVRefNum; short ioVolIndex; unsigned short ioVAtrb;
                 unsigned short ioVFrBlk; long ioVAlBlkSiz; } HVolumeParam;              /* 1.0d23 */
typedef union { HVolumeParam volumeParam; } HParamBlockRec;
OSErr PBHGetVInfoSync(HParamBlockRec *pb);
typedef struct { Pattern white, arrow; } QDGlobals;
extern QDGlobals qd;
enum { noErr = 0, ioErr = -36, eofErr = -39, fnfErr = -43, dupFNErr = -48, dskFulErr = -34, memFullErr = -108 };
enum { fsRdPerm = 1, fsRdWrPerm = 3, fsFromStart = 1 };
enum { srcCopy = 0, srcOr = 1, ditherCopy = 64, bold = 1, kFontIDGeneva = 3, useTempMem = 4 };
enum { kControlUserPaneProc = 256, kControlPushButtonProc = 368, kControlEntireControl = 0,
       kControlUserPaneDrawProcTag = 1, kControlPushButtonDefaultTag = 2 };
enum { kThemeTextColorModelessDialogActive = 1, kThemeTextColorModelessDialogInactive = 2 };
enum { kOnSystemDisk = -32768, kCreateFolder = 1, smSystemScript = -1 };
#define kDesktopFolderType 'desk'
#define NewControlUserPaneDrawUPP(f) (f)
void SetRect(Rect *r, short l, short t, short ri, short b);
void InsetRect(Rect *r, short dh, short dv);
Boolean PtInRect(Point p, const Rect *r);
void InvalRect(const Rect *r);
void GetPort(GrafPtr *p); void SetPort(GrafPtr p);
void BackPat(const Pattern *p); void RGBBackColor(const RGBColor *c); void RGBForeColor(const RGBColor *c);
void PenNormal(void); void PenSize(short h, short v); void FrameRect(const Rect *r);
void TextFont(short f); void TextSize(short s); void TextFace(short f); void TextMode(short m);
void MoveTo(short h, short v); void DrawText(const void *t, short d, short n); void DrawString(const unsigned char *s);
void DrawChar(short c); short TextWidth(const void *t, short d, short n); short StringWidth(const unsigned char *s);
void LMGetHiliteRGB(RGBColor *c);
GDHandle GetMainDevice(void);
void SetThemeTextColor(short c, SInt16 prof, Boolean coul);
PixMapHandle GetGWorldPixMap(GWorldPtr g); Boolean LockPixels(PixMapHandle p); void UnlockPixels(PixMapHandle p);
Ptr GetPixBaseAddr(PixMapHandle p);
OSErr NewGWorld(GWorldPtr *g, short prof, const Rect *r, void *ct, void *gd, long flags);
void DisposeGWorld(GWorldPtr g);
void CopyBits(const BitMap *s, const BitMap *d, const Rect *sr, const Rect *dr, short mode, void *rgn);
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param t, Boolean vis, short v, short mi, short ma, short proc, long ref);
OSErr SetControlData(ControlHandle c, short part, long tag, Size n, Ptr p);
OSErr EmbedControl(ControlHandle c, ControlHandle dans);
void LocalToGlobal(Point *p);
void MoveControl(ControlHandle c, short h, short v); void SizeControl(ControlHandle c, short w, short h);
Boolean IsControlActive(ControlHandle c); OSErr ActivateControl(ControlHandle c); OSErr DeactivateControl(ControlHandle c);
void SetControlTitle(ControlHandle c, ConstStr255Param t);
unsigned long TickCount(void); UInt32 GetDblTime(void);
OSErr FindFolder(short vref, OSType t, Boolean creer, short *vr, long *dir);
OSErr FSMakeFSSpec(short vref, long dir, ConstStr255Param nom, FSSpec *fs);
OSErr FSpCreate(const FSSpec *fs, OSType cre, OSType type, short script);
OSErr FSpOpenDF(const FSSpec *fs, char perm, short *ref);
OSErr FSWrite(short ref, long *n, const void *p); OSErr FSRead(short ref, long *n, void *p);
OSErr FSClose(short ref); OSErr SetEOF(short ref, long n); OSErr FlushVol(void *n, short vref);
OSErr FSpDelete(const FSSpec *fs);
/* commun/image_mac.c */
typedef struct { OSType fdType, fdCreator; unsigned short fdFlags; Point fdLocation; short fdFldr; } FInfo;
OSErr FSpGetFInfo(const FSSpec *fs, FInfo *f); OSErr FSpSetFInfo(const FSSpec *fs, const FInfo *f);
OSErr FSpRename(const FSSpec *fs, ConstStr255Param nom);
typedef struct { short ascent, descent, widMax, leading; } FontInfo;
void GetFontInfo(FontInfo *f);
/* onglet Web (web.c) : listes déroulantes et menus */
typedef struct MenuRec { int n; unsigned char art[8][64]; } MenuRec, *MenuPtr, **MenuHandle;
typedef void *ControlActionUPP;
enum { popupTitleLeftJust = 0, kControlPopupButtonProc = 400 };
short GetControlValue(ControlHandle c); void SetControlValue(ControlHandle c, short v);
ControlPartCode TrackControl(ControlHandle c, Point pt, ControlActionUPP a);
MenuHandle NewMenu(short id, ConstStr255Param t); void AppendMenu(MenuHandle m, ConstStr255Param t);
void InsertMenu(MenuHandle m, short avant); void SetMenuItemText(MenuHandle m, short i, ConstStr255Param t);
void DeleteMenu(short id); void DisposeMenu(MenuHandle m); long PopUpMenuSelect(MenuHandle m, short v, short h, short i); void SetCursor(const void *c);
#endif
