#ifndef HOTE_MEMORY_H
#define HOTE_MEMORY_H
#include <stdlib.h>
typedef char *Ptr;
static inline Ptr NewPtrClear(long n) { return (Ptr)calloc(1, (size_t)n); }
static inline void DisposePtr(Ptr p) { free(p); }
#endif
