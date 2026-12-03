/* Files.h simulé (essais hors Mac) : juste ce qu'utilise cv_icone_mac.c,
 * avec l'alignement 68k (2 octets) pour que hFileInfo et dirInfo se
 * recouvrent comme dans les vrais Universal Interfaces. */
#ifndef STUB_FILES_H
#define STUB_FILES_H
#include <stdint.h>
typedef int16_t OSErr; typedef unsigned char Boolean; enum { false = 0, true = 1 }; typedef unsigned char *StringPtr;
typedef unsigned char Str63[64]; typedef unsigned char Str255[256]; typedef uint32_t OSType;
enum { noErr = 0, memFullErr = -108, ioErr = -36, eofErr = -39, fnfErr = -43, wPrErr = -44, fLckdErr = -45,
       dskFulErr = -34, paramErr = -50, permErr = -54 };
enum { fsRdPerm = 1, fsRdWrPerm = 3, fsFromStart = 1 };
#pragma pack(push, 2)
typedef struct { OSType fdType, fdCreator; uint16_t fdFlags; int16_t v, h; int16_t fdFldr; } FInfo;
typedef struct { int16_t r[4]; uint16_t frFlags; int16_t v, h, frView; } DInfo;
#define TETE void *qLink; int16_t qType, ioTrap; void *ioCmdAddr, *ioCompletion; OSErr ioResult; \
    StringPtr ioNamePtr; int16_t ioVRefNum, ioFRefNum; int8_t ioFVersNum, filler1; int16_t ioFDirIndex; \
    int8_t ioFlAttrib, ioACUser;
typedef struct { TETE FInfo ioFlFndrInfo; int32_t ioDirID; uint16_t ioFlStBlk; int32_t ioFlLgLen, ioFlPyLen;
                 uint16_t ioFlRStBlk; int32_t ioFlRLgLen, ioFlRPyLen; uint32_t ioFlCrDat, ioFlMdDat; } HFileInfo;
typedef struct { TETE DInfo ioDrUsrWds; int32_t ioDrDirID; uint16_t ioDrNmFls; int16_t filler3[9];
                 uint32_t ioDrCrDat, ioDrMdDat; } DirInfo;
#pragma pack(pop)
typedef union { HFileInfo hFileInfo; DirInfo dirInfo; } CInfoPBRec;
typedef struct { int16_t vRefNum; int32_t parID; Str63 name; } FSSpec;
OSErr PBGetCatInfoSync(CInfoPBRec *pb);
OSErr PBSetCatInfoSync(CInfoPBRec *pb);
OSErr FSpOpenRF(const FSSpec *fs, int8_t perm, int16_t *ref);
OSErr FSRead(int16_t ref, long *n, void *p);
OSErr FSWrite(int16_t ref, long *n, const void *p);
OSErr SetFPos(int16_t ref, int16_t mode, long pos);
OSErr SetEOF(int16_t ref, long n);
OSErr FSClose(int16_t ref);
OSErr FlushVol(void *nom, int16_t vref);
#endif
