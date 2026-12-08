/* sim_fs.c - volume HFS simulé en mémoire, et le reste de la Toolbox en
 * creux, pour essayer iconizer.c sous Linux (voir ../droplet.sh).
 * Ce qui compte y est fidèle : noms sans distinction de casse, fourches de
 * données et de ressources séparées, dates (une écriture date le fichier,
 * une création ou un renommage date le dossier), fichiers verrouillés,
 * catalogue lu par index, ioDirID qui rend le numéro du fichier. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mac.h"
#include "sim_fs.h"

Noeud sim_n[SIM_MAX];
unsigned long sim_horloge = 3800000000UL;     /* « maintenant », en secondes Mac */
unsigned long sim_libre_ko = 400000;
static long prochain_id = 100;
static struct { int n, fourche, perm; long pos; } ouverts[64];
unsigned char sim_texte0[256], sim_texte1[256];
int sim_alertes;

static int egal(const unsigned char *a, const unsigned char *b)       /* casse ignorée (ASCII) */
{
    int i;
    if (a[0] != b[0]) return 0;
    for (i = 1; i <= a[0]; i++) {
        int x = a[i], y = b[i];
        if (x >= 'a' && x <= 'z') x -= 32;
        if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return 0;
    }
    return 1;
}

int sim_trouver(long dir, const unsigned char *nom)
{
    int i;
    for (i = 0; i < SIM_MAX; i++)
        if (sim_n[i].pris && sim_n[i].parent == dir && egal(sim_n[i].nom, nom)) return i;
    return -1;
}

static int par_id(long id)
{
    int i;
    for (i = 0; i < SIM_MAX; i++) if (sim_n[i].pris && sim_n[i].id == id) return i;
    return -1;
}

static void dater_dossier(long dir) { int k = par_id(dir); if (k >= 0) sim_n[k].md = (uint32_t)sim_horloge; }

/* d8 : écriture refusée par le volume ? */
static OSErr refus_vol(int16_t v)
{
    return v == SIM_VOL_VERROU ? vLckdErr : v == SIM_VOL_PARTAGE ? afpAccessDenied : noErr;
}

OSErr PBHGetVInfoSync(HParamBlockRec *pb)
{
    int16_t v = pb->volumeParam.ioVRefNum;
    const char *nom = v == SIM_VOL_VERROU ? "CD Essai" : v == SIM_VOL_PARTAGE ? "Partage" : "Disque";
    if (pb->volumeParam.ioNamePtr) {
        pb->volumeParam.ioNamePtr[0] = (unsigned char)strlen(nom);
        memcpy(pb->volumeParam.ioNamePtr + 1, nom, strlen(nom));
    }
    pb->volumeParam.ioVAtrb = v == SIM_VOL_VERROU ? kioVAtrbSoftwareLockedMask : 0;
    return noErr;
}

int sim_ajouter(long dir, const char *nom_mr, int dossier, long id)
{
    int i;
    for (i = 0; i < SIM_MAX && sim_n[i].pris; i++) ;
    memset(&sim_n[i], 0, sizeof sim_n[i]);
    sim_n[i].pris = 1;
    sim_n[i].parent = dir;
    sim_n[i].dossier = dossier;
    sim_n[i].id = id ? id : prochain_id++;
    sim_n[i].nom[0] = (unsigned char)strlen(nom_mr);
    memcpy(sim_n[i].nom + 1, nom_mr, sim_n[i].nom[0]);
    sim_n[i].cr = sim_n[i].md = (uint32_t)sim_horloge;
    return i;
}

