/* stub d'essai */
#ifndef STUB_TLS_MEMORY
#define STUB_TLS_MEMORY
#include <stdlib.h>
typedef char *Ptr;
static inline Ptr NewPtrClear(long n) { return (Ptr)calloc(1, (size_t)n); }
static inline void DisposePtr(Ptr p) { free(p); }
#endif
