/* Simulation Linux du Memory Manager pour tester cv_mem_mac.c :
 * mémoire temporaire limitée à TEMP_MAX, partition à PART_MAX. */
#include <stdlib.h>
#include <malloc.h>
#include <stddef.h>
typedef long Size; typedef short OSErr; typedef char *Ptr; typedef Ptr *Handle;
enum { noErr = 0, memFullErr = -108 };
extern long sim_temp_utilise, sim_temp_max, sim_handles_vivants, sim_temp_refus, sim_maxblock;
static inline Handle TempNewHandle(Size n, OSErr *e) {
    Handle h; if (sim_temp_utilise + n > sim_temp_max) { *e = memFullErr; sim_temp_refus++; return 0; }
    h = malloc(sizeof(Ptr) + sizeof(Size)); *h = malloc(n); *(Size *)(h + 1) = n;
    sim_temp_utilise += n; sim_handles_vivants++; *e = noErr; return h; }
static inline void HLock(Handle h) { (void)h; }
static inline void DisposeHandle(Handle h) { sim_temp_utilise -= *(Size *)(h + 1); sim_handles_vivants--; free(*h); free(h); }
static inline Size GetHandleSize(Handle h) { return *(Size *)(h + 1); }
static inline Size GetPtrSize(Ptr p) { return (Size)malloc_usable_size(p); }
static inline long MaxBlock(void) { return sim_maxblock; }
static inline long TempFreeMem(void) { return sim_temp_max - sim_temp_utilise; }
