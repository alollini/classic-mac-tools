/* conv.c - voir conv.h */
#include <Files.h>
#include <Folders.h>
#include <Processes.h>
#include <AppleEvents.h>
#include <Script.h>
#include <StringCompare.h>
#include <Finder.h>
#include <string.h>
#include <stdlib.h>
#include "conv.h"
#include "format.h"
#include "journal.h"
#include "texte.h"

#define CREATEUR 'Plum'
#define P(s) ((ConstStr255Param)(s))

static short gVRef;
static long  gDir;
static ConvInfo *gCache;          /* fichiers déjà validés : relus seulement s'ils changent */
static int gNCache;

/* --- Outils --------------------------------------------------------------- */

static OSErr dossier_dans(short vref, long parent, ConstStr255Param nom, short *v, long *dir)
{
    CInfoPBRec pb;
    FSSpec fs;
    OSErr e = FSMakeFSSpec(vref, parent, nom, &fs);
    if (e == fnfErr) {
        e = FSpDirCreate(&fs, smSystemScript, dir);
        if (!e) *v = fs.vRefNum;
        return e;
    }
    if (e) return e;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = fs.name;
    pb.dirInfo.ioVRefNum = fs.vRefNum;
    pb.dirInfo.ioDrDirID = fs.parID;
    e = PBGetCatInfoSync(&pb);
    if (e) return e;
    if (!(pb.dirInfo.ioFlAttrib & ioDirMask)) return dupFNErr;     /* un fichier porte ce nom */
    *v = fs.vRefNum;
    *dir = pb.dirInfo.ioDrDirID;
    return noErr;
}

static OSErr infos(const FSSpec *fs, unsigned long *date, long *taille)
{
    CInfoPBRec pb;
    Str63 nom;
    OSErr e;
    memcpy(nom, fs->name, fs->name[0] + 1);
    memset(&pb, 0, sizeof pb);
    pb.hFileInfo.ioNamePtr = nom;
    pb.hFileInfo.ioVRefNum = fs->vRefNum;
    pb.hFileInfo.ioDirID = fs->parID;
    e = PBGetCatInfoSync(&pb);
    if (e) return e;
    if (date) *date = pb.hFileInfo.ioFlMdDat;
    if (taille) *taille = pb.hFileInfo.ioFlLgLen;
    return noErr;
}

static OSErr lire_tout(const FSSpec *fs, char **d, long *n)
{
    short ref;
    long eof = 0;
    OSErr e = FSpOpenDF(fs, fsRdPerm, &ref);
    *d = NULL; *n = 0;
    if (e) return e;
    GetEOF(ref, &eof);
    if (eof > FMT_TAILLE_MAX) { FSClose(ref); return -2; }
    *d = (char *)malloc((size_t)eof + 1);
    if (!*d) { FSClose(ref); return memFullErr; }
    e = eof ? FSRead(ref, &eof, *d) : noErr;
    FSClose(ref);
    if (e && e != eofErr) { free(*d); *d = NULL; return e; }
    (*d)[eof] = 0;
    *n = eof;
    return noErr;
}

static OSErr ecrire_ouvert(short ref, const char *d, long n)
{
    long lg = n;
    OSErr e = SetFPos(ref, fsFromStart, 0);
    if (!e && n) e = FSWrite(ref, &lg, d);
    if (!e) e = SetEOF(ref, n);
    return e;
}

/* Réécrit un fichier sans risque : copie à côté, puis échange des contenus.
 * (Volume qui ne sait pas échanger : écriture sur place.) Un « Plume
 * temporaire » resté après un plantage est ignoré par la liste. */
static OSErr ecrire_tout(const FSSpec *fs, const char *d, long n)
{
    FSSpec tmp;
    short ref;
    OSErr e;
    FSMakeFSSpec(fs->vRefNum, fs->parID, P("\pPlume temporaire"), &tmp);
    FSpDelete(&tmp);
    if (!FSpCreate(&tmp, CREATEUR, 'TEXT', smSystemScript)) {
        if (!FSpOpenDF(&tmp, fsRdWrPerm, &ref)) {
            e = ecrire_ouvert(ref, d, n);
            FSClose(ref);
            if (!e && !FSpExchangeFiles(&tmp, fs)) { FSpDelete(&tmp); return noErr; }
        }
        FSpDelete(&tmp);
    }
    e = FSpOpenDF(fs, fsRdWrPerm, &ref);
    if (e) return e;
    e = ecrire_ouvert(ref, d, n);
    FSClose(ref);
    return e;
}

static void vers_pascal(const unsigned char *c, size_t n, unsigned char p[32])
{
    if (n > 31) n = 31;
    p[0] = (unsigned char)n;
    memcpy(p + 1, c, n);
}