static void remplir(int k, CInfoPBRec *pb)
{
    Noeud *n = &sim_n[k];
    if (pb->hFileInfo.ioNamePtr) memcpy(pb->hFileInfo.ioNamePtr, n->nom, n->nom[0] + 1);
    if (n->dossier) {
        pb->dirInfo.ioFlAttrib = 0x10;
        pb->dirInfo.ioDrUsrWds.frFlags = n->drapeaux;
        pb->dirInfo.ioDrDirID = (int32_t)n->id;
        pb->dirInfo.ioDrParID = (int32_t)n->parent;
        pb->dirInfo.ioDrCrDat = n->cr;
        pb->dirInfo.ioDrMdDat = n->md;
    } else {
        pb->hFileInfo.ioFlAttrib = n->verrou ? 1 : 0;
        pb->hFileInfo.ioFlFndrInfo.fdType = n->type;
        pb->hFileInfo.ioFlFndrInfo.fdCreator = n->cre;
        pb->hFileInfo.ioFlFndrInfo.fdFlags = n->drapeaux;
        pb->hFileInfo.ioDirID = (int32_t)n->id;                   /* numéro du fichier */
        pb->hFileInfo.ioFlLgLen = (int32_t)n->lg[0];
        pb->hFileInfo.ioFlRLgLen = (int32_t)n->lg[1];
        pb->hFileInfo.ioFlCrDat = n->cr;
        pb->hFileInfo.ioFlMdDat = n->md;
    }
}

OSErr PBGetCatInfoSync(CInfoPBRec *pb)
{
    int16_t idx = pb->hFileInfo.ioFDirIndex;
    int k = -1, i, c = 0;
    if (idx > 0) {                                        /* n-ième élément du dossier */
        long dir = pb->hFileInfo.ioDirID;
        for (i = 0; i < SIM_MAX; i++)
            if (sim_n[i].pris && sim_n[i].parent == dir && ++c == idx) { k = i; break; }
    } else if (idx < 0 || !pb->hFileInfo.ioNamePtr || !pb->hFileInfo.ioNamePtr[0]) {
        k = par_id(pb->dirInfo.ioDrDirID);
        if (k >= 0 && !sim_n[k].dossier) k = -1;
    } else k = sim_trouver(pb->hFileInfo.ioDirID, pb->hFileInfo.ioNamePtr);
    if (k < 0) return fnfErr;
    remplir(k, pb);
    return noErr;
}

OSErr PBSetCatInfoSync(CInfoPBRec *pb)
{
    int k;
    if (refus_vol(pb->hFileInfo.ioVRefNum)) return refus_vol(pb->hFileInfo.ioVRefNum);
    if (!pb->hFileInfo.ioNamePtr || !pb->hFileInfo.ioNamePtr[0]) {
        k = par_id(pb->dirInfo.ioDrDirID);
        if (k < 0) return fnfErr;
        sim_n[k].md = pb->dirInfo.ioDrMdDat;
        sim_n[k].cr = pb->dirInfo.ioDrCrDat;
        return noErr;
    }
    k = sim_trouver(pb->hFileInfo.ioDirID, pb->hFileInfo.ioNamePtr);
    if (k < 0) return fnfErr;
    if (sim_n[k].dossier) { sim_n[k].md = pb->dirInfo.ioDrMdDat; return noErr; }
    sim_n[k].type = pb->hFileInfo.ioFlFndrInfo.fdType;
    sim_n[k].cre = pb->hFileInfo.ioFlFndrInfo.fdCreator;
    sim_n[k].drapeaux = pb->hFileInfo.ioFlFndrInfo.fdFlags;
    sim_n[k].cr = pb->hFileInfo.ioFlCrDat;
    sim_n[k].md = pb->hFileInfo.ioFlMdDat;
    return noErr;
}

OSErr FSMakeFSSpec(int16_t v, long d, ConstStr255Param n, FSSpec *fs)
{
    fs->vRefNum = v; fs->parID = (int32_t)d;
    memcpy(fs->name, n, n[0] + 1);
    return sim_trouver(d, n) >= 0 ? noErr : fnfErr;
}

OSErr FSpCreate(const FSSpec *fs, OSType cre, OSType type, int16_t s)
{
    int k;
    char nom[64];
    (void)s;
    if (refus_vol(fs->vRefNum)) return refus_vol(fs->vRefNum);
    if (sim_trouver(fs->parID, fs->name) >= 0) return dupFNErr;
    memcpy(nom, fs->name + 1, fs->name[0]); nom[fs->name[0]] = 0;
    k = sim_ajouter(fs->parID, nom, 0, 0);
    sim_n[k].type = type; sim_n[k].cre = cre;
    dater_dossier(fs->parID);
    return noErr;
}

static int ouvert(int k) { int i; for (i = 0; i < 64; i++) if (ouverts[i].n == k + 1) return 1; return 0; }

