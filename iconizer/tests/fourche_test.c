/* fourche_test.c - cv_icone_mac.c sur un File Manager simulé (voir fourche.sh).
 * Vérifie : fourche écrite et relue, drapeau « icône perso », date de
 * modification du fichier rendue, dossier daté pour le Finder, fichier de
 * données jamais touché ; disque plein ou relecture fausse -> fourche vidée,
 * drapeau ôté ; fichier verrouillé -> rien ne change ; cv_icone_deja. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Files.h"
#include "Finder.h"
#include "OSUtils.h"
#include "cv_icone.h"
#include "cv_icone_mac.h"

void *cv_mem_malloc(size_t n) { return malloc(n ? n : 1); }
void  cv_mem_free(void *p) { free(p); }

/* Un volume, un dossier (n° 2), un fichier */
static struct { unsigned char nom[64]; unsigned char data[100], rsrc[70000]; long nr, pos;
                uint16_t drapeaux; int8_t attrib; uint32_t cree, modif; int ouvert, perm; } F;
static uint32_t date_dossier = 1000, horloge = 5000;
static long plein_apres = -1;          /* disque plein au-delà de tant d'octets de fourche */
static int relecture_fausse = 0, ecritures_donnees = 0;

void GetDateTime(unsigned long *s) { *s = horloge; }
static int le_fichier(const unsigned char *n) { return n && n[0] && !memcmp(n, F.nom, (size_t)n[0] + 1); }

OSErr PBGetCatInfoSync(CInfoPBRec *pb)
{
    if (pb->hFileInfo.ioFDirIndex == -1 || !pb->hFileInfo.ioNamePtr || !pb->hFileInfo.ioNamePtr[0]) {
        if (pb->dirInfo.ioDrDirID != 2) return fnfErr;
        if (pb->dirInfo.ioNamePtr) memcpy(pb->dirInfo.ioNamePtr, "\7Dossier", 8);
        pb->dirInfo.ioFlAttrib = 0x10;
        pb->dirInfo.ioDrMdDat = date_dossier;
        pb->dirInfo.ioDrDirID = 2;
        return noErr;
    }
    if (pb->hFileInfo.ioDirID != 2 || !le_fichier(pb->hFileInfo.ioNamePtr)) return fnfErr;
    pb->hFileInfo.ioFlAttrib = F.attrib;
    pb->hFileInfo.ioFlFndrInfo.fdFlags = F.drapeaux;
    pb->hFileInfo.ioFlRLgLen = (int32_t)F.nr;
    pb->hFileInfo.ioFlCrDat = F.cree;
    pb->hFileInfo.ioFlMdDat = F.modif;
    pb->hFileInfo.ioDirID = 77;                       /* comme le vrai : le n° du fichier */
    return noErr;
}

OSErr PBSetCatInfoSync(CInfoPBRec *pb)
{
    if (!pb->hFileInfo.ioNamePtr || !pb->hFileInfo.ioNamePtr[0]) {
        if (pb->dirInfo.ioDrDirID != 2) return fnfErr;
        date_dossier = pb->dirInfo.ioDrMdDat;
        return noErr;
    }
    if (pb->hFileInfo.ioDirID != 2 || !le_fichier(pb->hFileInfo.ioNamePtr)) return fnfErr;
    if (F.attrib & 1) return fLckdErr;
    F.drapeaux = pb->hFileInfo.ioFlFndrInfo.fdFlags;
    F.cree = pb->hFileInfo.ioFlCrDat;
    F.modif = pb->hFileInfo.ioFlMdDat;
    return noErr;
}

OSErr FSpOpenRF(const FSSpec *fs, int8_t perm, int16_t *ref)
{
    if (fs->parID != 2 || !le_fichier(fs->name)) return fnfErr;
    if ((perm & 2) && (F.attrib & 1)) return permErr;
    F.ouvert = 1; F.perm = perm; F.pos = 0; *ref = 9;
    return noErr;
}
OSErr FSRead(int16_t ref, long *n, void *p)
{
    long reste = F.nr - F.pos;
    if (ref != 9 || !F.ouvert) return paramErr;
    if (*n > reste) *n = reste;
    memcpy(p, F.rsrc + F.pos, (size_t)*n);
    if (relecture_fausse && *n > 300) { ((unsigned char *)p)[300] ^= 1; relecture_fausse = 0; }
    F.pos += *n;
    return F.pos >= F.nr && *n == 0 ? eofErr : noErr;
}
OSErr FSWrite(int16_t ref, long *n, const void *p)
{
    long k = *n;
    if (ref != 9 || !F.ouvert || !(F.perm & 2)) return wPrErr;
    if (plein_apres >= 0 && F.pos + k > plein_apres) k = plein_apres - F.pos;
    memcpy(F.rsrc + F.pos, p, (size_t)k);
    F.pos += k;
    if (F.pos > F.nr) F.nr = F.pos;
    F.modif = horloge;                                 /* le File Manager date l'écriture */
    if (k < *n) { *n = k; return dskFulErr; }
    return noErr;
}
OSErr SetFPos(int16_t ref, int16_t mode, long pos) { (void)mode; if (ref != 9) return paramErr; F.pos = pos; return noErr; }
OSErr SetEOF(int16_t ref, long n) { if (ref != 9 || !(F.perm & 2)) return wPrErr; F.nr = n; F.modif = horloge; return noErr; }
OSErr FSClose(int16_t ref) { (void)ref; F.ouvert = 0; return noErr; }
OSErr FlushVol(void *nom, int16_t vref) { (void)nom; (void)vref; return noErr; }

