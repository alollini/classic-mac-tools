/*
 *  Multiverse.h (a make-believe one) - what cleaner.c asks of Mac OS, for test_cleaner.c
 *
 *  (and what installeur.c asks, for essai_installeur.c)
 *  ShapeShiftShaver (C) 2026 Alexandre Lollini (alollini) and contributors
 *  GPL 2 or later (see COPYING). Written for the test; nothing of Apple's.
 */
#ifndef FAUX_H
#define FAUX_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char Str255[256], Str63[64], Str31[32], *StringPtr, Boolean, Byte;
typedef const unsigned char *ConstStr255Param;
typedef short OSErr; typedef unsigned long OSType; typedef char *Ptr, **Handle;
typedef struct { short v, h; } Point; typedef struct { short top, left, bottom, right; } Rect;
typedef struct { unsigned short red, green, blue; } RGBColor;
typedef struct { Rect portRect; } GrafPort, *WindowPtr, *GrafPtr;
typedef struct { unsigned char contrlHilite; Rect contrlRect; } ControlRecord, **ControlHandle;
typedef struct { short x; } **MenuHandle; typedef struct { short x; } Cursor, **CursHandle;
typedef struct { short what; long message, when; Point where; short modifiers; } EventRecord;
typedef struct { long a; Handle b; } AppleEvent;
typedef struct { short year, month, day, hour, minute, second, dayOfWeek; } DateTimeRec;
typedef struct { OSType fdType, fdCreator; unsigned short fdFlags; Point fdLocation; short fdFldr; } FInfo;
typedef struct { StringPtr ioNamePtr; short ioVRefNum, ioFDirIndex; unsigned char ioFlAttrib; FInfo ioFlFndrInfo; long ioDirID;
	long ioFlLgLen, ioFlRLgLen; unsigned long ioFlCrDat, ioFlMdDat; long ioFlParID; } HFileInfo;
typedef struct { Rect frRect; unsigned short frFlags; Point frLocation; short frView; } DInfo;	/* the flags stand where a file's do */
typedef struct { StringPtr ioNamePtr; short ioVRefNum, ioFDirIndex; unsigned char ioFlAttrib; DInfo ioDrUsrWds; long ioDrDirID;
	long a, b; unsigned long c, d; long ioDrParID; } DirInfo;
typedef union { HFileInfo hFileInfo; DirInfo dirInfo; } CInfoPBRec;
typedef struct { StringPtr ioNamePtr; short ioVRefNum; long ioDirID, ioNewDirID; } CMovePBRec;
typedef struct { StringPtr ioNamePtr; short ioVRefNum, ioVolIndex; unsigned short ioVFrBlk; long ioVAlBlkSiz, ioVFndrInfo[8]; } HVolumeParam;
typedef struct { StringPtr ioNamePtr; short ioVRefNum; long ioDirID; } HFileParam;
typedef union { HVolumeParam volumeParam; HFileParam fileParam; } HParamBlockRec;
typedef struct { StringPtr ioNamePtr; short ioRefNum, ioFCBVRefNum; long ioFCBParID; } FCBPBRec;	/* from here: for the installer */
typedef struct { long a; Handle b; } AEDesc;
enum { dskFulErr = -34, vLckdErr = -46, fBsyErr = -47, opWrErr = -49, wPrErr = -44, permErr = -54, dirNFErr = -120, badMovErr = -122,
	typeApplSignature = 1, kAENoReply = 1, kAEDefaultTimeout = -1, checkBoxProc = 1 };
#define pascal
#define true 1
#define false 0
enum { noErr = 0, fnfErr = -43, dupFNErr = -48, ioErr = -36, eofErr = -39, memFullErr = -108, fsRdPerm = 1, fsRdWrPerm = 3, bold = 1,
	everyEvent = -1, mouseDown = 1, keyDown = 3, autoKey = 5, updateEvt = 6, activateEvt = 8, kHighLevelEvent = 23, inMenuBar = 1, inSysWindow,
	inContent, inDrag, inGrow, inGoAway, cmdKey = 256, noGrowDocProc = 4, pushButProc = 0, scrollBarProc = 16 };
typedef struct { GrafPtr thePort; struct { Rect bounds; } screenBits; } QDG;
extern QDG qd;
MenuHandle NewMenu(short, const void *); ControlHandle NewControl(); WindowPtr NewCWindow(), FrontWindow(); MenuHandle GetMenuHandle(short);
CursHandle GetCursor(short); void *NewAEEventHandlerUPP(void *), *NewControlActionProc(void *);
Ptr NewPtr(long), NewPtrClear(long); void DisposePtr(Ptr);
OSErr PBGetCatInfoSync(CInfoPBRec *), PBSetCatInfoSync(CInfoPBRec *), PBCatMoveSync(CMovePBRec *), PBHGetVInfoSync(HParamBlockRec *);
OSErr HOpen(short, long, ConstStr255Param, char, short *), HOpenRF(short, long, ConstStr255Param, char, short *), FSClose(short);
OSErr SetFPos(short, short, long), FSRead(short, long *, void *), FSWrite(short, long *, const void *), FlushVol(const void *, short);
OSErr HCreate(short, long, ConstStr255Param, OSType, OSType), HDelete(short, long, ConstStr255Param), HRename(short, long, ConstStr255Param, ConstStr255Param);
OSErr FindFolder(short, OSType, Boolean, short *, long *), Gestalt(OSType, long *);
OSErr PBDirCreateSync(HParamBlockRec *), PBGetFCBInfoSync(FCBPBRec *); short CurResFile(); void StringToNum(ConstStr255Param, long *);
Boolean EqualString(ConstStr255Param, ConstStr255Param, Boolean, Boolean); long GetScriptManagerVariable(short); void NumToString(long, StringPtr);
#define BlockMoveData(a, b, n) memmove(b, a, n)
#endif
