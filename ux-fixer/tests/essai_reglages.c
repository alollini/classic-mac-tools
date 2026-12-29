/* Essai Linux de reglages.c : format du fichier de préférences et liste
 * d'exclusion. Le File Manager est simulé par un fichier dans /tmp. */
#include <stdio.h>
#include <string.h>
#include "../src/ux_fixer.h"

static const char *chemin = "/tmp/ux_fixer_essai_prefs";
static FILE *ouvert;
static int echecs;

static void P(unsigned char *d, const char *c) { d[0] = (unsigned char)strlen(c); memcpy(d + 1, c, d[0]); }

void GetIndString(unsigned char *s, short id, short k)
{
    P(s, k != S_FICHIER ? "" : id == UX_ID ? "UX fixer Preferences" : "UX fixer Pr\x8E" "f\x8E" "rences");
}
OSErr FindFolder(short v, OSType t, Boolean c, short *fv, long *fd)
{ (void)v; (void)c; *fv = -1; *fd = 2; return t == 'pref' ? noErr : -1; }
static int ancien;                                  /* d13 : le fichier est encore sous son nom d'avant (24 lettres), en français */
OSErr FSMakeFSSpec(short v, long d, ConstStr255Param n, FSSpec *f)
{
    FILE *g = fopen(chemin, "rb");
    if (g) fclose(g);
    f->vRefNum = v; f->parID = d; memcpy(f->name, n, n[0] + 1);
    return g && ancien == (n[10] == 'P' && n[12] == 0x8E) ? noErr : fnfErr;
}
OSErr FSpRename(const FSSpec *f, ConstStr255Param n) { if (!ancien || f->name[12] != 0x8E || n[12] != 'e') return -1; ancien = 0; return noErr; }
OSErr FSpCreate(const FSSpec *f, OSType cre, OSType typ, short s)
{ (void)f; (void)s; if (cre != 'UXfx' || typ != 'pref') return -1; return noErr; }
OSErr FSpOpenDF(const FSSpec *f, signed char perm, short *ref)
{
    (void)f;
    ouvert = fopen(chemin, perm == fsRdPerm ? "rb" : "r+b");
    if (!ouvert && perm != fsRdPerm) ouvert = fopen(chemin, "w+b");
    *ref = 1;
    return ouvert ? noErr : fnfErr;
}
OSErr FSRead(short r, long *n, void *b) { (void)r; *n = (long)fread(b, 1, (size_t)*n, ouvert); return noErr; }
OSErr FSWrite(short r, long *n, const void *b) { (void)r; *n = (long)fwrite(b, 1, (size_t)*n, ouvert); return noErr; }
OSErr SetEOF(short r, long e) { (void)r; (void)e; ouvert = freopen(chemin, "w+b", ouvert); return noErr; }
OSErr FSClose(short r) { (void)r; fclose(ouvert); ouvert = NULL; return noErr; }

static void Verifier(int ok, const char *quoi)
{
    printf("%s : %s\n", ok ? "ok" : "ÉCHEC", quoi);
    if (!ok) echecs++;
}

static int Exclu(const char *nom, const char *liste)
{
    Str255 n, l;
    P(n, nom); P(l, liste);
    return NomExclu(n, l);
}

int main(void)
{
    Reglages r, s;
    unsigned char b[300];
    FILE *f;
    long n;

    remove(chemin);
    Verifier(!LireReglages(&r) && r.plein && !r.redessiner && r.hote && r.expose && r.bureau && r.anime && r.exclues[0] == 0,
             "sans fichier : plein, sans redessiner, hôte permis, coins actifs, aucune application exclue");
    r.plein = false; r.redessiner = true; r.expose = false; P(r.exclues, "Photoshop, Omnis");
    Verifier(EcrireReglages(&r) == noErr, "écriture");
    f = fopen(chemin, "rb"); n = (long)fread(b, 1, sizeof b, f); fclose(f);
    Verifier(n == 268 && !memcmp(b, "UXfx\0\1\0\1", 8) && b[8] == 16 && !memcmp(b + 9, "Photoshop, Omnis", 16)
             && !memcmp(b + 264, "\0\1\1\0", 4) && r.langue == SYSTEME,
             "fichier : 268 octets, 'UXfx', version 1, cases, liste, puis les cases de d11");
    Verifier(LireReglages(&s) && !s.plein && s.redessiner && s.hote && !s.expose && s.bureau && s.anime && s.exclues[0] == 16,
             "relecture");
    f = fopen(chemin, "wb"); fwrite(b, 1, 264, f); fclose(f);
    Verifier(LireReglages(&s) && !s.plein && s.redessiner && s.hote && s.expose && s.bureau && s.anime && s.exclues[0] == 16,
             "fichier d'avant d11 (264 octets) : lu ; coins actifs");
    f = fopen(chemin, "wb"); fwrite(b, 1, 268, f); fclose(f); ancien = 1;
    Verifier(LireReglages(&s) && s.redessiner && !ancien && s.langue == SYSTEME, "fichier de d12, sous son nom français : lu, renommé");
    r.langue = FRANCAIS;
    Verifier(EcrireReglages(&r) == noErr && LireReglages(&s) && s.langue == FRANCAIS && s.redessiner && !s.expose, "langue choisie : gardée");
    r.langue = SYSTEME; r.hote = false;
    Verifier(EcrireReglages(&r) == noErr && LireReglages(&s) && !s.hote && s.redessiner, "hôte décoché : gardé");
    r.hote = true; EcrireReglages(&r);
    f = fopen(chemin, "rb"); n = (long)fread(b, 1, sizeof b, f); fclose(f);
    b[5] = 2; f = fopen(chemin, "wb"); fwrite(b, 1, 268, f); fclose(f);
    Verifier(!LireReglages(&s) && s.plein, "version inconnue : valeurs par défaut");
    f = fopen(chemin, "wb"); fwrite(b, 1, 100, f); fclose(f);
    Verifier(!LireReglages(&s) && s.plein, "fichier coupé : valeurs par défaut");

    Verifier(Exclu("Omnis 7", "Omnis"), "« Omnis » exclut « Omnis 7 »");
    Verifier(Exclu("Omnis7 Runtime", "  omnis "), "espaces et minuscules");
    Verifier(Exclu("Adobe Photoshop\xAA 6.0", "Finder, photoshop"), "deuxième nom de la liste");
    Verifier(!Exclu("Finder", "Omnis, Photoshop"), "« Finder » pas exclu");
    Verifier(!Exclu("Finder", ""), "liste vide");
    Verifier(!Exclu("Finder", " , ,"), "liste de virgules et d'espaces");
    Verifier(!Exclu("Omn", "Omnis"), "nom plus court que le morceau");
    Verifier(Exclu("QuarkXPress\xAA", "xpress"), "fin du nom");
    remove(chemin);
    printf("%s\n", echecs ? "ÉCHEC" : "tout est bon");
    return echecs != 0;
}