static int echecs;
#define VERIFIE(c, m) do { if (c) printf("ok   : %s\n", m); else { printf("ÉCHEC : %s\n", m); echecs++; } } while (0)

static void neuf(const char *ancienne_fourche)
{
    memset(&F, 0, sizeof F);
    memcpy(F.nom, "\x0bpatch12.jpg", 12);
    memcpy(F.data, "\xFF\xD8 donnees JPEG", 16);
    F.cree = 100; F.modif = 200; date_dossier = 1000;
    if (ancienne_fourche) { F.nr = (long)strlen(ancienne_fourche); memcpy(F.rsrc, ancienne_fourche, (size_t)F.nr); }
}

int main(void)
{
    unsigned char px[64 * 40 * 3], f[CV_ICONE_MAX], donnees[100];
    FSSpec fs;
    long n, i;
    OSErr e;

    for (i = 0; i < (long)sizeof px; i++) px[i] = (unsigned char)(i * 7);
    n = (long)cv_icone(px, 64, 40, 3, f);
    fs.vRefNum = -1; fs.parID = 2; memcpy(fs.name, "\x0bpatch12.jpg", 12);

    neuf("ancienne fourche de Photoshop, a remplacer");
    memcpy(donnees, F.data, sizeof donnees);
    VERIFIE(!cv_icone_deja(&fs), "fichier neuf : pas d'icône");
    e = cv_icone_poser(&fs, f, n);
    VERIFIE(e == noErr, "icône posée");
    VERIFIE(F.nr == n && !memcmp(F.rsrc, f, (size_t)n), "fourche = celle fabriquée, l'ancienne remplacée en entier");
    VERIFIE(F.drapeaux & kHasCustomIcon, "drapeau « icône personnalisée » mis");
    VERIFIE(F.modif == 200 && F.cree == 100, "dates de création et de modification inchangées");
    VERIFIE(!memcmp(donnees, F.data, sizeof donnees) && !ecritures_donnees, "fichier de données intact");
    VERIFIE(date_dossier == horloge, "dossier daté de maintenant (le Finder relit la fenêtre)");
    VERIFIE(cv_icone_deja(&fs), "cv_icone_deja : oui");
    date_dossier = horloge;
    cv_icone_poser(&fs, f, n);
    VERIFIE(date_dossier == horloge, "deuxième pose dans la même seconde : le dossier n'avance pas");

    neuf("vieille");
    plein_apres = 1000;
    e = cv_icone_poser(&fs, f, n);
    VERIFIE(e == dskFulErr && F.nr == 0 && !(F.drapeaux & kHasCustomIcon) && F.modif == 200,
            "disque plein : erreur, fourche vidée, pas de drapeau, date rendue");
    VERIFIE(date_dossier == 1000, "disque plein : dossier non daté");
    plein_apres = -1;

    neuf(NULL);
    F.drapeaux = kHasCustomIcon;
    relecture_fausse = 1;
    e = cv_icone_poser(&fs, f, n);
    VERIFIE(e == ioErr && F.nr == 0 && !(F.drapeaux & kHasCustomIcon), "relecture différente : fourche vidée, drapeau ôté");

    neuf("fourche d'origine");
    F.attrib = 1;
    e = cv_icone_poser(&fs, f, n);
    VERIFIE(e == fLckdErr && F.nr == 17 && !memcmp(F.rsrc, "fourche d'origine", 17) && F.modif == 200,
            "fichier verrouillé : rien ne change");

    neuf(NULL);
    memcpy(F.rsrc, f, (size_t)n); F.nr = n;
    VERIFIE(!cv_icone_deja(&fs), "icône présente mais drapeau absent : à reposer");
    F.drapeaux = kHasCustomIcon; F.rsrc[273] = 0x7F;      /* longueur de l'ICN# hors de l'icns */
    VERIFIE(!cv_icone_deja(&fs), "fourche abîmée (longueur fausse) : à reposer");
    F.rsrc[273] = 0; F.nr = n - 20;
    VERIFIE(!cv_icone_deja(&fs), "fourche coupée : à reposer");

    printf(echecs ? "\n%d ÉCHEC(S)\n" : "\nTOUT EST BON\n", echecs);
    return echecs != 0;
}