OSErr FSpDelete(const FSSpec *fs)
{
    int k = sim_trouver(fs->parID, fs->name);
    if (k < 0) return fnfErr;
    if (refus_vol(fs->vRefNum)) return refus_vol(fs->vRefNum);
    if (sim_n[k].verrou) return fLckdErr;
    if (ouvert(k)) return fBsyErr;
    free(sim_n[k].d[0]); free(sim_n[k].d[1]);
    sim_n[k].pris = 0;
    dater_dossier(fs->parID);
    return noErr;
}

OSErr FSpRename(const FSSpec *fs, ConstStr255Param n)
{
    int k = sim_trouver(fs->parID, fs->name), j = sim_trouver(fs->parID, n);
    if (k < 0) return fnfErr;
    if (refus_vol(fs->vRefNum)) return refus_vol(fs->vRefNum);
    if (sim_n[k].verrou) return fLckdErr;
    if (j >= 0 && j != k) return dupFNErr;
    if (n[0] > 31) return paramErr;
    memcpy(sim_n[k].nom, n, n[0] + 1);
    dater_dossier(fs->parID);
    return noErr;
}

OSErr FSpGetFInfo(const FSSpec *fs, FInfo *fi)
{
    int k = sim_trouver(fs->parID, fs->name);
    if (k < 0) return fnfErr;
    memset(fi, 0, sizeof *fi);
    fi->fdType = sim_n[k].type; fi->fdCreator = sim_n[k].cre; fi->fdFlags = sim_n[k].drapeaux;
    return noErr;
}

OSErr FSpSetFInfo(const FSSpec *fs, const FInfo *fi)
{
    int k = sim_trouver(fs->parID, fs->name);
    if (k < 0) return fnfErr;
    if (refus_vol(fs->vRefNum)) return refus_vol(fs->vRefNum);
    sim_n[k].type = fi->fdType; sim_n[k].cre = fi->fdCreator; sim_n[k].drapeaux = fi->fdFlags;
    return noErr;
}

static OSErr ouvrir(const FSSpec *fs, int fourche, int8_t perm, int16_t *ref)
{
    int k = sim_trouver(fs->parID, fs->name), i;
    if (k < 0) return fnfErr;
    if ((perm & 2) && refus_vol(fs->vRefNum)) return refus_vol(fs->vRefNum);
    if ((perm & 2) && sim_n[k].verrou) return permErr;
    for (i = 0; i < 64 && ouverts[i].n; i++) ;
    ouverts[i].n = k + 1; ouverts[i].fourche = fourche; ouverts[i].perm = perm; ouverts[i].pos = 0;
    *ref = (int16_t)(i + 1);
    return noErr;
}
OSErr FSpOpenDF(const FSSpec *fs, int8_t perm, int16_t *ref) { return ouvrir(fs, 0, perm, ref); }
OSErr FSpOpenRF(const FSSpec *fs, int8_t perm, int16_t *ref) { return ouvrir(fs, 1, perm, ref); }

