/* essai_mac.c - super_alias.c entier (vraie logique) sur un Mac simulé :
 * fichiers et ressources en mémoire, dialogue joué d'après une liste de
 * frappes et de clics, AppleShare factice. Sous AddressSanitizer.
 *   essai_mac <SuperAlias.rsrc> <superalias.pef> <dossier de sortie>
 * Écrit dans le dossier de sortie la clé et les fourches de l'icône créée,
 * que verifier_mac.py relit et déchiffre avec la bibliothèque cryptography. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include "sim_mac.h"

static int fautes;
#define VERIFIER(c) do { if (!(c)) { printf("ÉCHEC ligne %d : %s\n", __LINE__, #c); fautes++; } } while (0)

/* --- fichiers en mémoire ------------------------------------------------------ */
enum { APPLIS = 40, PREFS = 10, BUREAU = 20, TEMP = 30 };
typedef struct { int existe; int32_t dir; Str63 nom; FInfo fi; unsigned char *f[2]; long n[2]; } Fichier;
static Fichier F[32];
static struct { Fichier *f; int rf; long pos; int ouvert; } O[16];

static void P(unsigned char *d, const char *s) { d[0] = (unsigned char)strlen(s); memcpy(d + 1, s, d[0]); }
static int egal(const unsigned char *a, const unsigned char *b) { return a[0] == b[0] && !strncasecmp((const char *)a + 1, (const char *)b + 1, a[0]); }

static Fichier *trouver(int32_t dir, const unsigned char *nom)
{
    int i;
    for (i = 0; i < 32; i++) if (F[i].existe && F[i].dir == dir && egal(F[i].nom, nom)) return &F[i];
    return NULL;
}

static Fichier *nouveau(int32_t dir, const unsigned char *nom)
{
    int i;
    for (i = 0; i < 32 && F[i].existe; i++) ;
    memset(&F[i], 0, sizeof F[i]);
    F[i].existe = 1; F[i].dir = dir; memcpy(F[i].nom, nom, nom[0] + 1u);
    return &F[i];
}

static void poser_fourche(Fichier *f, int rf, const unsigned char *b, long n)
{
    free(f->f[rf]); f->f[rf] = malloc(n ? n : 1); memcpy(f->f[rf], b, n); f->n[rf] = n;
}

OSErr FindFolder(short v, OSType t, Boolean creer, short *vr, long *d)
{
    (void)v; (void)creer; *vr = -1;
    *d = t == kPreferencesFolderType ? PREFS : t == kDesktopFolderType ? BUREAU : TEMP;
    return noErr;
}
OSErr FSMakeFSSpec(short v, long d, ConstStr255Param nom, FSSpec *fs)
{
    fs->vRefNum = v; fs->parID = d; memcpy(fs->name, nom, nom[0] + 1u);
    return trouver(d, nom) ? noErr : fnfErr;
}
OSErr FSpCreate(FSSpec *fs, OSType c, OSType t, short s)
{
    Fichier *f;
    (void)s;
    if (trouver(fs->parID, fs->name)) return dupFNErr;
    f = nouveau(fs->parID, fs->name); f->fi.fdCreator = c; f->fi.fdType = t;
    return noErr;
}
static OSErr ouvrir(FSSpec *fs, int rf, short *ref)
{
    Fichier *f = trouver(fs->parID, fs->name);
    int k;
    if (!f) return fnfErr;
    for (k = 0; O[k].ouvert; k++) ;
    O[k].f = f; O[k].rf = rf; O[k].pos = 0; O[k].ouvert = 1; *ref = (short)(k + 1);
    return noErr;
}
OSErr FSpOpenDF(FSSpec *fs, char perm, short *ref) { (void)perm; return ouvrir(fs, 0, ref); }
OSErr FSRead(short ref, long *n, void *p)
{
    Fichier *f = O[ref - 1].f; int r = O[ref - 1].rf; long k = f->n[r] - O[ref - 1].pos;
    if (k > *n) k = *n;
    if (k < 0) k = 0;
    memcpy(p, f->f[r] + O[ref - 1].pos, k); O[ref - 1].pos += k;
    if (k < *n) { *n = k; return eofErr; }
    return noErr;
}
OSErr FSWrite(short ref, long *n, const void *p)
{
    Fichier *f = O[ref - 1].f; int r = O[ref - 1].rf; long fin = O[ref - 1].pos + *n;
    if (fin > f->n[r]) { f->f[r] = realloc(f->f[r], fin); f->n[r] = fin; }
    memcpy(f->f[r] + O[ref - 1].pos, p, *n); O[ref - 1].pos = fin;
    return noErr;
}
OSErr FSClose(short ref) { O[ref - 1].ouvert = 0; return noErr; }
OSErr GetEOF(short ref, long *n) { *n = O[ref - 1].f->n[O[ref - 1].rf]; return noErr; }
OSErr FSpDelete(FSSpec *fs)
{
    Fichier *f = trouver(fs->parID, fs->name);
    if (!f) return fnfErr;
    free(f->f[0]); free(f->f[1]); memset(f, 0, sizeof *f);
    return noErr;
}
OSErr FlushVol(void *n, short v) { (void)n; (void)v; return noErr; }
OSErr FSpGetFInfo(FSSpec *fs, FInfo *fi) { Fichier *f = trouver(fs->parID, fs->name); if (!f) return fnfErr; *fi = f->fi; return noErr; }
OSErr FSpSetFInfo(FSSpec *fs, FInfo *fi) { Fichier *f = trouver(fs->parID, fs->name); if (!f) return fnfErr; f->fi = *fi; return noErr; }
OSErr PBCatMoveSync(CMovePBRec *pb)
{
    Fichier *f = trouver(pb->ioDirID, pb->ioNamePtr);
    if (!f) return fnfErr;
    if (pb->ioNewName || trouver(pb->ioNewDirID, f->nom)) return dupFNErr;
    f->dir = pb->ioNewDirID;
    return noErr;
}