static Boolean memes(const unsigned char *a, const unsigned char *b)
{
    return a[0] == b[0] && !memcmp(a + 1, b + 1, a[0]);
}

/* Nom conforme : racine[-k].txt, sans écraser un autre fichier. */
static OSErr renommer(FSSpec *fs)
{
    size_t sl = fmt_racine(fs->name + 1, fs->name[0]);
    int k;
    for (k = 1; k < 100; k++) {
        unsigned char c[32], nv[32];
        FSSpec t;
        OSErr e;
        vers_pascal(c, fmt_nom31(fs->name + 1, sl, 1, k, c), nv);
        if (memes(nv, fs->name)) return noErr;
        if (EqualString(nv, fs->name, false, true)) e = fnfErr;    /* seule la casse change */
        else e = FSMakeFSSpec(fs->vRefNum, fs->parID, nv, &t);
        if (e == fnfErr) {
            e = FSpRename(fs, nv);
            if (!e) memcpy(fs->name, nv, nv[0] + 1);
            return e;
        }
        if (e) return e;
    }
    return dupFNErr;
}

static void type_createur(const FSSpec *fs)
{
    FInfo fi;
    if (FSpGetFInfo(fs, &fi)) return;
    if (fi.fdType == 'TEXT' && fi.fdCreator == CREATEUR) return;
    fi.fdType = 'TEXT';
    fi.fdCreator = CREATEUR;
    FSpSetFInfo(fs, &fi);
}

/* 0 : valide (nom, date, taille à jour) ; 1 : pas du texte ; 2 : trop gros ; autre : erreur */
static int valider(ConvInfo *c)
{
    FSSpec fs;
    char *d, *o;
    long n;
    size_t on;
    int change;
    OSErr e = FSMakeFSSpec(gVRef, gDir, c->nom, &fs);
    if (e) return e;
    e = lire_tout(&fs, &d, &n);
    if (e == -2) return 2;
    if (e) return e;
    if (!fmt_est_texte((unsigned char *)d, (size_t)n)) { free(d); return 1; }
    o = fmt_normaliser((unsigned char *)d, (size_t)n, &on, &change);
    free(d);
    if (!o) return memFullErr;
    if (change) {
        e = ecrire_tout(&fs, o, (long)on);
        journal_n("Conversation convertie en UTF-8, octets :", (long)on);
    }
    free(o);
    if (e) return e;
    e = renommer(&fs);
    if (e) return e;
    type_createur(&fs);
    memcpy(c->nom, fs.name, fs.name[0] + 1);
    return infos(&fs, &c->date, &c->taille);
}

static int extension_texte(const unsigned char *p)
{
    static const char *const ext[] = { ".txt", ".text", ".md", ".markdown" };
    int i;
    for (i = 0; i < 4; i++) {
        size_t k, l = strlen(ext[i]);
        if (p[0] < l) continue;
        for (k = 0; k < l; k++) {
            unsigned char c = p[p[0] - l + 1 + k];
            if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
            if (c != (unsigned char)ext[i][k]) break;
        }
        if (k == l) return 1;
    }
    return 0;
}

static int plus_recent(const ConvInfo *x, const ConvInfo *y)
{
    if (x->date != y->date) return x->date > y->date ? -1 : 1;
    return RelString(x->nom, y->nom, false, true);
}

/* Tri par insertion : quelques dizaines de conversations, sans qsort (15 Ko) */
static void trier(ConvInfo *l, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        ConvInfo c = l[i];
        for (j = i; j > 0 && plus_recent(&c, &l[j - 1]) < 0; j--) l[j] = l[j - 1];
        l[j] = c;
    }
}

/* Après une écriture de Plume : la liste n'a pas à relire ce fichier */
static void cache_noter(const FSSpec *fs)
{
    int j;
    for (j = 0; j < gNCache; j++)
        if (memes(gCache[j].nom, fs->name)) { infos(fs, &gCache[j].date, &gCache[j].taille); return; }
}

/* --- Interface ------------------------------------------------------------ */

OSErr conv_init(void)
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    FSSpec app;
    OSErr e;
    short v;
    long d;
    psn.highLongOfPSN = 0;
    psn.lowLongOfPSN = kCurrentProcess;
    memset(&info, 0, sizeof info);
    info.processInfoLength = sizeof info;
    info.processAppSpec = &app;
    e = GetProcessInformation(&psn, &info);
    if (!e) e = dossier_dans(app.vRefNum, app.parID, P("\pPlume Conversations"), &gVRef, &gDir);
    if (!e) return noErr;
    journal_n("Dossier à côté de l'application impossible, erreur", e);
    e = FindFolder(kOnSystemDisk, kDocumentsFolderType, kCreateFolder, &v, &d);
    if (!e) e = dossier_dans(v, d, P("\pPlume Conversations"), &gVRef, &gDir);
    return e;
}

