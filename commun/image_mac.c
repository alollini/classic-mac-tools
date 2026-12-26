/* image_mac.c - voir image_mac.h (venu de l'onglet Images de Plume, d12 à d23) */
#include <Script.h>
#ifndef IMAGE_ESSAI            /* essais hors Mac */
#include <AppleEvents.h>
#include <Aliases.h>
#include <FinderRegistry.h>
#include <Gestalt.h>
#endif
#include <string.h>
#include <stdlib.h>
#include "image_mac.h"
#include "cv_icone_mac.h"
#include "cv_jpeg.h"
#include "cv_mem_mac.h"
#include "../plume/src/journal.h"

#define CREATEUR '8BIM'
#define TAMPON   65536L

/* Encodeur JPEG : AltiVec sur G4 et G5, s'il calcule juste (certains émulateurs se
 * trompent : une image d'essai le dit). Fait une fois, au lancement ou au premier WebP. */
void image_encodeur(void)
{
    static int fait;
    int c;
    if (fait) return;
    fait = 1;
#ifndef IMAGE_ESSAI
    {
        long f = 0;
        cv_altivec = Gestalt(gestaltPowerPCProcessorFeatures, &f) == noErr && (f & (1L << gestaltPowerPCHasVectorInstructions)) != 0;
    }
#endif
    journal(cv_altivec ? "AltiVec présent." : "Pas d'AltiVec.");
    c = cv_jpeg_controler();
    if (c & 1) journal("AltiVec écarté : l'encodeur JPEG y calcule faux (émulateur).");
    if (c & 2) journal("Encodeur JPEG faux : les WebP seront enregistrés en PNG.");
}

/* Où commence la partie manquante d'une image reçue en partie, en millièmes de
 * sa hauteur ; 1000 : rien ne manque visiblement (fin seule). JPEG ordinaire,
 * PNG, GIF : les octets vont à peu près ligne par ligne ; JPEG progressif : son
 * premier balayage (couleurs moyennes de toute l'image) est-il entier ? */
long image_rouge(const unsigned char *b, size_t n, int type, long attendu)
{
    if (type == CV_JPEG) {
        size_t i = 2;
        int prog = 0;
        while (i + 4 <= n && b[i] == 0xFF) {             /* segments jusqu'au premier balayage */
            unsigned m = b[i + 1];
            if (m == 0xFF) { i++; continue; }
            if (m == 0xC2) prog = 1;
            if (m == 0xDA) {
                const unsigned char *q = b + i + 2, *fin = b + n - 1;
                if (!prog) break;
                while (q < fin && (q = (const unsigned char *)memchr(q, 0xFF, (size_t)(fin - q))) != NULL) {
                    if (q[1] == 0xDA) return 1000;       /* 2e balayage commencé : toutes les lignes sont là */
                    q++;
                }
                return 0;                                /* 1er balayage coupé : presque tout manque */
            }
            i += 2 + (((size_t)b[i + 2] << 8) | b[i + 3]);
        }
    }
    if (attendu <= 0 || (long)n >= attendu) return 1000;
    return (long)((double)n * 1000.0 / (double)attendu);
}

