/* cv_mem_mac.h - mémoire libre pour les gros blocs (voir cv_mem_mac.c) */
#ifndef CV_MEM_MAC_H
#define CV_MEM_MAC_H

/* Ko disponibles pour les gros blocs : partition (moins la réserve)
 * plus mémoire temporaire libre (moins 2 Mo laissés au système). */
unsigned long cv_mem_libre_ko(void);

#endif
