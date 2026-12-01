/* stub de test : la part d'Open Transport que lit requete.c */
#ifndef STUB_OTP
#define STUB_OTP
#ifndef STUB_OSSTATUS
#define STUB_OSSTATUS
typedef long OSStatus;
#endif
typedef unsigned long InetHost;
typedef struct { InetHost fAddress, fNetmask, fBroadcastAddr, fDefaultGatewayAddr, fDNSAddr; } InetInterfaceInfo;
enum { kDefaultInetInterface = -1 };
OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *info, long index);
#endif
