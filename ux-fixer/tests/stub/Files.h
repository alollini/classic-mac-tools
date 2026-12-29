#ifndef STUB_FILES_H
#define STUB_FILES_H
#include "MacTypes.h"
typedef struct { short vRefNum; long parID; Str63 name; } FSSpec;
OSErr FSMakeFSSpec(short v, long d, ConstStr255Param n, FSSpec *f);
OSErr FSpOpenDF(const FSSpec *f, signed char perm, short *ref);
OSErr FSpCreate(const FSSpec *f, OSType cre, OSType typ, short script);
OSErr FSRead(short ref, long *n, void *b);
OSErr FSWrite(short ref, long *n, const void *b);
OSErr FSClose(short ref);
OSErr FSpRename(const FSSpec *f, ConstStr255Param n);
OSErr SetEOF(short ref, long eof);
#endif