OSErr conv_scanner(ConvInfo **liste, int *n, int *ignores)
{
    ConvInfo *l = NULL;
    int cap = 0, nb = 0, i, k;
    short idx;
    *liste = NULL; *n = 0; *ignores = 0;
    for (idx = 1; ; idx++) {
        CInfoPBRec pb;
        Str63 nom;
        unsigned short dr;
        OSType ty;
        memset(&pb, 0, sizeof pb);
        pb.hFileInfo.ioNamePtr = nom;
        pb.hFileInfo.ioVRefNum = gVRef;
        pb.hFileInfo.ioDirID = gDir;
        pb.hFileInfo.ioFDirIndex = idx;
        if (PBGetCatInfoSync(&pb)) break;
        if (pb.hFileInfo.ioFlAttrib & ioDirMask) continue;
        dr = pb.hFileInfo.ioFlFndrInfo.fdFlags;
        ty = pb.hFileInfo.ioFlFndrInfo.fdType;
        if ((dr & kIsInvisible) || nom[0] == 0 || nom[0] > 31 || nom[1] == '.'
            || memes(nom, P("\pIcon\r")) || memes(nom, P("\pPlume temporaire"))) continue;
        if (ty != 'TEXT' && !extension_texte(nom)) { (*ignores)++; continue; }
        if (nb >= cap) {
            ConvInfo *q = (ConvInfo *)realloc(l, (size_t)(cap ? cap * 2 : 32) * sizeof(ConvInfo));
            if (!q) { free(l); return memFullErr; }
            l = q; cap = cap ? cap * 2 : 32;
        }
        memcpy(l[nb].nom, nom, nom[0] + 1);
        l[nb].date = pb.hFileInfo.ioFlMdDat;
        l[nb].taille = pb.hFileInfo.ioFlLgLen;
        nb++;
    }
    /* validation, après l'énumération (un renommage décale les indices) */
    for (i = 0, k = 0; i < nb; i++) {
        int j, deja = 0, r;
        for (j = 0; j < gNCache; j++)
            if (memes(gCache[j].nom, l[i].nom) && gCache[j].date == l[i].date &&
                gCache[j].taille == l[i].taille) { deja = 1; break; }
        r = deja ? 0 : valider(&l[i]);
        if (r == 0) l[k++] = l[i];
        else {
            char m[160];
            size_t o;
            (*ignores)++;
            strcpy(m, r == 1 ? "Ignoré (pas du texte) : " : r == 2 ? "Ignoré (plus de 128 Ko) : " :
                              "Ignoré (erreur) : ");
            o = strlen(m);
            mr_vers_utf8(l[i].nom + 1, l[i].nom[0], m + o, sizeof m - o);
            if (r == 1 || r == 2) journal(m); else journal_n(m, r);
        }
    }
    nb = k;
    trier(l, nb);
    free(gCache);
    gCache = NULL; gNCache = 0;
    if (nb) {
        gCache = (ConvInfo *)malloc((size_t)nb * sizeof(ConvInfo));
        if (gCache) { memcpy(gCache, l, (size_t)nb * sizeof(ConvInfo)); gNCache = nb; }
    }
    *liste = l;
    *n = nb;
    return noErr;
}

OSErr conv_lire(const unsigned char *nom, char **u8, long *n, unsigned long *date)
{
    FSSpec fs;
    char *d, *o;
    long dn;
    size_t on;
    int change;
    OSErr e = FSMakeFSSpec(gVRef, gDir, nom, &fs);
    *u8 = NULL; *n = 0;
    if (e) return e;
    e = lire_tout(&fs, &d, &dn);
    if (e) return e == -2 ? (OSErr)memFullErr : e;
    o = fmt_normaliser((unsigned char *)d, (size_t)dn, &on, &change);   /* modifié entre-temps ailleurs ? */
    free(d);
    if (!o) return memFullErr;
    if (change) ecrire_tout(&fs, o, (long)on);
    *u8 = o;
    *n = (long)on;
    return infos(&fs, date, NULL);
}

OSErr conv_ajouter(const unsigned char *nom, const char *u8, long n, unsigned long *date)
{
    FSSpec fs;
    short ref;
    long lg = n;
    OSErr e = FSMakeFSSpec(gVRef, gDir, nom, &fs);
    if (e) return e;
    e = FSpOpenDF(&fs, fsRdWrPerm, &ref);
    if (e) return e;
    e = SetFPos(ref, fsFromLEOF, 0);
    if (!e && n) e = FSWrite(ref, &lg, u8);
    FSClose(ref);
    if (!e) e = infos(&fs, date, NULL);
    if (!e) cache_noter(&fs);
    return e;
}

