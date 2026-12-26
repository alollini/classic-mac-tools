/* ot_pont.c - Open Transport pour l'émulateur d'essai (Executor n'en a pas).
 *
 * L'application complète, avec le vrai nav_net.c, le vrai Certainly et le vrai
 * BearSSL compilés pour PowerPC, parle ainsi à de vrais serveurs : chaque liaison
 * passe par des fichiers du dossier « pont », à côté de l'application, que
 * tests/hote/pont.py relie à des sockets.
 *
 * Aussi strict que le vrai : rien ne marche sans InitOpenTransport() (erreur
 * -3211, comme sous Mac OS 9.0.4 : c'est ce qui manquait à la b1), envois
 * partiels, tampon plein (kOTFlowErr), et événements remis par le notificateur. */
#include <Files.h>
#include <Processes.h>
#include <Events.h>
#include <OpenTransport.h>
#include <OpenTransportProviders.h>
#include <string.h>
#include <stdlib.h>
#include "ot_transport.h"

#define PONTS 24
typedef struct {
    int   genre;                         /* 0 libre, 1 liaison TCP, 2 service de noms */
    OTNotifyUPP proc; void *ctx;
    long  no, lu;
    short in, out;
    char  etat;                          /* '-' rien, '.' demandée, 'C' reliée, 'F' fin du serveur, 'E' échec */
    int   signale, finie, accuse;        /* T_DATA annoncé ; T_ORDREL annoncé ; OTRcvOrderlyDisconnect appelé */
    OTEventCode ev; void *cookie; OTResult res;      /* événement à remettre au prochain tour */
} Pont;
static Pont g[PONTS];
static char noms[200][200]; static int nnoms;
static int init_fait; static long numero, compte;
static short vol; static long dossier;
long pont_ouvertures = 0;

static OSErr spec(long no, const char *ext, FSSpec *fs)
{
    unsigned char t[32]; char c[12]; int k = 0, n = 1;
    t[1] = 'c'; do { c[k++] = (char)('0' + no % 10); no /= 10; } while (no); while (k) t[++n] = (unsigned char)c[--k];
    while (*ext) t[++n] = (unsigned char)*ext++;
    t[0] = (unsigned char)n;
    { OSErr e = FSMakeFSSpec(vol, dossier, t, fs); return e == fnfErr ? noErr : e; }
}
static void ecrire(long no, const char *ext, const char *s)
{
    FSSpec fs; short r; long n = (long)strlen(s);
    if (spec(no, ext, &fs)) return;
    FSpCreate(&fs, 'ttxt', 'TEXT', 0);
    if (!FSpOpenDF(&fs, fsRdWrPerm, &r)) { FSWrite(r, &n, s); FSClose(r); }
}
static char lire_etat(long no)
{
    FSSpec fs; short r; long n = 1; char c = 0;
    if (spec(no, ".eta", &fs) || FSpOpenDF(&fs, fsRdPerm, &r)) return 0;
    if (FSRead(r, &n, &c) && n != 1) c = 0;
    FSClose(r);
    return c;
}
static long disponible(Pont *p) { long n = 0; if (p->in <= 0) { FSSpec fs; if (spec(p->no, ".in", &fs) || FSpOpenDF(&fs, fsRdPerm, &p->in)) { p->in = 0; return 0; } } GetEOF(p->in, &n); return n - p->lu; }

