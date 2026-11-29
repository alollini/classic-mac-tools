/* cv_icone_mac.c - pose de l'icône personnalisée (voir cv_icone_mac.h).
 *
 * On écrit la fourche octet par octet plutôt que par le Resource Manager :
 * pas de fichier de ressources ouvert dans la chaîne de l'application, pas
 * de carte à fusionner, et ce sont exactement les octets du kit d'essais
 * (validés sous Mac OS 9.0.4, SheepShaver et Tiger 10.4.11, novembre 2026). */
#include <Files.h>
#include <Finder.h>
#include <OSUtils.h>
#include <string.h>
#include "cv_icone.h"
#include "cv_icone_mac.h"
#include "cv_core.h"

static OSErr infos(const FSSpec *fs, CInfoPBRec *pb, Str63 nom)
{
    memcpy(nom, fs->name, fs->name[0] + 1);
    memset(pb, 0, sizeof *pb);
    pb->hFileInfo.ioNamePtr = nom;
    pb->hFileInfo.ioVRefNum = fs->vRefNum;
    pb->hFileInfo.ioDirID = fs->parID;
    return PBGetCatInfoSync(pb);
}

static OSErr lire_fourche(const FSSpec *fs, unsigned char *b, long n)
{
    short ref;
    long k = n;
    OSErr e = FSpOpenRF(fs, fsRdPerm, &ref);
    if (e) return e;
    e = FSRead(ref, &k, b);
    FSClose(ref);
    return e ? e : (k == n ? noErr : ioErr);
}

/* Dossier parent daté de maintenant : le Finder relit alors la fenêtre
 * (procédé de MoreFiles, « BumpDate »). Une seule fois par seconde. */
static void prevenir_finder(const FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned long maintenant;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = nom;
    pb.dirInfo.ioVRefNum = fs->vRefNum;
    pb.dirInfo.ioDrDirID = fs->parID;
    pb.dirInfo.ioFDirIndex = -1;
    if (PBGetCatInfoSync(&pb)) return;
    GetDateTime(&maintenant);
    if (pb.dirInfo.ioDrMdDat >= maintenant) return;
    pb.dirInfo.ioNamePtr = NULL;
    pb.dirInfo.ioFDirIndex = 0;
    pb.dirInfo.ioDrDirID = fs->parID;
    pb.dirInfo.ioDrMdDat = maintenant;
    PBSetCatInfoSync(&pb);
}

OSErr cv_icone_poser(const FSSpec *fs, const unsigned char *f, long n)
{
    static unsigned char relu[CV_ICONE_MAX];
    CInfoPBRec pb;
    Str63 nom;
    unsigned long date;
    short ref;
    long k = n;
    OSErr e, e2;

    if (n <= 0 || n > CV_ICONE_MAX) return paramErr;
    if ((e = infos(fs, &pb, nom)) != noErr) return e;
    if (pb.hFileInfo.ioFlAttrib & 0x01) return fLckdErr;        /* verrouillé : on n'y touche pas */
    date = pb.hFileInfo.ioFlMdDat;

    if ((e = FSpOpenRF(fs, fsRdWrPerm, &ref)) != noErr) return e;
    e = SetFPos(ref, fsFromStart, 0);
    if (!e) e = FSWrite(ref, &k, f);
    if (!e && k != n) e = ioErr;
    if (!e) e = SetEOF(ref, n);
    FSClose(ref);
    FlushVol(NULL, fs->vRefNum);
    if (!e) e = lire_fourche(fs, relu, n);                      /* relecture après fermeture */
    if (!e && memcmp(relu, f, (size_t)n)) e = ioErr;
    if (e && FSpOpenRF(fs, fsRdWrPerm, &ref) == noErr) { SetEOF(ref, 0); FSClose(ref); }

    /* drapeau, et date de modification d'origine (l'écriture l'a changée) */
    e2 = infos(fs, &pb, nom);
    if (!e2) {
        pb.hFileInfo.ioDirID = fs->parID;                        /* écrasé par la lecture */
        if (e) pb.hFileInfo.ioFlFndrInfo.fdFlags &= ~kHasCustomIcon;
        else pb.hFileInfo.ioFlFndrInfo.fdFlags |= kHasCustomIcon;
        pb.hFileInfo.ioFlMdDat = date;
        e2 = PBSetCatInfoSync(&pb);
    }
    FlushVol(NULL, fs->vRefNum);
    if (!e && !e2) prevenir_finder(fs);
    return e ? e : e2;
}

Boolean cv_icone_deja(const FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned char *b;
    long n;
    Boolean oui = false;
    if (infos(fs, &pb, nom) || !(pb.hFileInfo.ioFlFndrInfo.fdFlags & kHasCustomIcon)) return false;
    n = pb.hFileInfo.ioFlRLgLen;
    if (n < 16 || n > 65536) return false;                     /* la nôtre fait moins de 5 Ko */
    b = (unsigned char *)cv_mem_malloc((size_t)n);
    if (!b) return false;
    if (lire_fourche(fs, b, n) == noErr) oui = cv_icone_presente(b, (size_t)n) != 0;
    cv_mem_free(b);
    return oui;
}