OSErr conv_creer(const unsigned char *racine, size_t sl, int suite,
                 const char *u8, long n, unsigned char nom[32])
{
    int k;
    for (k = 1; k < 100; k++) {
        unsigned char c[32];
        FSSpec fs;
        short ref;
        OSErr e;
        vers_pascal(c, fmt_nom31(racine, sl, suite, k, c), nom);
        e = FSMakeFSSpec(gVRef, gDir, nom, &fs);
        if (e == noErr) continue;
        if (e != fnfErr) return e;
        e = FSpCreate(&fs, CREATEUR, 'TEXT', smSystemScript);
        if (e) return e;
        e = FSpOpenDF(&fs, fsRdWrPerm, &ref);
        if (e) return e;
        e = ecrire_ouvert(ref, u8, n);
        FSClose(ref);
        return e;
    }
    return dupFNErr;
}

OSErr conv_importer(const FSSpec *src, unsigned char nom[32])
{
    char *d, *o;
    long n;
    size_t on, sl;
    int change, k;
    OSErr e;

    if (src->parID == gDir) {                    /* déjà dans le dossier ? */
        FSSpec ici;
        if (!FSMakeFSSpec(gVRef, gDir, src->name, &ici) && ici.vRefNum == src->vRefNum) {
            ConvInfo c;
            memcpy(c.nom, src->name, src->name[0] + 1);
            e = (OSErr)valider(&c);
            if (!e) memcpy(nom, c.nom, c.nom[0] + 1);
            return e;
        }
    }
    e = lire_tout(src, &d, &n);
    if (e == -2) return 2;
    if (e) return e;
    if (!fmt_est_texte((unsigned char *)d, (size_t)n)) { free(d); return 1; }
    o = fmt_normaliser((unsigned char *)d, (size_t)n, &on, &change);
    free(d);
    if (!o) return memFullErr;
    sl = fmt_racine(src->name + 1, src->name[0]);
    for (k = 1; k < 100; k++) {
        unsigned char c[32];
        FSSpec fs;
        short ref;
        vers_pascal(c, fmt_nom31(src->name + 1, sl, 1, k, c), nom);
        e = FSMakeFSSpec(gVRef, gDir, nom, &fs);
        if (e == noErr) {                        /* même nom : même contenu ? */
            char *x;
            long xn;
            if (!lire_tout(&fs, &x, &xn)) {
                int pareil = (size_t)xn == on && !memcmp(x, o, on);
                free(x);
                if (pareil) { free(o); type_createur(&fs); return noErr; }
            }
            continue;
        }
        if (e != fnfErr) break;
        e = FSpCreate(&fs, CREATEUR, 'TEXT', smSystemScript);
        if (!e) e = FSpOpenDF(&fs, fsRdWrPerm, &ref);
        if (!e) { e = ecrire_ouvert(ref, o, (long)on); FSClose(ref); }
        free(o);
        return e;
    }
    free(o);
    return e ? e : dupFNErr;
}

OSErr conv_montrer_dossier(void)
{
    AEAddressDesc cible;
    AppleEvent ae, rep;
    AEDescList liste;
    FSSpec fs;
    OSType finder = 'MACS';
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    OSErr e = FSMakeFSSpec(gVRef, gDir, P("\p"), &fs);       /* le dossier lui-même */
    if (e) return e;
    e = AECreateDesc(typeApplSignature, &finder, sizeof finder, &cible);
    if (e) return e;
    e = AECreateAppleEvent(kCoreEventClass, kAEOpenDocuments, &cible, kAutoGenerateReturnID,
                           kAnyTransactionID, &ae);
    AEDisposeDesc(&cible);
    if (e) return e;
    e = AECreateList(NULL, 0, false, &liste);
    if (!e) {
        e = AEPutPtr(&liste, 1, typeFSS, &fs, sizeof fs);
        if (!e) e = AEPutParamDesc(&ae, keyDirectObject, &liste);
        AEDisposeDesc(&liste);
    }
    if (!e) e = AESend(&ae, &rep, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
    AEDisposeDesc(&ae);
    /* le Finder au premier plan, pour voir la fenêtre */
    psn.highLongOfPSN = 0; psn.lowLongOfPSN = kNoProcess;
    while (!GetNextProcess(&psn)) {
        memset(&info, 0, sizeof info);
        info.processInfoLength = sizeof info;
        if (!GetProcessInformation(&psn, &info) && info.processSignature == 'MACS' &&
            info.processType == 'FNDR') { SetFrontProcess(&psn); break; }
    }
    return e;
}