/* Un tour : remet les événements en attente (appelé avant chaque ot_transport_pump) */
static void tour(void)
{
    static unsigned long t0;
    int k, voir = TickCount() != t0;
    t0 = TickCount();
    for (k = 0; k < PONTS; k++) {
        Pont *p = &g[k];
        if (!p->genre || !p->proc) continue;
        if (p->ev) { OTEventCode e = p->ev; p->ev = 0; p->proc(p->ctx, e, p->res, p->cookie); continue; }
        if (p->genre != 1 || !voir) continue;
        if (p->etat == '.') {
            char c = lire_etat(p->no);
            if (c == 'C' || c == 'F') { p->etat = 'C'; p->proc(p->ctx, T_CONNECT, noErr, NULL); }
            else if (c == 'E') { p->etat = 'E'; p->proc(p->ctx, T_DISCONNECT, kECONNREFUSEDErr, NULL); }
        } else if (p->etat == 'C') {
            if (!p->signale && disponible(p) > 0) { p->signale = 1; p->proc(p->ctx, T_DATA, 0, NULL); }
            if (!p->finie && lire_etat(p->no) == 'F') { p->finie = 1; p->proc(p->ctx, T_ORDREL, 0, NULL); }
        }
    }
}
#undef ot_transport_pump
OTTransportState ot_transport_pump_vrai(OTTransport *t);
OTTransportState ot_transport_pump(OTTransport *t) { tour(); return ot_transport_pump_vrai(t); }

pascal OSStatus InitOpenTransport(void)
{
    ProcessSerialNumber psn = { 0, kCurrentProcess }; ProcessInfoRec i; FSSpec a, fs; CInfoPBRec pb;
    memset(&a, 0, sizeof a);                              /* Executor ne remplit pas processAppSpec : 0, 0 = le dossier de l'application */
    memset(&i, 0, sizeof i); i.processInfoLength = sizeof i; i.processAppSpec = &a;
    if (GetProcessInformation(&psn, &i)) return -1;
    vol = a.vRefNum;
    { OSErr e = FSMakeFSSpec(a.vRefNum, a.parID, (ConstStr255Param)"\ppont", &fs); if (e) return e; }
    memset(&pb, 0, sizeof pb); pb.dirInfo.ioNamePtr = fs.name; pb.dirInfo.ioVRefNum = fs.vRefNum; pb.dirInfo.ioDrDirID = fs.parID;
    if (PBGetCatInfoSync(&pb)) return -1;
    dossier = pb.dirInfo.ioDrDirID; init_fait = 1;
    return noErr;
}
pascal void CloseOpenTransport(void) { init_fait = 0; }

static Pont *neuf(int genre, OSStatus *e)
{
    int k;
    *e = kOTOutOfMemoryErr;
    if (!init_fait) return NULL;
    for (k = 0; k < PONTS && g[k].genre; k++) ;
    if (k == PONTS) return NULL;
    memset(&g[k], 0, sizeof g[k]); g[k].genre = genre; g[k].etat = '-'; *e = noErr;
    return &g[k];
}
pascal OTConfigurationRef OTCreateConfiguration(const char *p) { (void)p; return (OTConfigurationRef)1; }
pascal EndpointRef OTOpenEndpoint(OTConfigurationRef c, OTOpenFlags f, TEndpointInfo *i, OSStatus *e) { (void)c; (void)f; (void)i; return (EndpointRef)neuf(1, e); }
pascal InetSvcRef OTOpenInternetServices(OTConfigurationRef c, OTOpenFlags f, OSStatus *e) { (void)c; (void)f; return (InetSvcRef)neuf(2, e); }
pascal OSStatus OTInstallNotifier(ProviderRef r, OTNotifyUPP p, void *c) { Pont *q = (Pont *)r; q->proc = p; q->ctx = c; return noErr; }
pascal OSStatus OTSetAsynchronous(ProviderRef r) { (void)r; return noErr; }
pascal OSStatus OTSetNonBlocking(ProviderRef r) { (void)r; return noErr; }
pascal OSStatus OTBind(EndpointRef r, TBind *a, TBind *b) { (void)r; (void)a; (void)b; return noErr; }
pascal void OTInitInetAddress(InetAddress *a, InetPort p, InetHost h) { memset(a, 0, sizeof *a); a->fAddressType = AF_INET; a->fPort = p; a->fHost = h; }
void OTMemzero(void *d, OTByteCount n) { memset(d, 0, n); }
void OTGetTimeStamp(OTTimeStamp *t) { t->hi = TickCount(); t->lo = (UInt32)(++compte * 2654435761UL) ^ (UInt32)rand(); }
pascal OSStatus OTInetGetInterfaceInfo(InetInterfaceInfo *i, SInt32 v) { (void)v; memset(i, 0, sizeof *i); if (!init_fait) return kOTOutOfMemoryErr; i->fAddress = 0x0A000002; i->fDefaultGatewayAddr = 0x0A000001; i->fDNSAddr = 0x0A000001; return noErr; }

