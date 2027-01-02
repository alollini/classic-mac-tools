/* OpenTransport.h - ce que nos programmes emploient d'Open Transport, et rien de plus.
 * SPDX-License-Identifier: MIT - écrit ici (31 déc. 2026) d'après « Inside Macintosh: Networking with Open Transport »
 * et la norme XTI (X/Open) dont Open Transport suit les noms, les nombres et les structures. Rien n'est copié des
 * Universal Interfaces d'Apple. Avec ce fichier et commun/ot_libre.c, Plume et PlumeWeb se compilent sans elles. */
#ifndef OT_LIBRE_H
#define OT_LIBRE_H
#include "manque.h"

typedef SInt32 OTResult, OTReason, OTSequence;
typedef UInt32 OTFlags, OTEventCode, OTOpenFlags, OTQLen;
typedef struct TEndpoint *EndpointRef;
typedef struct TProvider *ProviderRef;
typedef struct TInetSvc *InetSvcRef;
typedef struct OTConfiguration *OTConfigurationRef;
typedef struct TEndpointInfo TEndpointInfo;          /* jamais regardé : on passe NULL */
typedef pascal void (*OTNotifyProcPtr)(void *ctx, OTEventCode quoi, OTResult r, void *cookie);
typedef OTNotifyProcPtr OTNotifyUPP;                 /* PowerPC : un pointeur suffit */
typedef UnsignedWide OTTimeStamp;

typedef struct { UInt32 maxlen, len; UInt8 *buf; } TNetbuf;
typedef struct { TNetbuf addr; OTQLen qlen; } TBind;
typedef struct { TNetbuf addr, opt, udata; OTSequence sequence; } TCall;

typedef UInt32 InetHost;
typedef UInt16 InetPort;
typedef char InetDomainName[256];
typedef struct { UInt16 fAddressType; InetPort fPort; InetHost fHost; UInt8 fUnused[8]; } InetAddress;
typedef struct { InetDomainName name; InetHost addrs[10]; } InetHostInfo;
typedef struct {
    InetHost fAddress, fNetmask, fBroadcastAddr, fDefaultGatewayAddr, fDNSAddr;
    UInt16 fVersion, fHWAddrLen; UInt8 *fHWAddr; UInt32 fIfMTU; UInt8 *fReservedPtrs[2];
    InetDomainName fDomainName; UInt32 fIPSecondaryCount; UInt8 fReserved[252];
} InetInterfaceInfo;

enum { T_LISTEN = 1, T_CONNECT = 2, T_DATA = 4, T_EXDATA = 8, T_DISCONNECT = 0x10, T_ERROR = 0x20, T_ORDREL = 0x80, T_GODATA = 0x100,
       T_DNRSTRINGTOADDRCOMPLETE = 0x10000001, T_BINDCOMPLETE = 0x20000001, T_OPENCOMPLETE = 0x20000007 };
/* Erreurs : -3150 et la suite, les TXXXX de XTI dans l'ordre ; -3200 et la suite, les EXXXX d'Unix */
enum { kOTNoError = 0, kOTOutStateErr = -3155, kOTLookErr = -3158, kOTFlowErr = -3161, kOTNoDataErr = -3162, kOTBadNameErr = -3170,
       kEAGAINErr = -3234, kOTOutOfMemoryErr = -3211, kETIMEDOUTErr = -3259, kECONNREFUSEDErr = -3260 };
#define kDefaultInternetServicesPath ((OTConfigurationRef)-3L)
#define kDefaultInetInterface (-1)
#define kInvalidEndpointRef ((EndpointRef)0)
#define kInvalidProviderRef ((ProviderRef)0)

/* Dans ot_libre.c */
OSStatus InitOpenTransport(void);
void CloseOpenTransport(void);
EndpointRef OTOpenEndpoint(OTConfigurationRef c, OTOpenFlags f, TEndpointInfo *i, OSStatus *e);
InetSvcRef OTOpenInternetServices(OTConfigurationRef c, OTOpenFlags f, OSStatus *e);
OSStatus OTCloseProvider(void *p);
/* Dans OpenTransportLib */
OTConfigurationRef OTCreateConfiguration(const char *nom);
OSStatus OTInstallNotifier(void *p, OTNotifyProcPtr f, void *ctx);
OSStatus OTSetAsynchronous(void *p);
OSStatus OTSetSynchronous(void *p);
OSStatus OTSetNonBlocking(void *p);
OSStatus OTBind(EndpointRef e, TBind *demande, TBind *rendu);
OSStatus OTConnect(EndpointRef e, TCall *a, TCall *r);
OSStatus OTRcvConnect(EndpointRef e, TCall *a);
OSStatus OTRcvDisconnect(EndpointRef e, void *d);
OSStatus OTRcvOrderlyDisconnect(EndpointRef e);
OSStatus OTSndOrderlyDisconnect(EndpointRef e);
OTResult OTSnd(EndpointRef e, void *b, UInt32 n, OTFlags f);
OTResult OTRcv(EndpointRef e, void *b, UInt32 n, OTFlags *f);
OTResult OTLook(EndpointRef e);
void OTMemzero(void *p, UInt32 n);
void OTGetTimeStamp(OTTimeStamp *t);
/* Dans OpenTptInternetLib */
void OTInitInetAddress(InetAddress *a, InetPort port, InetHost h);
OSStatus OTInetStringToAddress(InetSvcRef s, char *nom, InetHostInfo *h);
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *i, SInt32 lequel);
#endif
