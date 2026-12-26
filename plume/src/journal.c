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

#ifndef JOURNAL_NOM                      /* PlumeWeb l'emploie aussi, sous son nom */
#define JOURNAL_NOM "Plume Journal"
#define JOURNAL_VERSION "Plume " PLUME_VERSION
#endif

static short gRef = 0;
static long  gTaille = 0;
#define TAILLE_MAX (64L * 1024)          /* au-delà, on n'écrit plus */

static unsigned char gDetail[6144];      /* détail de la demande en cours, ASCII */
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
    nom[0] = (unsigned char)utf8_vers_mr(JOURNAL_NOM, strlen(JOURNAL_NOM), nom + 1, sizeof nom - 1);
    e = FSMakeFSSpec(vref, dir, nom, &fs);
    {   /* 1.0d21 : l'ancien nom accentué (1.0d18 à d20) s'efface */
        static const char ancien[] = "Plume Journal précédent";
        unsigned char na[64];
        FSSpec av;
        na[0] = (unsigned char)utf8_vers_mr(ancien, sizeof ancien - 1, na + 1, sizeof na - 1);
        if (FSMakeFSSpec(vref, dir, na, &av) == noErr) FSpDelete(&av);
    }
    if (e == noErr) {           /* 1.0d18 : la séance d'avant est gardée (une seule) ;
                                   relancer Plume après une panne ne l'efface plus.
                                   1.0d21 : nom en ASCII pur */
        static const unsigned char nav[] = "\p" JOURNAL_NOM " precedent";
        FSSpec av;
        if (FSMakeFSSpec(vref, dir, nav, &av) == noErr) FSpDelete(&av);
        if (FSpRename(&fs, nav) == noErr) e = FSMakeFSSpec(vref, dir, nom, &fs);
    }
    if (e == fnfErr) e = FSpCreate(&fs, 'ttxt', 'TEXT', smSystemScript);
    if (e) return;
    if (FSpOpenDF(&fs, fsRdWrPerm, &gRef)) { gRef = 0; return; }
    SetEOF(gRef, 0);
    gTaille = 0;
    journal(JOURNAL_VERSION " lancé.");
}

static void ecrire(const unsigned char *p, long n)
{
    long c = n;
    if (!gRef || gTaille + n > TAILLE_MAX) return;
    FSWrite(gRef, &c, p);
    gTaille += c;
}

/* 1.0d21 : le journal en ASCII pur. Il est lu sur d'autres machines (et
 * par Claude) où le MacRoman, pris pour du Latin-1, devient illisible :
 * lettres accentuées sans accent, guillemets et tirets simples. */
static size_t utf8_vers_ascii(const char *s, size_t n, unsigned char *o, size_t cap)
{
    /* C3 80 à C3 BF : À Á Â Ã Ä Å Æ Ç È É Ê Ë Ì Í Î Ï Ð Ñ Ò Ó Ô Õ Ö × Ø Ù Ú Û Ü Ý Þ ß, puis minuscules */
    static const char *const l1[64] = {
        "A","A","A","A","A","A","AE","C","E","E","E","E","I","I","I","I",
        "D","N","O","O","O","O","O","x","O","U","U","U","U","Y","Th","ss",
        "a","a","a","a","a","a","ae","c","e","e","e","e","i","i","i","i",
        "d","n","o","o","o","o","o","/","o","u","u","u","u","y","th","y" };
    const unsigned char *p = (const unsigned char *)s, *f = p + n;
    size_t k = 0;
    while (p < f && k + 4 < cap) {
        const char *r = "?";
        unsigned c = *p;
        int lg = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (c < 0x80) { o[k++] = (unsigned char)(c < 0x20 ? ' ' : c); p++; continue; }
        if (p + lg > f) break;
        if (c == 0xC3) r = l1[p[1] & 0x3F];
        else if (c == 0xC2) r = p[1] == 0xAB || p[1] == 0xBB ? "\"" : p[1] == 0xB7 ? "." : p[1] == 0xA0 ? " " :
                                p[1] == 0xB0 ? "o" : "?";
        else if (c == 0xC5 && (p[1] == 0x92 || p[1] == 0x93)) r = p[1] == 0x92 ? "OE" : "oe";
        else if (c == 0xE2 && p[1] == 0x80) {
            unsigned d = p[2];
            r = d == 0x93 || d == 0x94 ? "-" : d == 0x98 || d == 0x99 ? "'" : d == 0x9C || d == 0x9D ? "\"" :
                d == 0xA6 ? "..." : d == 0xA2 ? "*" : d == 0xAF ? " " : "?";
        }
        while (*r && k + 1 < cap) o[k++] = (unsigned char)*r++;
        p += lg;
    }
    return k;
}

/* « hh:mm:ss texte nombre » + CR, en ASCII (1.0d21 ; MacRoman avant) */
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
    o = 9 + utf8_vers_ascii(u8, strlen(u8), ligne + 9, cap - 40);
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
