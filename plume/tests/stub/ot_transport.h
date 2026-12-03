/* stub de test : la couche TCP de Certainly (http:// en clair) */
#ifndef STUB_OT_TRANSPORT
#define STUB_OT_TRANSPORT
#include <stddef.h>
typedef enum { kOTTransport_Idle, kOTTransport_ResolvingDNS, kOTTransport_Connecting, kOTTransport_Connected,
               kOTTransport_Closing, kOTTransport_Closed, kOTTransport_Error } OTTransportState;
typedef struct { OTTransportState state; long lastError; int port; } OTTransport;
OTTransport *ot_transport_create(const char *host, unsigned short port);
OTTransportState ot_transport_pump(OTTransport *t);
int ot_transport_send(OTTransport *t, const void *buf, size_t len);
int ot_transport_recv(OTTransport *t, void *buf, size_t len);
void ot_transport_close(OTTransport *t);
void ot_transport_destroy(OTTransport *t);
#endif
