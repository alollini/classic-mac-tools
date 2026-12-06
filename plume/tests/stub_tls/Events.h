/* stub d'essai : l'horloge du Mac (1/60 s), avancée par l'essai */
#ifndef STUB_TLS_EVENTS
#define STUB_TLS_EVENTS
#include <stdint.h>
extern uint32_t essai_ticks;
static inline uint32_t TickCount(void) { return essai_ticks; }
#endif
