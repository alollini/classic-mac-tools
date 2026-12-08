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

/* Écrit toute la fourche (f, n octets ; n = 0 : vidée), la relit, met ou
 * ôte le drapeau « icône personnalisée » (icone), remet la date de
 * modification. Échec : secours (ns octets) remis s'il y en a un, sinon
 * fourche vidée et drapeau ôté. */
static OSErr ecrire_fourche(const FSSpec *fs, const unsigned char *f, long n, Boolean icone,
                            const unsigned char *secours, long ns)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned long date;
    unsigned char *relu = NULL;
    short ref;
    long k = n;
    OSErr e, e2;
    Boolean remis = false;

    if ((e = infos(fs, &pb, nom)) != noErr) return e;
    if (pb.hFileInfo.ioFlAttrib & 0x01) return fLckdErr;        /* verrouillé : on n'y touche pas */
    date = pb.hFileInfo.ioFlMdDat;

    if ((e = FSpOpenRF(fs, fsRdWrPerm, &ref)) != noErr) return e;
    e = SetFPos(ref, fsFromStart, 0);
    if (!e && n) e = FSWrite(ref, &k, f);
    if (!e && k != n) e = ioErr;
    if (!e) e = SetEOF(ref, n);
    FSClose(ref);
    FlushVol(NULL, fs->vRefNum);
    if (!e && n) {                                              /* relecture après fermeture */
        relu = (unsigned char *)cv_mem_malloc((size_t)n);
        if (!relu) e = memFullErr;
        else {
            e = lire_fourche(fs, relu, n);
            if (!e && memcmp(relu, f, (size_t)n)) e = ioErr;
            cv_mem_free(relu);
        }
    }
    if (e && FSpOpenRF(fs, fsRdWrPerm, &ref) == noErr) {         /* l'ancienne fourche, ou rien */
        long m = ns;
        SetFPos(ref, fsFromStart, 0);
        remis = secours && ns > 0 && FSWrite(ref, &m, secours) == noErr && m == ns && SetEOF(ref, ns) == noErr;
        if (!remis) SetEOF(ref, 0);
        FSClose(ref);
    }

    /* drapeau, et date de modification d'origine (l'écriture l'a changée) */
    e2 = infos(fs, &pb, nom);
    if (!e2) {
        pb.hFileInfo.ioDirID = fs->parID;                        /* écrasé par la lecture */
        if (e ? !remis : !icone) pb.hFileInfo.ioFlFndrInfo.fdFlags &= ~kHasCustomIcon;
        else if (!e) pb.hFileInfo.ioFlFndrInfo.fdFlags |= kHasCustomIcon;
        pb.hFileInfo.ioFlMdDat = date;
        e2 = PBSetCatInfoSync(&pb);
    }
    FlushVol(NULL, fs->vRefNum);
    if (!e && !e2) prevenir_finder(fs);
    return e ? e : e2;
}

OSErr cv_icone_poser(const FSSpec *fs, const unsigned char *f, long n)
{
    if (n <= 0 || n > CV_ICONE_MAX) return paramErr;
    return ecrire_fourche(fs, f, n, true, NULL, 0);
}

OSErr cv_fourche_vider(const FSSpec *fs) { return ecrire_fourche(fs, NULL, 0, false, NULL, 0); }

long cv_fourche_longueur(const FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    return infos(fs, &pb, nom) ? 0 : pb.hFileInfo.ioFlRLgLen;
}

#define FOURCHE_MAX (16L * 1024 * 1024)                          /* au-delà : on n'y touche pas */

/* Fourche entière en mémoire (cv_mem_malloc) ; *n = 0 si vide */
static OSErr fourche_entiere(const FSSpec *fs, unsigned char **b, long *n)
{
    *b = NULL;
    *n = cv_fourche_longueur(fs);
    if (*n <= 0) { *n = 0; return noErr; }
    if (*n > FOURCHE_MAX) return paramErr;
    *b = (unsigned char *)cv_mem_malloc((size_t)*n);
    if (!*b) return memFullErr;
    if (lire_fourche(fs, *b, *n)) { cv_mem_free(*b); *b = NULL; return ioErr; }
    return noErr;
}

OSErr cv_fourche_lire(const FSSpec *fs, unsigned char **b, long *n) { return fourche_entiere(fs, b, n); }

OSErr cv_icone_ajouter(const FSSpec *fs, const unsigned char *f, long n)
{
    unsigned char *a, *o;
    long na;
    size_t no;
    OSErr e;
    if (n <= 0 || n > CV_ICONE_MAX) return paramErr;
    if ((e = fourche_entiere(fs, &a, &na)) != noErr) return e;
    no = cv_fourche_fusion(a, (size_t)na, f, (size_t)n, &o);
    if (!no) { cv_mem_free(a); return paramErr; }                /* fourche illisible : intacte */
    e = ecrire_fourche(fs, o, (long)no, true, a, na);
    cv_mem_free(o);
    cv_mem_free(a);
    return e;
}

Boolean cv_icone_seule_mac(const FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned char *b;
    long n;
    Boolean oui = false;
    if (infos(fs, &pb, nom) || !(pb.hFileInfo.ioFlFndrInfo.fdFlags & kHasCustomIcon)) return false;
    n = pb.hFileInfo.ioFlRLgLen;
    if (n < 16 || n > CV_ICONE_MAX) return false;                /* la nôtre seule : moins de 5 Ko */
    b = (unsigned char *)cv_mem_malloc((size_t)n);
    if (!b) return false;
    if (lire_fourche(fs, b, n) == noErr) oui = cv_icone_seule(b, (size_t)n) != 0;
    cv_mem_free(b);
    return oui;
}

Boolean cv_fourche_egale(const FSSpec *fs, const unsigned char *f, long n)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned char *b;
    Boolean oui = false;
    if (infos(fs, &pb, nom) || !(pb.hFileInfo.ioFlFndrInfo.fdFlags & kHasCustomIcon)) return false;
    if (n <= 0 || pb.hFileInfo.ioFlRLgLen != n) return false;
    b = (unsigned char *)cv_mem_malloc((size_t)n);
    if (!b) return false;
    if (lire_fourche(fs, b, n) == noErr) oui = memcmp(b, f, (size_t)n) == 0;
    cv_mem_free(b);
    return oui;
}

Boolean cv_icone_marquee_mac(const FSSpec *fs)
{
    CInfoPBRec pb;
    Str63 nom;
    unsigned char *b;
    long n;
    Boolean oui = false;
    if (infos(fs, &pb, nom) || !(pb.hFileInfo.ioFlFndrInfo.fdFlags & kHasCustomIcon)) return false;
    n = pb.hFileInfo.ioFlRLgLen;
    if (n < 16 || n > FOURCHE_MAX) return false;
    b = (unsigned char *)cv_mem_malloc((size_t)n);
    if (!b) return false;
    if (lire_fourche(fs, b, n) == noErr) oui = cv_icone_bas_rouge(b, (size_t)n) != 0;
    cv_mem_free(b);
    return oui;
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
    if (n < 16 || n > FOURCHE_MAX) return false;               /* d5 : grosses fourches des GIF comprises */
    b = (unsigned char *)cv_mem_malloc((size_t)n);
    if (!b) return false;
    if (lire_fourche(fs, b, n) == noErr) oui = cv_icone_presente(b, (size_t)n) != 0;
    cv_mem_free(b);
    return oui;
}