#define O (ouverts[ref - 1])
#define N (sim_n[O.n - 1])
OSErr FSRead(int16_t ref, long *n, void *p)
{
    long reste = N.lg[O.fourche] - O.pos;
    long voulu = *n;
    if (*n > reste) *n = reste;
    memcpy(p, N.d[O.fourche] + O.pos, (size_t)*n);
    O.pos += *n;
    return *n < voulu ? eofErr : noErr;
}
OSErr FSWrite(int16_t ref, long *n, const void *p)
{
    if (!(O.perm & 2)) return wrPermErr;      /* accès ouvert en lecture seule (le vrai Mac : -61) */
    if (O.pos + *n > N.lg[O.fourche]) {
        N.d[O.fourche] = realloc(N.d[O.fourche], (size_t)(O.pos + *n));
        N.lg[O.fourche] = O.pos + *n;
    }
    memcpy(N.d[O.fourche] + O.pos, p, (size_t)*n);
    O.pos += *n;
    N.md = (uint32_t)sim_horloge;
    return noErr;
}
OSErr GetEOF(int16_t ref, long *n) { *n = N.lg[O.fourche]; return noErr; }
OSErr SetEOF(int16_t ref, long n)
{
    if (!(O.perm & 2)) return wrPermErr;      /* accès ouvert en lecture seule (le vrai Mac : -61) */
    if (n > N.lg[O.fourche]) { N.d[O.fourche] = realloc(N.d[O.fourche], (size_t)n); memset(N.d[O.fourche] + N.lg[O.fourche], 0, (size_t)(n - N.lg[O.fourche])); }
    N.lg[O.fourche] = n;
    N.md = (uint32_t)sim_horloge;
    return noErr;
}
OSErr SetFPos(int16_t ref, int16_t m, long p) { O.pos = m == fsFromLEOF ? N.lg[O.fourche] + p : p; return noErr; }
OSErr FSClose(int16_t ref) { O.n = 0; return noErr; }
#undef O
#undef N
OSErr FlushVol(void *n, int16_t v) { (void)n; (void)v; return noErr; }
Boolean EqualString(ConstStr255Param a, ConstStr255Param b, Boolean c, Boolean d) { (void)c; (void)d; return (Boolean)egal(a, b); }
OSErr FindFolder(int16_t v, OSType t, Boolean c, int16_t *vr, long *d)
{
    (void)v; (void)c;
    *vr = -1;
    *d = t == kDesktopFolderType ? SIM_BUREAU : SIM_SYSTEME;
    return noErr;
}
void GetDateTime(unsigned long *s) { *s = sim_horloge; }
void SecondsToDate(unsigned long s, DateTimeRec *d)
{
    time_t t = (time_t)(s - 2082844800UL);
    struct tm *g = gmtime(&t);
    d->year = (int16_t)(g->tm_year + 1900); d->month = (int16_t)(g->tm_mon + 1); d->day = (int16_t)g->tm_mday;
    d->hour = (int16_t)g->tm_hour; d->minute = (int16_t)g->tm_min; d->second = (int16_t)g->tm_sec;
    d->dayOfWeek = (int16_t)(g->tm_wday + 1);
}
unsigned long TickCount(void) { static unsigned long t = 1000; return t += 7; }
unsigned long cv_mem_libre_ko(void) { return sim_libre_ko; }

/* --- Interface : creux ---------------------------------------------------- */
struct QDGlobals qd = { { { 0, 0, 768, 1024 } }, 0 };
static GrafPort fenetre;
static int ctl;
static int *pctl = &ctl;
void ParamText(ConstStr255Param a, ConstStr255Param b, ConstStr255Param c, ConstStr255Param d)
{ (void)c; (void)d; memcpy(sim_texte0, a, a[0] + 1); memcpy(sim_texte1, b, b[0] + 1); }
void InitCursor(void) {}
int16_t NoteAlert(int16_t id, void *f) { (void)id; (void)f; sim_alertes++; return 1; }
int16_t CautionAlert(int16_t id, void *f) { (void)id; (void)f; return 1; }            /* Continuer */
int sim_dialogues = 0, sim_reponse_eps = 1, sim_defaut = 0, sim_annuler = 0;          /* d9 */
unsigned char sim_question[256];                                                    /* ^0 de la question */
static int dialogue_ouvert;
DialogPtr GetNewDialog(int16_t id, void *s, WindowPtr derriere)
{ (void)s; (void)derriere; if (id != 130 || dialogue_ouvert) return NULL; dialogue_ouvert = 1; sim_dialogues++;
  memcpy(sim_question, sim_texte0, sim_texte0[0] + 1); return &dialogue_ouvert; }
