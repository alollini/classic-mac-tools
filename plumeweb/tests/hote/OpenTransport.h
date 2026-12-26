#ifndef HOTE_OT_H
#define HOTE_OT_H
#include "Events.h"
typedef struct { unsigned long fAddress, fDefaultGatewayAddr, fDNSAddr; } InetInterfaceInfo;
#define kDefaultInetInterface 0
enum { kOTNoDataErr = -3162, kOTBadNameErr = -3170 };
static inline OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *i, int k) { (void)k; i->fAddress = 1; return 0; }
typedef void *EndpointRef;
OSStatus InitOpenTransport(void); void CloseOpenTransport(void);
#endif