int image_lire(ImageMac *m, const unsigned char *b, size_t n, int coupee, long attendu)
{
    int w, h;
    memset(m, 0, sizeof *m);
    m->rouge = -1; m->b = b; m->n = n;
    m->type = cv_detect(b, n);
    if (coupee && (m->type == CV_WEBP || m->type == CV_NONE || n < 64)) return IMG_COUPEE;     /* rien d'utilisable */
    if (m->type == CV_WEBP) {
        cv_infos inf;
        int r;
        if (cv_webp_infos(b, n, &inf)) return IMG_ILLISIBLE;
        m->besoin = cv_besoin_decodage(&inf, n);
        if (m->besoin - n / 1024 > cv_mem_libre_ko()) return IMG_MEMOIRE;
        r = cv_decode(b, n, CV_WEBP, &m->img);
        if (r) return r == CV_MEMOIRE ? IMG_MEMOIRE : IMG_ILLISIBLE;
        m->b = NULL;
        m->w = m->img.w; m->h = m->img.h;
        image_encodeur();
        m->converti = m->img.alpha || cv_jpeg_faux ? 2 : 1;      /* PNG si l'encodeur JPEG est faux ici */
        m->ext = m->converti == 2 ? "png" : "jpg";
        m->mac = m->converti == 2 ? "PNGf" : "JPEG";
        return IMG_BONNE;
    }
    if (m->type == CV_EPS || !cv_format_accepte(m->type, &m->ext, &m->mac)) return IMG_FORMAT;
    if (!cv_dimensions(b, n, &w, &h)) { m->w = w; m->h = h; }
    if (coupee || !cv_complet(b, n, m->type)) {
        m->incomplet = 1;
        m->rouge = image_rouge(b, n, m->type, attendu);
        if (m->type == CV_JPEG && !(n >= 2 && b[n - 2] == 0xFF && b[n - 1] == 0xD9))           /* refermé par une note */
            m->nn = cv_note_incomplet((unsigned long)n, attendu > 0 ? (unsigned long)attendu : 0, m->note);
        journal_n("Image incomplete, octets recus", (long)n);
        if (attendu > 0) journal_n("  octets annonces", attendu);
    }
    return IMG_BONNE;
}

void image_rendre(ImageMac *m) { cv_free(&m->img); }

int image_disque(short vref, unsigned long octets, unsigned long *ko)
{
    HParamBlockRec pb;
    unsigned long libre;
    memset(&pb, 0, sizeof pb);
    pb.volumeParam.ioVRefNum = vref;
    if (PBHGetVInfoSync(&pb)) return 0;                  /* on ne sait pas : l'écriture le dira */
    if (pb.volumeParam.ioVAtrb & 0x8080) return 1;       /* bit 7 : verrou matériel ; bit 15 : verrou logiciel */
    libre = (unsigned long)pb.volumeParam.ioVFrBlk * ((unsigned long)pb.volumeParam.ioVAlBlkSiz / 512) / 2;
    if (ko) *ko = libre;
    return libre < octets / 1024 + (octets ? 512 : 64) ? 2 : 0;
}

/* --- Nom --------------------------------------------------------------------- */

OSErr image_nom(const char *titre, const char *ext, short vref, long dir, FSSpec *fs)
{
    static const char *const CONNUES[] = { "jpg", "jpeg", "jpe", "jfif", "png", "gif", "webp", "avif", "svg", "tif", "tiff", "bmp" };
    unsigned char mr[256], nom[32], p[33];
    const char *point = strrchr(titre, '.');
    size_t lg = strlen(titre), n, l, k, j;
    char *racine;
    int s;
    OSErr e;
    if (point) for (k = 0; k < sizeof CONNUES / sizeof CONNUES[0]; k++) {
        for (j = 0; CONNUES[k][j] && (point[1 + j] | 32) == CONNUES[k][j]; j++) ;
        if (!CONNUES[k][j] && !point[1 + j]) { lg = (size_t)(point - titre); break; }
    }
    if (!(racine = (char *)malloc(lg + 1))) return memFullErr;
    memcpy(racine, titre, lg); racine[lg] = 0;
    n = cv_utf8_to_macroman(racine, mr, sizeof mr);
    free(racine);
    for (s = 1; s < 1000; s++) {
        l = cv_name31(mr, n, s, ext, nom);
        p[0] = (unsigned char)l;
        memcpy(p + 1, nom, l);
        e = FSMakeFSSpec(vref, dir, p, fs);
        if (e) return e == fnfErr ? noErr : e;
    }
    return dupFNErr;
}

