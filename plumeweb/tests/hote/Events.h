/* Entêtes de remplacement : le strict nécessaire pour compiler nav_net.c sous Linux */
#ifndef HOTE_EVENTS_H
#define HOTE_EVENTS_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef int32_t OSStatus; typedef int16_t OSErr;
enum { noErr = 0 };
unsigned long TickCount(void);
#endif