/* --- mémoire -------------------------------------------------------------------- */
typedef struct { Ptr p; long n; } Maitre;
Handle NewHandle(long n) { Maitre *m = calloc(1, sizeof *m); m->p = calloc(1, n ? n : 1); m->n = n; return (Handle)m; }
long GetHandleSize(Handle h) { return ((Maitre *)h)->n; }
void HLock(Handle h) { (void)h; }
void HUnlock(Handle h) { (void)h; }
OSErr HandToHand(Handle *h) { long n = GetHandleSize(*h); Handle c = NewHandle(n); memcpy(*c, **h, n); *h = c; return noErr; }
Ptr NewPtr(long n) { return malloc(n); }
void DisposePtr(Ptr p) { free(p); }

/* --- ressources : fourches au vrai format, lues et écrites ------------------------ */
typedef struct { ResType t; short id; Str255 nom; Handle h; } Res;
typedef struct { int ouvert; Fichier *f; Res r[64]; int n; } FichierRes;
static FichierRes RF[8];
static short courant, appli_ref;
static OSErr res_err;

static uint32_t be(const unsigned char *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static void mettre_be(unsigned char *p, uint32_t v, int n) { while (n--) { p[n] = (unsigned char)v; v >>= 8; } }

static void lire_fourche(FichierRes *x, const unsigned char *b, long n)
{
    uint32_t dd, md, tl, nl, nt, i, j;
    x->n = 0;
    if (n < 16) return;
    dd = be(b, 4); md = be(b + 4, 4);
    tl = md + be(b + md + 24, 2); nl = md + be(b + md + 26, 2); nt = (be(b + tl, 2) + 1) & 0xFFFF;
    for (i = 0; i < nt; i++) {
        const unsigned char *e = b + tl + 2 + 8 * i;
        for (j = 0; j <= be(e + 4, 2); j++) {
            const unsigned char *r = b + tl + be(e + 6, 2) + 12 * j;
            Res *s = &x->r[x->n++];
            uint32_t off = be(r + 5, 3), ln = be(b + dd + off, 4), no = be(r + 2, 2);
            s->t = be(e, 4); s->id = (short)be(r, 2);
            s->nom[0] = 0;
            if (no != 0xFFFF) memcpy(s->nom, b + nl + no, b[nl + no] + 1u);
            s->h = NewHandle(ln); memcpy(*s->h, b + dd + off + 4, ln);
        }
    }
}

static void ecrire_fourche(FichierRes *x)
{
    static unsigned char b[200000];
    ResType types[64];
    long nd = 0, nn = 0, k;
    int nt = 0, i, j, c;
    unsigned char *d = b + 256, noms[4096], refs[64 * 12], liste[64 * 8];
    long nr = 0, md, lt;
    for (i = 0; i < x->n; i++) {                        /* types dans l'ordre d'apparition */
        for (j = 0; j < nt && types[j] != x->r[i].t; j++) ;
        if (j == nt) types[nt++] = x->r[i].t;
    }
    for (j = 0; j < nt; j++) {
        c = 0;
        mettre_be(liste + 8 * j, types[j], 4);
        mettre_be(liste + 8 * j + 6, 2 + 8 * nt + 12 * nr, 2);
        for (i = 0; i < x->n; i++) {
            Res *s = &x->r[i];
            if (s->t != types[j]) continue;
            k = GetHandleSize(s->h);
            mettre_be(refs + 12 * nr, (uint16_t)s->id, 2);
            if (s->nom[0]) { mettre_be(refs + 12 * nr + 2, nn, 2); memcpy(noms + nn, s->nom, s->nom[0] + 1u); nn += s->nom[0] + 1; }
            else mettre_be(refs + 12 * nr + 2, 0xFFFF, 2);
            mettre_be(refs + 12 * nr + 4, nd, 4);
            mettre_be(refs + 12 * nr + 8, 0, 4);
            mettre_be(d + nd, k, 4); memcpy(d + nd + 4, *s->h, k); nd += 4 + k;
            nr++; c++;
        }
        mettre_be(liste + 8 * j + 4, c - 1, 2);
    }
    md = 256 + nd;
    lt = 2 + 8 * nt + 12 * nr;
    memset(b, 0, 256);
    mettre_be(b, 256, 4); mettre_be(b + 4, md, 4); mettre_be(b + 8, nd, 4); mettre_be(b + 12, 28 + lt + nn, 4);
    memcpy(b + md, b, 16); memset(b + md + 16, 0, 8);
    mettre_be(b + md + 24, 28, 2); mettre_be(b + md + 26, 28 + lt, 2);
    mettre_be(b + md + 28, nt - 1, 2);
    memcpy(b + md + 30, liste, 8 * nt); memcpy(b + md + 30 + 8 * nt, refs, 12 * nr);
    memcpy(b + md + 28 + lt, noms, nn);
    poser_fourche(x->f, 1, b, md + 28 + lt + nn);
}

void UseResFile(short r) { courant = r; }
short CurResFile(void) { return courant; }
OSErr ResError(void) { return res_err; }
static FichierRes *cur(void) { return &RF[courant - 100]; }
short Count1Types(void)
{
    ResType t[64]; int n = 0, i, j;
    for (i = 0; i < cur()->n; i++) { for (j = 0; j < n && t[j] != cur()->r[i].t; j++) ; if (j == n) t[n++] = cur()->r[i].t; }
    return (short)n;
}
void Get1IndType(ResType *t, short k)
{
    ResType v[64]; int n = 0, i, j;
    for (i = 0; i < cur()->n; i++) { for (j = 0; j < n && v[j] != cur()->r[i].t; j++) ; if (j == n) v[n++] = cur()->r[i].t; }
    *t = v[k - 1];
}
short Count1Resources(ResType t) { int i, n = 0; for (i = 0; i < cur()->n; i++) n += cur()->r[i].t == t; return (short)n; }
Handle Get1IndResource(ResType t, short k)
{
    int i;
    for (i = 0; i < cur()->n; i++) if (cur()->r[i].t == t && --k == 0) return cur()->r[i].h;
    res_err = resNotFound; return NULL;
}
Handle Get1Resource(ResType t, short id)
{
    int i;
    for (i = 0; i < cur()->n; i++) if (cur()->r[i].t == t && cur()->r[i].id == id) { res_err = noErr; return cur()->r[i].h; }
    res_err = resNotFound; return NULL;
}
void GetResInfo(Handle h, short *id, ResType *t, StringPtr nom)
{
    int k, i;
    for (k = 0; k < 8; k++) for (i = 0; RF[k].ouvert && i < RF[k].n; i++)
        if (RF[k].r[i].h == h) { *id = RF[k].r[i].id; *t = RF[k].r[i].t; memcpy(nom, RF[k].r[i].nom, RF[k].r[i].nom[0] + 1u); return; }
    res_err = resNotFound;
}
void AddResource(Handle h, ResType t, short id, ConstStr255Param nom)
{
    Res *s = &cur()->r[cur()->n++];
    s->t = t; s->id = id; s->h = h; memcpy(s->nom, nom, nom[0] + 1u);
    res_err = noErr;
}
void FSpCreateResFile(FSSpec *fs, OSType c, OSType t, short s)
{
    Fichier *f = trouver(fs->parID, fs->name);
    FichierRes vide;
    (void)s;
    if (f && f->n[1]) { res_err = dupFNErr; return; }
    if (!f) { f = nouveau(fs->parID, fs->name); f->fi.fdCreator = c; f->fi.fdType = t; }
    memset(&vide, 0, sizeof vide); vide.f = f;
    ecrire_fourche(&vide);
    res_err = noErr;
}
short FSpOpenResFile(FSSpec *fs, char perm)
{
    Fichier *f = trouver(fs->parID, fs->name);
    int k;
    (void)perm;
    if (!f) { res_err = fnfErr; return -1; }
    for (k = 0; RF[k].ouvert; k++) ;
    RF[k].ouvert = 1; RF[k].f = f; lire_fourche(&RF[k], f->f[1], f->n[1]);
    courant = (short)(100 + k); res_err = noErr;
    return courant;
}
void UpdateResFile(short r) { ecrire_fourche(&RF[r - 100]); res_err = noErr; }
void CloseResFile(short r) { UpdateResFile(r); RF[r - 100].ouvert = 0; if (courant == r) courant = appli_ref; }
void GetIndString(StringPtr s, short id, short n)
{
    Handle h; const unsigned char *p; int k;
    short garde = courant;
    courant = appli_ref; h = Get1Resource('STR#', id); courant = garde;
    s[0] = 0;
    if (!h || n < 1 || n > (int)be((unsigned char *)*h, 2)) return;
    for (p = (unsigned char *)*h + 2, k = 1; k < n; k++) p += p[0] + 1;
    memcpy(s, p, p[0] + 1u);
}

/* --- processus, Gestalt, horloges ---------------------------------------------- */
static FSSpec appli_spec;
static int classic;
QDGlobals qd;
OSErr GetProcessInformation(ProcessSerialNumber *psn, ProcessInfoRec *pi) { (void)psn; *pi->processAppSpec = appli_spec; return noErr; }
OSErr Gestalt(OSType s, long *r) { *r = (s == 'bbox' && classic) ? 1 : 0; return noErr; }
static uint32_t horloge = 12345;
void Microseconds(UnsignedWide *t) { horloge += 17 + (horloge >> 7) % 13; t->hi = 0; t->lo = horloge; }
void GetDateTime(unsigned long *t) { *t = 3900000000UL; }
unsigned long TickCount(void) { return horloge / 16667; }
long FreeMem(void) { return 3000000; }
void GetMouse(Point *p) { p->v = 100; p->h = 200; }
void NumToString(long n, StringPtr s) { char b[16]; sprintf(b, "%ld", n); P(s, b); }
CursHandle GetCursor(short id) { (void)id; return NULL; }
void SetCursor(const Cursor *c) { (void)c; }
void InitCursor(void) {}
void MaxApplZone(void) {}
void InitGraf(void *p) { (void)p; }
void InitFonts(void) {}
void InitWindows(void) {}
void InitMenus(void) {}
void TEInit(void) {}
void InitDialogs(void *p) { (void)p; }
void FlushEvents(short a, short b) { (void)a; (void)b; }

/* --- alertes ---------------------------------------------------------------------- */
static Str255 message;
static int alertes, alerte_stop;
static unsigned long t_lance, t_alerte;     /* en tops (1/60 s) : durée jusqu'au message */
void ParamText(ConstStr255Param a, ConstStr255Param b, ConstStr255Param c, ConstStr255Param d)
{ (void)b; (void)c; (void)d; memcpy(message, a, a[0] + 1u); }
short StopAlert(short id, void *f) { (void)id; (void)f; alertes++; alerte_stop = 1; t_alerte = TickCount(); return 1; }
short NoteAlert(short id, void *f) { (void)id; (void)f; alertes++; alerte_stop = 0; t_alerte = TickCount(); return 1; }

/* --- TCP factice : le pilote .IPP de MacTCP, pour la sonde (d3) ------------------------ */
enum { REPOND, MUET, REFUS, DELAI_PILOTE };     /* serveur allumé ; éteint ; port fermé ; délai du pilote */
static int tcp = REPOND, ipp_absent, creer_err, flux_ouverts, sondes, liberes;
static TCPiopb *en_cours, vu;                   /* ouverture en attente ; copie de la dernière demandée */
static unsigned long t_ouverture;
static char flux_factice;
enum { IPP = -49 };

OSErr OpenDriver(ConstStr255Param nom, short *ref)
{
    unsigned char n[8];
    P(n, ".IPP");
    if (ipp_absent || !egal(nom, n)) return -26;        /* dInstErr */
    *ref = IPP;
    return noErr;
}
OSErr PBControlSync(ParmBlkPtr p)
{
    TCPiopb *pb = p;
    if (pb->ioCRefNum != IPP) return pb->ioResult = -21;
    if (pb->csCode == TCPCreate) {
        VERIFIER(pb->csParam.create.rcvBuff && pb->csParam.create.rcvBuffLen >= 4096 && !pb->csParam.create.notifyProc);
        VERIFIER(flux_ouverts == 0);
        if (creer_err) return pb->ioResult = (OSErr)creer_err;
        flux_ouverts++; pb->tcpStream = &flux_factice;
        return pb->ioResult = noErr;
    }
    if (pb->csCode == TCPRelease) {                     /* TCPAbort compris (Technote NW 550) */
        VERIFIER(pb->tcpStream == &flux_factice && flux_ouverts == 1);
        flux_ouverts--; liberes++;
        if (en_cours && en_cours->ioResult > 0) en_cours->ioResult = connectionTerminated;
        en_cours = NULL;
        return pb->ioResult = noErr;
    }
    return pb->ioResult = -17;
}
OSErr PBControlAsync(ParmBlkPtr p)
{
    TCPiopb *pb = p;
    if (pb->ioCRefNum != IPP || pb->csCode != TCPActiveOpen || pb->tcpStream != &flux_factice) return -17;
    sondes++; vu = *pb; t_ouverture = TickCount(); en_cours = pb;
    pb->ioResult = tcp == REFUS ? openFailed : 1;       /* refus : aussitôt ; sinon en cours */
    return noErr;
}
void SystemTask(void)                                   /* un top passe ; le réseau avance */
{
    horloge += 16667;
    if (!en_cours || en_cours->ioResult <= 0) return;
    if (tcp == REPOND) en_cours->ioResult = noErr;
    if (tcp == DELAI_PILOTE && TickCount() - t_ouverture >= 60UL * en_cours->csParam.open.commandTimeoutValue)
        en_cours->ioResult = commandTimeout;
}

/* message n de STR# 128, jusqu'au « * » : ce que doit commencer par dire l'alerte */
static int dit(short n)
{
    Str255 s; int k;
    GetIndString(s, 128, n);
    for (k = 1; k <= s[0] && s[k] != '*'; k++) ;
    return message[0] >= k - 1 && !memcmp(message + 1, s + 1, k - 1);
}

/* --- AppleShare factice ------------------------------------------------------------ */
static int serveur_allume = 1, monte, appels, drapeaux[4];
static unsigned char afpx_vu[256], mdp_serveur[16] = "\6secret";
static int16_t be16(const unsigned char *p) { return (int16_t)(p[0] << 8 | p[1]); }
static const unsigned char *chaine(const unsigned char *o, int champ) { return o + be16(o + champ); }

OSErr PBVolumeMount(ParamBlockRec *pb)
{
    const unsigned char *o = (const unsigned char *)pb->ioParam.ioBuffer, *vol = chaine(o, 16);
    unsigned char nom[8];
    memcpy(afpx_vu, o, be16(o));
    if (appels < 4) drapeaux[appels] = (uint16_t)be16(o + 6);
    appels++;
    if (!serveur_allume) return -5016;
    P(nom, "alex");
    if (!egal(chaine(o, 18), nom) || !egal(chaine(o, 20), mdp_serveur)) return -5023;
    if (!vol[0]) {
        if (!(be16(o + 6) & 0x8000)) return -5016;      /* sans dialogue : pas de liste (« serveur muet », vu en d1) */
        monte = 1; pb->ioParam.ioVRefNum = -2; return noErr;   /* l'utilisateur prend « Partage » */
    }
    P(nom, "Partage");
    if (!egal(vol, nom)) return -5018;
    if (monte) return -5062;
    monte = 1; pb->ioParam.ioVRefNum = -2;
    return noErr;
}
OSErr PBHGetVInfoSync(HParamBlockRec *pb)
{
    if (pb->volumeParam.ioVRefNum != -2 || !monte) return -35;
    P(pb->volumeParam.ioNamePtr, "Partage");
    return noErr;
}

/* --- dialogue joué ------------------------------------------------------------------ */
static Str255 champ[13];
static TERec te;
static TEPtr tep = &te;
static DialogRecord dlg;
static const char *script;                  /* frappes ; « #n » : clic sur l'élément n */
static short focus;

static int est_champ(int i) { return i == 4 || i == 6 || i == 8 || i == 10; }
static void synchro(void) { memcpy(champ[focus], te.text, te.teLength + 1u); champ[focus][0] = (unsigned char)te.teLength; }
static void prendre_focus(int i, int tout)
{
    focus = (short)i; dlg.editField = (int16_t)(i - 1);
    memcpy(te.text, champ[i], champ[i][0] + 1u); te.teLength = champ[i][0];
    te.selStart = tout ? 0 : te.teLength; te.selEnd = te.teLength;
}
void TESetSelect(long a, long b, TEHandle h) { (void)h; te.selStart = (int16_t)a; te.selEnd = (int16_t)b; }
void SelectDialogItemText(DialogPtr d, short i, short a, short b) { (void)d; (void)a; (void)b; prendre_focus(i, 1); }
void GetDialogItem(DialogPtr d, short i, short *t, Handle *h, Rect *r) { (void)d; (void)t; (void)r; *h = (Handle)(intptr_t)i; }
void GetDialogItemText(Handle h, StringPtr s) { int i = (int)(intptr_t)h; memcpy(s, champ[i], champ[i][0] + 1u); }
void SetDialogItemText(Handle h, ConstStr255Param s)
{
    int i = (int)(intptr_t)h;
    memcpy(champ[i], s, s[0] + 1u);
    if (i == focus) prendre_focus(i, 0);
}
void DialogCut(DialogPtr d) { (void)d; }
void DialogCopy(DialogPtr d) { (void)d; }
void DialogPaste(DialogPtr d) { (void)d; }
DialogPtr GetNewDialog(short id, void *m, WindowPtr w)
{
    (void)id; (void)m; (void)w;
    memset(champ, 0, sizeof champ);
    dlg.textH = &tep;
    return &dlg;
}
void SetDialogDefaultItem(DialogPtr d, short i) { (void)d; (void)i; }
void SetDialogCancelItem(DialogPtr d, short i) { (void)d; (void)i; }
void SetDialogTracksCursor(DialogPtr d, Boolean b) { (void)d; (void)b; }
void DisposeDialog(DialogPtr d) { (void)d; }

static void taper(unsigned char c)          /* ce que ferait TextEdit */
{
    int a = te.selStart, b = te.selEnd, n = te.teLength;
    if (c == 9) { int i = focus; do i = i == 10 ? 4 : i + 1; while (!est_champ(i)); prendre_focus(i, 1); return; }
    if (c == 8) { if (a == b && a > 0) a--; }
    else if (c < 32) return;
    memmove(te.text + 1 + a + (c != 8), te.text + 1 + b, n - b);
    if (c != 8) te.text[1 + a] = c;
    te.teLength = (int16_t)(n - (b - a) + (c != 8));
    te.selStart = te.selEnd = (int16_t)(a + (c != 8));
    synchro();
}

void ModalDialog(ModalFilterUPP filtre, short *item)
{
    while (*script) {
        EventRecord ev;
        short it = 11;                          /* valeur périmée exprès (Choisir…) */
        if (*script == '#') {                   /* clic */
            int i = (int)strtol(script + 1, (char **)&script, 10);
            if (est_champ(i)) { prendre_focus(i, 0); continue; }
            *item = (short)i; return;
        }
        memset(&ev, 0, sizeof ev);
        ev.what = keyDown;
        ev.message = (unsigned char)*script++;
        if (ev.message == '\\') ev.message = 8;  /* « \ » : effacement arrière */
        if (ev.message == '>') ev.message = 9;   /* « > » : Tab */
        if (ev.message == '<') ev.message = 28;  /* « < » : flèche gauche */
        if (ev.message == '^') { ev.message = (unsigned char)*script++; ev.modifiers = cmdKey; }   /* « ^v » : Cmd-V */
        if (filtre(&dlg, &ev, &it)) { *item = it; return; }
        taper((unsigned char)(ev.message & 0xFF));
    }
    *item = 2;                                  /* fin du script : Annuler */
}

/* --- lancer l'application (ou une icône) ------------------------------------------- */
#define main appli_main
#include "../../src/super_alias.c"
#undef main

static void lancer(int32_t dir, const char *nom, const char *jeu)
{
    FSSpec fs;
    Str255 n;
    P(n, nom);
    FSMakeFSSpec(-1, dir, n, &fs);
    appli_spec = fs;
    script = jeu;
    alertes = 0; message[0] = 0; appels = 0; memset(drapeaux, 0, sizeof drapeaux);
    sondes = liberes = 0; en_cours = NULL; memset(&vu, 0, sizeof vu);
    t_lance = TickCount(); t_alerte = 0;
    appli_ref = FSpOpenResFile(&fs, fsRdPerm);
    appli_main();
    CloseResFile(appli_ref);
    VERIFIER(flux_ouverts == 0 && en_cours == NULL && sondes == liberes);   /* chaque flux rendu */
    VERIFIER(ouvre.ioResult <= 0);                       /* aucun appel laissé en cours */
}

/* le message est venu en moins de 35 s, et après au moins « mini » secondes */
static int vite(int mini) { return t_alerte - t_lance < 35 * 60UL && t_alerte - t_lance >= 60UL * mini; }

/* la sonde a visé 192.168.1.20, port 548, avec les délais de super_alias.c */
static int sonde_conforme(void)
{
    const TCPOpenPB *o = &vu.csParam.open;
    return sondes == 1 && liberes == 1 && vu.csCode == TCPActiveOpen && o->remoteHost == 0xC0A80114
        && o->remotePort == 548 && o->validityFlags == 0xC0 && o->ulpTimeoutValue == SONDE
        && o->ulpTimeoutAction == 1 && o->commandTimeoutValue == SONDE && !o->localPort && !o->localHost;
}

static unsigned char *lire(const char *chemin, long *n)
{
    FILE *f = fopen(chemin, "rb");
    unsigned char *b;
    if (!f) { perror(chemin); exit(2); }
    fseek(f, 0, SEEK_END); *n = ftell(f); rewind(f);
    b = malloc(*n); if (fread(b, 1, *n, f) != (size_t)*n) exit(2);
    fclose(f);
    return b;
}

static void ecrire(const char *dossier, const char *nom, const unsigned char *b, long n)
{
    char c[512];
    FILE *f;
    snprintf(c, sizeof c, "%s/%s", dossier, nom);
    f = fopen(c, "wb"); fwrite(b, 1, n, f); fclose(f);
}

static Fichier *fichier(int32_t dir, const char *nom) { Str255 n; P(n, nom); return trouver(dir, n); }

static int bullets(int i, int n)
{
    int k;
    if (champ[i][0] != n) return 0;
    for (k = 1; k <= n; k++) if (champ[i][k] != 0xA5) return 0;
    return 1;
}

int main(int argc, char **argv)
{
    long nr, np;
    unsigned char *rsrc, *pef, cle[32];
    Fichier *a, *c, *k;
    FichierRes maitre, copie;
    int i, j, vus;
    if (argc != 4) { fprintf(stderr, "essai_mac <SuperAlias.rsrc> <superalias.pef> <sortie>\n"); return 2; }
    rsrc = lire(argv[1], &nr); pef = lire(argv[2], &np);
    { Str255 n; P(n, "Super alias"); a = nouveau(APPLIS, n); }
    a->fi.fdType = 'APPL'; a->fi.fdCreator = 'UXsa'; a->fi.fdFlags = 0x2000;
    poser_fourche(a, 0, pef, np); poser_fourche(a, 1, rsrc, nr);

    /* 1. adresse mal tapée : message, rien de créé */
    lancer(APPLIS, "Super alias", "192.168.1>alex>secret>Partage#1");
    VERIFIER(alertes == 1 && !alerte_stop && dit(S_IP) && sondes == 0);
    VERIFIER(!fichier(PREFS, "Super alias cl\x8E") && !fichier(BUREAU, "Partage alias"));

    /* 2. la vraie création : faute de frappe corrigée, Choisir…, Créer */
    lancer(APPLIS, "Super alias", "192.168.1.20>alex>secrex\\t#11#1");
    VERIFIER(appels == 1 && drapeaux[0] == 0x8081);   /* Choisir… : directement avec dialogue (d2) */
    VERIFIER(sonde_conforme());                        /* d3 : sonde avant AppleShare */
    VERIFIER(champ[10][0] == 7 && !memcmp(champ[10] + 1, "Partage", 7));
    VERIFIER(bullets(8, 6));
    VERIFIER(alertes == 1 && !alerte_stop && dit(S_CREE));
    for (i = 0; i < 65; i++) VERIFIER(mdp[i] == 0);   /* effacé en quittant */
    k = fichier(PREFS, "Super alias cl\x8E");
    c = fichier(BUREAU, "Partage alias");
    VERIFIER(k && k->n[0] == 32 && k->fi.fdType == 'UXky');
    VERIFIER(c && c->fi.fdType == 'APPL' && c->fi.fdCreator == 'UXsa');
    VERIFIER(c && (c->fi.fdFlags & 0x2400) == 0x2400 && !(c->fi.fdFlags & 0x0100));
    VERIFIER(c && c->n[0] == np && !memcmp(c->f[0], pef, np));
    for (i = 0; i < 32; i++) VERIFIER(!(F[i].existe && F[i].dir == TEMP));   /* plus rien dans Temporary Items */
    if (!k || !c) { printf("essai Mac : %d échec(s)\n", fautes); return 1; }
    memcpy(cle, k->f[0], 32);
    memset(&maitre, 0, sizeof maitre); lire_fourche(&maitre, rsrc, nr);
    memset(&copie, 0, sizeof copie); lire_fourche(&copie, c->f[1], c->n[1]);
    for (i = 0, vus = 0; i < maitre.n; i++)           /* toutes les ressources de l'application... */
        for (j = 0; j < copie.n; j++)
            if (copie.r[j].t == maitre.r[i].t && copie.r[j].id == maitre.r[i].id
                && GetHandleSize(copie.r[j].h) == GetHandleSize(maitre.r[i].h)
                && !memcmp(*copie.r[j].h, *maitre.r[i].h, GetHandleSize(maitre.r[i].h))) { vus++; break; }
    VERIFIER(vus == maitre.n);
    VERIFIER(copie.n == maitre.n + 2);                 /* ... plus la fiche et l'icône */
    { Handle f = NULL, ic = NULL, ic129 = NULL;
      for (j = 0; j < copie.n; j++) {
          if (copie.r[j].t == 'UXsr' && copie.r[j].id == 128) f = copie.r[j].h;
          if (copie.r[j].t == 'icns' && copie.r[j].id == -16455) ic = copie.r[j].h;
          if (copie.r[j].t == 'icns' && copie.r[j].id == 129) ic129 = copie.r[j].h;
      }
      VERIFIER(f && GetHandleSize(f) == SCEAU);
      VERIFIER(ic && ic129 && GetHandleSize(ic) == GetHandleSize(ic129) && !memcmp(*ic, *ic129, GetHandleSize(ic))); }
    ecrire(argv[3], "cle", cle, 32);
    ecrire(argv[3], "icone.data", c->f[0], c->n[0]);
    ecrire(argv[3], "icone.rsrc", c->f[1], c->n[1]);

    /* 3. une deuxième icône, volume tapé : « Partage alias 2 », même clé */
    monte = 0;
    lancer(APPLIS, "Super alias", "192.168.1.20>alex>secret>Partage#1");
    VERIFIER(appels == 0 && sondes == 0 && alertes == 1 && dit(S_CREE));
    VERIFIER(fichier(BUREAU, "Partage alias 2") && !memcmp(fichier(PREFS, "Super alias cl\x8E")->f[0], cle, 32));

    /* 4. tout sélectionné puis remplacé, effacé, retapé ; flèche et Cmd-V
     *    avalés dans le mot de passe, sans rien déclencher ; Annuler */
    lancer(APPLIS, "Super alias", "1.2.3.4>>ab>>>>xyz>>>>\\q<^v^c");
    VERIFIER(bullets(8, 1) && alertes == 0 && appels == 0);

    /* 5. double-clic sur l'icône : le volume monte, sans rien dire */
    monte = 0;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && drapeaux[0] == 0x0081 && monte && alertes == 0 && sonde_conforme());
    VERIFIER(be16(afpx_vu) > 30 && !memcmp(afpx_vu + 2, "afpm", 4) && be16(afpx_vu + 10) == 3 && be16(afpx_vu + 24) == 1);
    { const unsigned char *s = chaine(afpx_vu, 14), *ad = afpx_vu + be16(afpx_vu + 28);
      VERIFIER(s[0] == 12 && !memcmp(s + 1, "192.168.1.20", 12));
      VERIFIER(chaine(afpx_vu, 12)[0] == 0 && chaine(afpx_vu, 22)[0] == 0 && chaine(afpx_vu, 26)[0] == 0);
      VERIFIER(!memcmp(ad, "\x00\x01\x08\x02\xC0\xA8\x01\x14\x02\x24", 10)); }

    /* 6. déjà monté : rien */
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && alertes == 0);

    /* 7. mot de passe changé sur le serveur */
    monte = 0; P(mdp_serveur, "autre");
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && alertes == 1 && alerte_stop && dit(S_REFUSE));
    VERIFIER(memmem(message + 1, message[0], "(erreur -5023)", 14));
    P(mdp_serveur, "secret");

    /* 8. serveur éteint : la sonde abandonne au bout de SONDE s, AppleShare
     *    n'est pas appelé, le message (avec l'adresse) vient en moins de 35 s */
    serveur_allume = 0; tcp = MUET;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && alertes == 1 && alerte_stop && dit(S_SERVEUR) && sonde_conforme());
    VERIFIER(message[0] > 12 && memmem(message + 1, message[0], "192.168.1.20", 12));
    VERIFIER(memmem(message + 1, message[0], "(erreur -23016)", 15));
    VERIFIER(vite(SONDE) && t_alerte - t_lance <= 60UL * (SONDE + MARGE + 1));
    printf("serveur éteint : message au bout de %.1f s\n", (t_alerte - t_lance) / 60.0);

    /* 8b. port fermé (machine allumée, partage arrêté) : refus, message aussitôt */
    tcp = REFUS;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && alertes == 1 && dit(S_SERVEUR) && sonde_conforme() && vite(0));
    VERIFIER(t_alerte - t_lance < 60 && memmem(message + 1, message[0], "(erreur -23015)", 15));

    /* 8c. le pilote abandonne lui-même (commandTimeoutValue) */
    tcp = DELAI_PILOTE;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && alertes == 1 && dit(S_SERVEUR) && vite(SONDE));
    VERIFIER(memmem(message + 1, message[0], "(erreur -23016)", 15));

    /* 8d. Choisir… vers un serveur éteint : message dans les 35 s, volume vide */
    tcp = MUET;
    lancer(APPLIS, "Super alias", "192.168.1.20>alex>secret#11");
    VERIFIER(appels == 0 && alertes == 1 && dit(S_SERVEUR) && sonde_conforme() && vite(SONDE));
    VERIFIER(champ[10][0] == 0);

    /* 8e. pas de pilote .IPP, puis pas de mémoire pour le flux : sans sonde,
     *     AppleShare tranche comme en d2 (-5016 : son propre message) */
    ipp_absent = 1;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && sondes == 0 && alertes == 1 && dit(S_SERVEUR));
    VERIFIER(memmem(message + 1, message[0], "(erreur -5016)", 14));
    ipp_absent = 0; creer_err = insufficientResources;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && sondes == 0 && alertes == 1 && dit(S_SERVEUR) && memmem(message + 1, message[0], "(erreur -5016)", 14));
    creer_err = 0; tcp = REPOND; serveur_allume = 1;

    /* 8f. la sonde joint le serveur, AppleShare le dit absent (son ping ne
     *     passe pas, vu le 9 déc. 2026) : le message parle du ping (d4) */
    serveur_allume = 0;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 1 && sonde_conforme() && alertes == 1 && dit(S_PING));
    VERIFIER(memmem(message + 1, message[0], "192.168.1.20", 12) && memmem(message + 1, message[0], "(erreur -5016)", 14));
    lancer(APPLIS, "Super alias", "192.168.1.20>alex>secret#11");       /* pareil par Choisir… */
    VERIFIER(appels == 1 && alertes == 1 && dit(S_PING) && champ[10][0] == 0);
    serveur_allume = 1;

    /* 9. clé jetée, puis clé d'un autre Mac */
    k = fichier(PREFS, "Super alias cl\x8E");
    k->existe = 0;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && sondes == 0 && alertes == 1 && dit(S_CLE_ABSENTE));
    k->existe = 1; k->f[0][5] ^= 1;
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && alertes == 1 && dit(S_AUTRE_MAC));
    k->f[0][5] ^= 1;

    /* 10. fiche abîmée */
    memset(&copie, 0, sizeof copie); lire_fourche(&copie, c->f[1], c->n[1]);
    for (j = 0; j < copie.n; j++) if (copie.r[j].t == 'UXsr') (*copie.r[j].h)[100] ^= 4;
    copie.f = c; ecrire_fourche(&copie);
    lancer(BUREAU, "Partage alias", "");
    VERIFIER(appels == 0 && alertes == 1 && dit(S_ABIME));

    /* 11. Classic : un message, rien d'autre */
    classic = 1;
    lancer(BUREAU, "Partage alias 2", "");
    VERIFIER(appels == 0 && sondes == 0 && alertes == 1 && dit(S_CLASSIC));
    classic = 0;

    printf(fautes ? "essai Mac : %d échec(s)\n" : "essai Mac : création, double-clic, sonde et erreurs conformes (16 scénarios)\n", fautes);
    return fautes != 0;
}
