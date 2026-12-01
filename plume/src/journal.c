/* journal.c - voir journal.h */
#include <Files.h>
#include <Folders.h>
#include <Script.h>
#include <OSUtils.h>
#include <Memory.h>
#include <Timer.h>
#include <Processes.h>
#include <string.h>
#include "journal.h"
#include "texte.h"

int journal_complet = 0;

static short gRef = 0;
static long  gTaille = 0;
#define TAILLE_MAX (64L * 1024)          /* au-delà, on n'écrit plus */

static unsigned char gDetail[6144];      /* détail de la demande en cours, MacRoman */
static long gDetailN;
static long gMemMin = 0x7FFFFFFFL;

void journal_ouvrir(void)
{
    short vref;
    long dir;
    unsigned char nom[64];
    FSSpec fs;
    OSErr e;
    if (FindFolder(kOnSystemDisk, kPreferencesFolderType, kCreateFolder, &vref, &dir)) return;
    nom[0] = (unsigned char)utf8_vers_mr("Plume Journal", 13, nom + 1, sizeof nom - 1);
    e = FSMakeFSSpec(vref, dir, nom, &fs);
    if (e == noErr) {           /* 1.0d18 : la séance d'avant est gardée (une seule) ;
                                   relancer Plume après une panne ne l'efface plus */
        static const char prec[] = "Plume Journal précédent";
        unsigned char nav[64];
        FSSpec av;
        nav[0] = (unsigned char)utf8_vers_mr(prec, sizeof prec - 1, nav + 1, sizeof nav - 1);
        if (FSMakeFSSpec(vref, dir, nav, &av) == noErr) FSpDelete(&av);
        if (FSpRename(&fs, nav) == noErr) e = FSMakeFSSpec(vref, dir, nom, &fs);
    }
    if (e == fnfErr) e = FSpCreate(&fs, 'ttxt', 'TEXT', smSystemScript);
    if (e) return;
    if (FSpOpenDF(&fs, fsRdWrPerm, &gRef)) { gRef = 0; return; }
    SetEOF(gRef, 0);
    gTaille = 0;
    journal("Plume " PLUME_VERSION " lancé.");
}

static void ecrire(const unsigned char *p, long n)
{
    long c = n;
    if (!gRef || gTaille + n > TAILLE_MAX) return;
    FSWrite(gRef, &c, p);
    gTaille += c;
}

/* « hh:mm:ss texte nombre » + CR, en MacRoman */
static long former(unsigned char *ligne, size_t cap, const char *u8, long nombre)
{
    unsigned long s;
    size_t o;
    char t[16];
    int k = 0, neg = 0;
    GetDateTime(&s);
    ligne[0] = (unsigned char)('0' + (s / 3600 % 24) / 10); ligne[1] = (unsigned char)('0' + (s / 3600 % 24) % 10);
    ligne[2] = ':';
    ligne[3] = (unsigned char)('0' + (s / 60 % 60) / 10);   ligne[4] = (unsigned char)('0' + (s / 60 % 60) % 10);
    ligne[5] = ':';
    ligne[6] = (unsigned char)('0' + (s % 60) / 10);        ligne[7] = (unsigned char)('0' + (s % 60) % 10);
    ligne[8] = ' ';
    o = 9 + utf8_vers_mr(u8, strlen(u8), ligne + 9, cap - 40);
    if (nombre != -999999) {
        long v = nombre;
        if (v < 0) { neg = 1; v = -v; }
        do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 15);
        ligne[o++] = ' ';
        if (neg) ligne[o++] = '-';
        while (k) ligne[o++] = (unsigned char)t[--k];
    }
    ligne[o++] = '\r';
    return (long)o;
}

void journal_n(const char *u8, long nombre)
{
    unsigned char ligne[300];
    if (!gRef) return;
    ecrire(ligne, former(ligne, sizeof ligne, u8, nombre));
    FlushVol(NULL, 0);                     /* sur le disque tout de suite (peu de lignes) */
}

void journal(const char *u8) { journal_n(u8, -999999); }

void journal_detail(const char *u8, long nombre)
{
    unsigned char ligne[300];
    long n;
    if (journal_complet) { journal_n(u8, nombre); return; }
    n = former(ligne, sizeof ligne, u8, nombre);
    if (gDetailN + n > (long)sizeof gDetail) {     /* plein : on garde la fin */
        long garde = (long)sizeof gDetail / 2;
        memmove(gDetail, gDetail + gDetailN - garde, (size_t)garde);
        gDetailN = garde;
    }
    memcpy(gDetail + gDetailN, ligne, (size_t)n);
    gDetailN += n;
}

void journal_detail_effacer(void) { gDetailN = 0; }

void journal_detail_ecrire(void)
{
    if (!gRef || !gDetailN) return;
    journal("--- détail de la connexion :");
    ecrire(gDetail, gDetailN);
    journal("--- fin du détail.");
    gDetailN = 0;
}

unsigned long journal_us(void)
{
    UnsignedWide t;
    Microseconds(&t);
    return t.lo;                           /* écarts de moins de 71 minutes : suffisant */
}

void journal_memoire(void)
{
    long f = FreeMem();
    if (f < gMemMin) gMemMin = f;
}

/* Pile (PowerPC) : elle descend du haut de la partition vers ApplLimit.
 * Au lancement on la « peint » sous la position courante, en laissant 16 Ko
 * intacts pour les interruptions ; plus tard, la première case modifiée en
 * partant du bas indique la profondeur atteinte. */
static unsigned char *gPileBas, *gPileHaut;
#define MOTIF 0xA5

void journal_pile_peindre(void)
{
    unsigned char repere;
    gPileBas = (unsigned char *)GetApplLimit() + 256;
    gPileHaut = (unsigned char *)((unsigned long)&repere - 16384UL);
    if (gPileHaut > gPileBas) memset(gPileBas, MOTIF, (size_t)(gPileHaut - gPileBas));
    else gPileHaut = gPileBas = NULL;
}

long journal_pile_max(void)
{
    unsigned char *p = gPileBas;
    if (!p) return -1;
    while (p < gPileHaut && *p == MOTIF) p++;
    return (long)(gPileHaut - p) + 16384;
}

void journal_bilan(void)
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    journal_memoire();
    journal_n("Bilan - mémoire libre au plus bas (Ko) :", gMemMin / 1024);
    journal_n("Bilan - pile utilisée au plus (Ko, au moins) :", journal_pile_max() / 1024);
    psn.highLongOfPSN = 0; psn.lowLongOfPSN = kCurrentProcess;
    memset(&info, 0, sizeof info);
    info.processInfoLength = sizeof info;
    if (!GetProcessInformation(&psn, &info))
        journal_n("Bilan - partition de Plume (Ko) :", (long)(info.processSize / 1024));
}
