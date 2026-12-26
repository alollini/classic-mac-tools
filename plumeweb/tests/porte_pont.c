/* porte_pont.c - la porte 'SSSh' dans l'émulateur d'essai (Executor n'est pas
 * ShapeShiftShaver) : l'application PowerPC telle quelle appelle cette fonction, qui
 * passe chaque appel par un fichier du dossier « pont » à tests/hote/porte.c, un
 * programme Linux où tourne le vrai module ../commun/hote_web. La fiche revient en octets,
 * comme le module l'écrit dans la mémoire du Mac : c'est le G4 qui la lit. */
#include <Files.h>
#include <Gestalt.h>
#include <Processes.h>
#include <Events.h>
#include <string.h>
#include <stdlib.h>
#include "hote_web/contrat.h"

#undef Gestalt
static short vol; static long dossier; static long numero;

static OSErr spec(long no, char ext, FSSpec *fs)
{
    unsigned char t[20]; char c[12]; int k = 0, n = 1;
    t[1] = 'p'; do { c[k++] = (char)('0' + no % 10); no /= 10; } while (no); while (k) t[++n] = (unsigned char)c[--k];
    t[++n] = '.'; t[++n] = (unsigned char)ext; t[0] = (unsigned char)n;
    { OSErr e = FSMakeFSSpec(vol, dossier, t, fs); return e == fnfErr ? noErr : e; }
}
static long lecture(short r, void *p, long n) { long k = n; FSRead(r, &k, p); return k; }

static long porte(long op, long a, long b, long c, long d)
{
    long q[8], r[2], k, n1 = 0, n2 = 0, n3 = 0;
    short f; FSSpec fs, fin; OSErr e;
    if (op == HW_OUVRE) { n1 = (long)strlen((char *)a) + 1; n2 = b ? (long)strlen((char *)b) + 1 : 0; n3 = c ? d : 0; }
    q[0] = op; q[1] = a; q[2] = b; q[3] = c; q[4] = d; q[5] = n1; q[6] = n2; q[7] = n3;
    if (op == HW_OUVRE) q[1] = q[2] = q[3] = 0;
    numero++;
    if (spec(numero, 't', &fs)) return HW_E_AUTRE;
    FSpCreate(&fs, 'ttxt', 'TEXT', 0);
    if (FSpOpenDF(&fs, fsRdWrPerm, &f)) return HW_E_AUTRE;
    k = sizeof q; FSWrite(f, &k, q);
    if (n1) { k = n1; FSWrite(f, &k, (void *)a); }
    if (n2) { k = n2; FSWrite(f, &k, (void *)b); }
    if (n3) { k = n3; FSWrite(f, &k, (void *)c); }
    FSClose(f);
    spec(numero, 'q', &fin); FSpRename(&fs, fin.name);
    spec(numero, 'r', &fs);
    { unsigned long t0 = TickCount(); while ((e = FSpOpenDF(&fs, fsRdPerm, &f)) != noErr) if (TickCount() - t0 > 1200) return HW_E_AUTRE; }
    lecture(f, r, 8);                                             /* résultat, octets qui suivent */
    if (r[1] > 0 && b) lecture(f, (void *)b, r[1]);
    FSClose(f); FSpDelete(&fs);
    return r[0];
}

OSErr gestalt_essai(OSType s, long *v)
{
    ProcessSerialNumber psn = { 0, kCurrentProcess }; ProcessInfoRec i; FSSpec a, fs; CInfoPBRec pb;
    if (s != HW_GESTALT) return Gestalt(s, v);
    memset(&a, 0, sizeof a); memset(&i, 0, sizeof i); i.processInfoLength = sizeof i; i.processAppSpec = &a;
    if (GetProcessInformation(&psn, &i) || FSMakeFSSpec(a.vRefNum, a.parID, (ConstStr255Param)"\ppont", &fs)) return -1;
    memset(&pb, 0, sizeof pb); pb.dirInfo.ioNamePtr = fs.name; pb.dirInfo.ioVRefNum = fs.vRefNum; pb.dirInfo.ioDrDirID = fs.parID;
    if (PBGetCatInfoSync(&pb)) return -1;
    vol = a.vRefNum; dossier = pb.dirInfo.ioDrDirID;
    *v = (long)porte;
    return noErr;
}
