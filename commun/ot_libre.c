/* ot_libre.c - ouvrir et fermer Open Transport sans les bouts de code qu'Apple fournissait pour cela.
 * SPDX-License-Identifier: MIT - Copyright (c) 2026 alollini (Espace Lollini), avec Claude.
 *
 * Open Transport tient une fiche par programme, pour tout refermer s'il meurt. Les fonctions qu'exporte
 * OpenTransportLib (« ...Priv ») la demandent en plus ; Apple cachait cela dans deux fichiers objets à lier
 * (OpenTransportAppPPC.o, OpenTptInetPPC.o), non redistribuables. Ici, la même chose, écrite par nous : la forme de la
 * fiche a été relevée dans les appels que faisait notre PlumeWeb b6.
 * Une application PowerPC seulement ; avec les Universal Interfaces, ce fichier est vide. */
#include <Gestalt.h>
#include <OpenTransport.h>
#ifdef OT_LIBRE_H
#include <MixedMode.h>

typedef struct { long suite[2]; long *place1, *place2; UniversalProcPtr sortie; long reserve[3]; Boolean garde; } Fiche;   /* 36 octets */
OSStatus InitOpenTransportPriv(OTFlags quoi, Fiche *f);
void CloseOpenTransportPriv(Fiche *f);
void OTExitPatchPriv(Fiche *f);
EndpointRef OTOpenEndpointPriv(OTConfigurationRef c, OTOpenFlags o, TEndpointInfo *i, OSStatus *e, Fiche *f);
InetSvcRef OTOpenInternetServicesPriv(OTConfigurationRef c, OTOpenFlags o, OSStatus *e, Fiche *f);
OSStatus OTCloseProviderPriv(void *p, Fiche *f);

static Fiche fiche;
static long place1, place2;                      /* Open Transport y range ce qu'il remplace (ExitToShell) */
static long Sortie(void) { OTExitPatchPriv(&fiche); return 0; }    /* le programme quitte, même mal : tout est refermé */

OSStatus InitOpenTransport(void)
{
    long r;
    if (Gestalt('otan', &r) != noErr || !(r & 1)) return -3201;    /* pas d'Open Transport sur ce Mac */
    if (!fiche.sortie) fiche.sortie = NewRoutineDescriptor((ProcPtr)Sortie, 0x3000, kPowerPCISA);
    if (!fiche.sortie) return memFullErr;
    fiche.place1 = &place1; fiche.place2 = &place2; fiche.garde = true;
    return InitOpenTransportPriv(3, &fiche);     /* 3 : pour une application */
}
void CloseOpenTransport(void) { CloseOpenTransportPriv(&fiche); }
EndpointRef OTOpenEndpoint(OTConfigurationRef c, OTOpenFlags o, TEndpointInfo *i, OSStatus *e) { return OTOpenEndpointPriv(c, o, i, e, &fiche); }
InetSvcRef OTOpenInternetServices(OTConfigurationRef c, OTOpenFlags o, OSStatus *e) { return OTOpenInternetServicesPriv(c, o, e, &fiche); }
OSStatus OTCloseProvider(void *p) { return OTCloseProviderPriv(p, &fiche); }
#endif
