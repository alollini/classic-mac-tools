#ifndef STUB_CERTAINLY
#define STUB_CERTAINLY
#include <stddef.h>
#include <stdint.h>
typedef struct MacTLS_Context MacTLS_Context;
typedef enum { kMacTLS_Idle, kMacTLS_Connecting, kMacTLS_Handshaking, kMacTLS_Connected,
               kMacTLS_Closing, kMacTLS_Closed, kMacTLS_Error } MacTLS_State;
typedef enum { kMacTLS_OK = 0, kMacTLS_ErrMemory, kMacTLS_ErrDNS, kMacTLS_ErrConnect,
               kMacTLS_ErrHandshake, kMacTLS_ErrCertificate, kMacTLS_ErrRead, kMacTLS_ErrWrite,
               kMacTLS_ErrClosed, kMacTLS_ErrOT } MacTLS_Error;
MacTLS_Error MacTLS_Init(void);
void MacTLS_Shutdown(void);
extern void (*MacTLS_Trace)(const char *msg, long n);
MacTLS_Context *MacTLS_Create(const char *host, uint16_t port);
MacTLS_State MacTLS_Pump(MacTLS_Context *ctx);
void MacTLS_Close(MacTLS_Context *ctx);
int MacTLS_Write(MacTLS_Context *ctx, const void *data, size_t len);
int MacTLS_Read(MacTLS_Context *ctx, void *buf, size_t len);
MacTLS_State MacTLS_GetState(const MacTLS_Context *ctx);
MacTLS_Error MacTLS_GetError(const MacTLS_Context *ctx);
#endif
#ifndef STUB_CERTAINLY2
#define STUB_CERTAINLY2
#ifndef STUB_OSSTATUS
#define STUB_OSSTATUS
typedef long OSStatus;
#endif
OSStatus MacTLS_GetOTError(const MacTLS_Context *ctx);
int MacTLS_GetBearSSLError(const MacTLS_Context *ctx);
void MacTLS_ForgetSession(void);
void MacTLS_ForceTLS12(MacTLS_Context *ctx);
int MacTLS_Resumed(const MacTLS_Context *ctx);
#endif