/* Le nom promis au Finder supposait un format : si l'image en a un autre, son extension suit */
static void extension_corriger(FSSpec *fs, const char *ext)
{
    size_t l = strlen(ext), k = fs->name[0], j;
    unsigned char nom[33];
    FSSpec f;
    int s;
    while (k > 1 && fs->name[k] != '.') k--;
    if (k > 1 && fs->name[0] - k == l && !memcmp(fs->name + k + 1, ext, l)) return;
    if (k <= 1) k = fs->name[0] + 1U;
    for (s = 1; s < 1000; s++) {
        j = cv_name31(fs->name + 1, k - 1, s, ext, nom + 1);
        nom[0] = (unsigned char)j;
        if (FSMakeFSSpec(fs->vRefNum, fs->parID, nom, &f) != fnfErr) continue;
        if (!FSpRename(fs, nom)) memcpy(fs->name, nom, j + 1);
        return;
    }
}

/* --- Icône ------------------------------------------------------------------- */

static long icone_de(ImageMac *m, const unsigned char *rvb, int vw, int vh, unsigned char *f)
{
    long n = 0;
    if (m->type == CV_TIFF) return 0;                    /* fourche d'un TIFF : jamais touchée (règle d'Iconizer) */
    if (rvb) n = (long)(m->rouge < 0 ? cv_icone(rvb, vw, vh, 3, f) : cv_icone_incomplete(rvb, vw, vh, 3, m->rouge * vh / 1000, f));
    if (!n && m->img.px) n = (long)cv_icone(m->img.px, m->img.w, m->img.h, m->img.comp, f);
    if (!n && m->b && m->w && cv_besoin_icone(m->type, (int)m->w, (int)m->h, m->n) - m->n / 1024 < cv_mem_libre_ko()) {
        cv_image im;                                     /* grand JPEG : décodé au 1/8, comme Iconizer */
        long manque = -1;
        memset(&im, 0, sizeof im);
        if (m->type == CV_JPEG ? !cv_decode_icone(m->b, m->n, m->type, &im, &manque) : !m->incomplet && !cv_decode(m->b, m->n, m->type, &im))
            n = (long)(m->rouge < 0 ? cv_icone_forme(im.px, im.w, im.h, im.comp, (int)m->w, (int)m->h, f)
                                    : cv_icone_incomplete_forme(im.px, im.w, im.h, im.comp, (int)m->w, (int)m->h, m->rouge * im.h / 1000, f));
        cv_free(&im);
    }
    if (!n && m->rouge >= 0 && m->w > 0 && m->h > 0 && m->w < 100000L && m->h < 100000L) n = (long)cv_icone_rouge((int)m->w, (int)m->h, f);
    return n;
}