OSErr SetDialogDefaultItem(DialogPtr d, int16_t i) { (void)d; sim_defaut = i; return 0; }
OSErr SetDialogCancelItem(DialogPtr d, int16_t i) { (void)d; sim_annuler = i; return 0; }
void ModalDialog(void *filtre, int16_t *item) { (void)filtre; *item = (int16_t)sim_reponse_eps; }
void DisposeDialog(DialogPtr d) { (void)d; dialogue_ouvert = 0; }
void GetPort(GrafPtr *p) { *p = &fenetre; }
void SetPort(GrafPtr p) { (void)p; }
void SetRect(Rect *r, int16_t l, int16_t t, int16_t ri, int16_t b) { r->left = l; r->top = t; r->right = ri; r->bottom = b; }
void OffsetRect(Rect *r, int16_t h, int16_t v) { r->left += h; r->right += h; r->top += v; r->bottom += v; }
void EraseRect(const Rect *r) { (void)r; }
void TextFont(int16_t f) { (void)f; }
void TextSize(int16_t s) { (void)s; }
void MoveTo(int16_t h, int16_t v) { (void)h; (void)v; }
void DrawString(ConstStr255Param s) { (void)s; }
WindowPtr NewCWindow(void *s, const Rect *r, ConstStr255Param t, Boolean v, int16_t p, WindowPtr b, Boolean g, long rc)
{ (void)s; (void)r; (void)t; (void)v; (void)p; (void)b; (void)g; (void)rc; return &fenetre; }
OSErr SetThemeWindowBackground(WindowPtr w, int16_t b, Boolean u) { (void)w; (void)b; (void)u; return noErr; }
ControlHandle NewControl(WindowPtr w, const Rect *r, ConstStr255Param t, Boolean v, int16_t va, int16_t mi, int16_t ma, int16_t p, long rc)
{ (void)w; (void)r; (void)t; (void)v; (void)va; (void)mi; (void)ma; (void)p; (void)rc; return (ControlHandle)&pctl; }
OSErr SetControlData(ControlHandle c, int16_t part, OSType tag, Size n, Ptr d) { (void)c; (void)part; (void)tag; (void)n; (void)d; return noErr; }
void SetControlValue(ControlHandle c, int16_t v) { (void)c; (void)v; }
void DisposeWindow(WindowPtr w) { (void)w; }
Boolean WaitNextEvent(uint16_t m, EventRecord *e, uint32_t s, void *r) { (void)m; (void)e; (void)s; (void)r; return false; }
int16_t FindWindow(Point p, WindowPtr *w) { (void)p; *w = NULL; return 0; }
void DragWindow(WindowPtr w, Point p, const Rect *r) { (void)w; (void)p; (void)r; }
void GlobalToLocal(Point *p) { (void)p; }
int16_t FindControl(Point p, WindowPtr w, ControlHandle *c) { (void)p; (void)w; *c = NULL; return 0; }
int16_t TrackControl(ControlHandle c, Point p, void *a) { (void)c; (void)p; (void)a; return 0; }
void BeginUpdate(WindowPtr w) { (void)w; }
void EndUpdate(WindowPtr w) { (void)w; }
void UpdateControls(WindowPtr w, void *r) { (void)w; (void)r; }
void IdleControls(WindowPtr w) { (void)w; }
long sim_gestalt_ppc = 0;
OSErr Gestalt(OSType s, long *r) { (void)s; *r = sim_gestalt_ppc; return noErr; }
void GetKeys(KeyMap k) { memset(k, 0, sizeof(KeyMap)); }
void SetCursor(void *c) { (void)c; }
static int curseur; static int *pcurseur = &curseur;
CursHandle GetCursor(int16_t id) { (void)id; return (CursHandle)&pcurseur; }
OSErr AEGetParamDesc(AppleEvent *e, AEKeyword k, DescType t, AEDescList *l) { (void)e; (void)k; (void)t; (void)l; return -1; }
OSErr AECountItems(AEDescList *l, long *n) { (void)l; *n = 0; return noErr; }
OSErr AEGetNthPtr(AEDescList *l, long i, DescType t, AEKeyword *k, DescType *ty, void *p, Size m, Size *s)
{ (void)l; (void)i; (void)t; (void)k; (void)ty; (void)p; (void)m; (void)s; return -1; }
OSErr AEDisposeDesc(AEDesc *d) { (void)d; return noErr; }
AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerUPP f) { return f; }
OSErr AEInstallEventHandler(OSType c, OSType i, AEEventHandlerUPP h, long r, Boolean s) { (void)c; (void)i; (void)h; (void)r; (void)s; return noErr; }
OSErr AEProcessAppleEvent(const EventRecord *e) { (void)e; return noErr; }
void SetApplLimit(Ptr p) { (void)p; }
Ptr GetApplLimit(void) { static char z[512 * 1024]; return z + sizeof z; }
void MaxApplZone(void) {}
void MoreMasters(void) {}
void InitGraf(void *p) { (void)p; }
void InitFonts(void) {}
void InitWindows(void) {}
void InitMenus(void) {}
void TEInit(void) {}
void InitDialogs(void *p) { (void)p; }
void FlushEvents(uint16_t a, uint16_t b) { (void)a; (void)b; }
