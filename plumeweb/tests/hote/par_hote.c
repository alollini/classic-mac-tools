/* par_hote.c - PlumeWeb sous Linux, relié au vrai module hote_web par la porte 'SSSh' :
 * nav_net.c, nav_page.c et ../commun/reseau.c tels quels. Ni Certainly ni Open Transport
 * ne doivent servir : les appeler arrête l'essai. Voir compiler_par_hote.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "certainly.h"
#include "ot_transport.h"
#include "reseau.h"

static void interdit(const char *q) { fprintf(stderr, "ÉCHEC : %s appelé alors que l'hôte est là\n", q); exit(1); }
unsigned long TickCount(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 60 + t.tv_nsec / 16666667); }
unsigned long nav_ticks(void) { return TickCount(); }
void journal(const char *s) { fprintf(stderr, "  journal : %s\n", s); }
void journal_n(const char *s, long n) { fprintf(stderr, "  journal : %s %ld\n", s, n); }
void journal_detail(const char *s, long n) { (void)s; (void)n; }
void journal_detail_effacer(void) { }
void journal_detail_ecrire(void) { }
unsigned long journal_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long)(t.tv_sec * 1000000 + t.tv_nsec / 1000); }
int hote_ouvertures = 0;

OSStatus InitOpenTransport(void) { interdit("InitOpenTransport"); return 0; }
void CloseOpenTransport(void) { }
void (*MacTLS_Trace)(const char *, long);
MacTLS_Error MacTLS_Init(void) { interdit("MacTLS_Init"); return kMacTLS_OK; }
void MacTLS_Shutdown(void) { }
MacTLS_Context *MacTLS_Create(const char *h, uint16_t p) { (void)h; (void)p; interdit("MacTLS_Create"); return NULL; }
void MacTLS_ForceTLS12(MacTLS_Context *c) { (void)c; }
MacTLS_State MacTLS_Pump(MacTLS_Context *c) { (void)c; return kMacTLS_Error; }
int MacTLS_Write(MacTLS_Context *c, const void *d, size_t n) { (void)c; (void)d; (void)n; return -1; }
int MacTLS_Read(MacTLS_Context *c, void *b, size_t n) { (void)c; (void)b; (void)n; return -1; }
void MacTLS_Close(MacTLS_Context *c) { (void)c; }
MacTLS_Error MacTLS_GetError(const MacTLS_Context *c) { (void)c; return kMacTLS_OK; }
OSStatus MacTLS_GetOTError(const MacTLS_Context *c) { (void)c; return 0; }
int MacTLS_GetBearSSLError(const MacTLS_Context *c) { (void)c; return 0; }
void MacTLS_ForgetSession(void) { }
OTTransport *ot_transport_create(const char *h, uint16_t p) { (void)h; (void)p; interdit("ot_transport_create"); return NULL; }
OTTransportState ot_transport_pump(OTTransport *t) { return t->state; }
int ot_transport_send(OTTransport *t, const void *d, size_t n) { (void)t; (void)d; (void)n; return -1; }
int ot_transport_recv(OTTransport *t, void *b, size_t n) { (void)t; (void)b; (void)n; return -1; }
void ot_transport_close(OTTransport *t) { (void)t; }
void ot_transport_destroy(OTTransport *t) { (void)t; }