#ifdef IMAGE_ESSAI
#define finder_prevenir(fs) ((void)0)
#else
/* Le Finder a pu voir le fichier avant son icône : il relit ses informations (« sync ») */
static void finder_prevenir(const FSSpec *fs)
{
    OSType finder = 'MACS';
    AEDesc cible;
    AppleEvent ev, rep;
    AliasHandle al;
    if (AECreateDesc(typeApplSignature, &finder, sizeof finder, &cible)) return;
    if (!AECreateAppleEvent(kAEFinderSuite, kAESync, &cible, kAutoGenerateReturnID, kAnyTransactionID, &ev)) {
        if (!NewAlias(NULL, fs, &al)) {
            HLock((Handle)al);
            if (!AEPutParamPtr(&ev, keyDirectObject, typeAlias, *al, GetHandleSize((Handle)al)))
                AESend(&ev, &rep, kAENoReply | kAENeverInteract, kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
            DisposeHandle((Handle)al);
        }
        AEDisposeDesc(&ev);
    }
    AEDisposeDesc(&cible);
}
#endif

/* --- Écriture, par morceaux de 64 Ko ------------------------------------------ */

typedef struct { cv_sortie s; short ref; unsigned char *t; long n; OSErr e; } SortieFichier;

static OSErr vider(SortieFichier *o)
{
    long c = o->n;
    if (!o->n || o->e) return o->e;
    o->e = FSWrite(o->ref, &c, o->t);
    if (!o->e && c != o->n) o->e = ioErr;
    o->n = 0;
    return o->e;
}

static int vers_fichier(cv_sortie *s, const unsigned char *p, size_t n)
{
    SortieFichier *o = (SortieFichier *)s;
    while (n) {
        long k = TAMPON - o->n;
        if ((size_t)k > n) k = (long)n;
        memcpy(o->t + o->n, p, (size_t)k);
        o->n += k; p += k; n -= (size_t)k;
        if (o->n == TAMPON && vider(o)) return -1;
    }
    return 0;
}

static OSErr relire_crc(const FSSpec *fs, unsigned long *crc, unsigned long *total)
{
    short ref;
    long n;
    OSErr e;
    unsigned char *t = (unsigned char *)cv_mem_malloc(TAMPON);
    if (!t) return memFullErr;
    *crc = CV_CRC_DEPART; *total = 0;
    e = FSpOpenDF(fs, fsRdPerm, &ref);
    if (e) { cv_mem_free(t); return e; }
    do {
        n = TAMPON;
        e = FSRead(ref, &n, t);
        if (n > 0) { *crc = cv_crc32(*crc, t, (size_t)n); *total += (unsigned long)n; }
    } while (e == noErr);
    FSClose(ref);
    cv_mem_free(t);
    return e == eofErr ? noErr : e;
}

OSErr image_ecrire(ImageMac *m, FSSpec *fs, int existe, const unsigned char *rvb, int vw, int vh)
{
    static unsigned char icone[CV_ICONE_MAX];
    unsigned long crc = 0, total = 0, crc2, total2;
    long ni = icone_de(m, rvb, vw, vh, icone);
    SortieFichier o;
    OSType type;
    OSErr e = noErr;
    FInfo inf;
    type = ((OSType)m->mac[0] << 24) | ((OSType)m->mac[1] << 16) | ((OSType)m->mac[2] << 8) | (OSType)m->mac[3];
    memset(&o, 0, sizeof o);
    if (!existe && (e = FSpCreate(fs, CREATEUR, type, smSystemScript)) != noErr) return e;
    e = FSpOpenDF(fs, fsRdWrPerm, &o.ref);
    if (e) { FSpDelete(fs); return e; }
    if (existe) SetEOF(o.ref, 0);
    if (m->converti) {
        unsigned long t0 = TickCount();
        o.t = (unsigned char *)cv_mem_malloc(TAMPON);
        if (!o.t) e = memFullErr;
        else {
            int r;
            o.s.ecrire = vers_fichier;
            r = cv_encode_vers(&m->img, m->converti == 2, &o.s);
            if (!r) vider(&o);
            e = o.e ? o.e : r == CV_MEMOIRE ? memFullErr : r ? ioErr : noErr;
            crc = o.s.crc; total = o.s.total;
            cv_mem_free(o.t);
        }
        if (e == memFullErr) m->besoin = cv_besoin_encodage(m->img.w, m->img.h, m->converti == 2);
        journal_n("WebP converti, ms", (long)((TickCount() - t0) * 1000 / 60));
    } else {
        long c = (long)m->n, c2 = (long)m->nn;
        e = FSWrite(o.ref, &c, m->b);
        if (!e && c != (long)m->n) e = ioErr;
        if (!e && m->nn) { e = FSWrite(o.ref, &c2, m->note); if (!e && c2 != (long)m->nn) e = ioErr; }
        crc = cv_crc32(cv_crc32(CV_CRC_DEPART, m->b, m->n), m->note, m->nn); total = (unsigned long)(m->n + m->nn);
    }
    if (!e) e = SetEOF(o.ref, (long)total);
    FSClose(o.ref);
    if (!e) {
        FlushVol(NULL, fs->vRefNum);
        if (relire_crc(fs, &crc2, &total2) || crc2 != crc || total2 != total) e = ioErr;
    }
    if (e) { FSpDelete(fs); return e; }
    if (existe) {
        if (!FSpGetFInfo(fs, &inf)) { inf.fdType = type; inf.fdCreator = CREATEUR; FSpSetFInfo(fs, &inf); }
        extension_corriger(fs, m->ext);
    }
    if (ni) journal(cv_icone_poser(fs, icone, ni) ? "Icône impossible." : "Icône posée.");
    if (existe) finder_prevenir(fs);
    return noErr;
}