pascal OSStatus OTInetStringToAddress(InetSvcRef r, char *nom, InetHostInfo *h)
{
    Pont *p = (Pont *)r; int k;
    for (k = 0; k < nnoms && strcmp(noms[k], nom); k++) ;
    if (k == nnoms) { if (nnoms == 200) nnoms = k = 0; strncpy(noms[k], nom, 199); nnoms = k + 1; }
    memset(h, 0, sizeof *h); h->addrs[0] = 0x0B000000UL + (UInt32)k;
    p->ev = T_DNRSTRINGTOADDRCOMPLETE; p->res = strstr(nom, "n-existe-pas") ? kOTBadNameErr : noErr; p->cookie = h;
    return noErr;
}
pascal OSStatus OTConnect(EndpointRef r, TCall *c, TCall *d)
{
    Pont *p = (Pont *)r; InetAddress *a = (InetAddress *)c->addr.buf; char t[230], n[8]; int k = 0, m; unsigned v = a->fPort; FSSpec fs;
    (void)d;
    p->no = ++numero; pont_ouvertures++;
    ecrire(p->no, ".in", "");
    if (spec(p->no, ".out", &fs)) return ioErr;
    FSpCreate(&fs, 'ttxt', 'TEXT', 0);
    if (FSpOpenDF(&fs, fsRdWrPerm, &p->out)) return ioErr;
    strcpy(t, noms[(a->fHost - 0x0B000000UL) % 200]); strcat(t, " "); do { n[k++] = (char)('0' + v % 10); v /= 10; } while (v); m = (int)strlen(t); while (k) t[m++] = n[--k]; t[m] = '\n'; t[m + 1] = 0;
    ecrire(p->no, ".req", t);
    p->etat = '.';
    return kOTNoDataErr;
}
pascal OSStatus OTRcvConnect(EndpointRef r, TCall *c) { (void)r; (void)c; return noErr; }
pascal OTResult OTSnd(EndpointRef r, void *b, OTByteCount n, OTFlags f)
{
    Pont *p = (Pont *)r; long k = (long)n;
    (void)f;
    if (p->etat != 'C') return kOTOutStateErr;
    if (p->finie && !p->accuse) return kOTLookErr;
    if (rand() % 12 == 0) return kOTFlowErr;
    if (rand() % 5 == 0 && k > 10) k = k / 2 + 1;
    return FSWrite(p->out, &k, b) ? kENETDOWNErr : (OTResult)k;
}
pascal OTResult OTRcv(EndpointRef r, void *b, OTByteCount n, OTFlags *f)
{
    Pont *p = (Pont *)r; long d = disponible(p), k = (long)n;
    if (f) *f = 0;
    if (d <= 0) { p->signale = 0; return p->finie ? (p->accuse ? kOTOutStateErr : kOTLookErr) : kOTNoDataErr; }
    if (k > d) k = d;
    if (k > 1460) k = 1460;                                /* un segment à la fois, comme sur un vrai réseau */
    SetFPos(p->in, fsFromStart, p->lu);
    FSRead(p->in, &k, b); p->lu += k;
    return (OTResult)k;
}
pascal OSStatus OTSndOrderlyDisconnect(EndpointRef r) { Pont *p = (Pont *)r; ecrire(p->no, ".fin", "f"); return noErr; }
pascal OSStatus OTRcvOrderlyDisconnect(EndpointRef r) { ((Pont *)r)->accuse = 1; return noErr; }
pascal OSStatus OTCloseProvider(ProviderRef r)
{
    Pont *p = (Pont *)r;
    if (p->genre == 1 && p->no) { ecrire(p->no, ".clo", "c"); if (p->in > 0) FSClose(p->in); if (p->out > 0) FSClose(p->out); }
    memset(p, 0, sizeof *p);
    return noErr;
}
