/* stub de test : ouvrir et fermer Open Transport (commun/reseau.c) */
#ifndef STUB_OT
#define STUB_OT
#ifndef STUB_OSSTATUS
#define STUB_OSSTATUS
typedef long OSStatus;
#endif
OSStatus InitOpenTransport(void);
void CloseOpenTransport(void);
#endif
