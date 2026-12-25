#ifndef HOTE_GESTALT_H
#define HOTE_GESTALT_H
#include "Events.h"
enum { gestaltMacOSCompatibilityBoxAttr = 1, gestaltMacOSCompatibilityBoxPresent = 0 };
#ifdef PAR_HOTE                          /* la porte de ShapeShiftShaver (compiler_par_hote.sh) */
extern long porte_essai(long, long, long, long, long);
static inline OSErr Gestalt(long s, long *r) { *r = s == 0x53535368L ? (long)porte_essai : 0; return *r ? 0 : -1; }
#else
static inline OSErr Gestalt(long s, long *r) { (void)s; *r = 0; return -1; }
#endif
#endif
