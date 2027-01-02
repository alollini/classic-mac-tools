/* Réglages : valeurs par défaut, fichier de préférences, liste d'exclusion. */
#include "ux_fixer.h"

/* Fichier « UX fixer Preferences » (dossier Préférences ; jusqu'à d12 : « UX
 * fixer Préférences », renommé à la première lecture) : 268 octets,
 * 'UXfx', version (2 octets), plein, redessiner, liste (Str255).
 * d9 : l'octet 4 (haut de la version, toujours 0 jusque-là) vaut 1 quand
 * le mode hôte est décoché : les fichiers d'avant d9 restent lisibles, et
 * le mode hôte y est coché.
 * d11 : 4 octets de plus (Exposé, voir le bureau, animation, réserve). d10
 * lit les 264 premiers et ignore la suite ; un fichier d'avant d11 donne
 * ces trois cases cochées.
 * d13 : le dernier octet, la langue (0 dans les fichiers d'avant : pas choisie). */
enum { AVANT = 264, TAILLE = 268 };

void ReglagesParDefaut(Reglages *r)
{
    r->plein = true;
    r->redessiner = false;    /* prudence : à cocher pendant les essais */
    r->hote = true;           /* sans effet hors de ShapeShiftShaver */
    r->expose = r->bureau = r->anime = true;
    r->langue = SYSTEME;
    r->sans = 0;
    GetIndString(r->exclues, UX_ID, S_EXCLUES);
}

#ifndef UX_ESSAI_LINUX
/* Sans choix de langue, celle du système : le français pour la France, la Belgique,
 * le Canada, le Luxembourg et la Suisse, sinon l'anglais (la règle de l'installeur). */
Boolean SystemeFrancais(void)
{
    long p = GetScriptManagerVariable(40);                 /* smRegionCode */
    return p == 1 || p == 6 || p == 11 || p == 18 || p == 98;
}
#endif

static OSErr Fichier(FSSpec *f)
{
    short vol; long dossier; Str255 nom; OSErr e;
    /* -32768 = kOnSystemDisk, 'pref' = dossier Préférences */
    e = FindFolder(-32768, 'pref', true, &vol, &dossier);
    if (e) return e;
    GetIndString(nom, UX_ID, S_FICHIER);
    if (nom[0] == 0) return resNotFound;
    e = FSMakeFSSpec(vol, dossier, nom, f);
    if (e == fnfErr) {                      /* d13 : le nom d'avant, en français : on le renomme, rien n'est perdu */
        Str255 avant; FSSpec g;
        GetIndString(avant, UX_ID + 1, S_FICHIER);
        if (avant[0] && FSMakeFSSpec(vol, dossier, avant, &g) == noErr && FSpRename(&g, nom) == noErr)
            e = FSMakeFSSpec(vol, dossier, nom, f);
    }
    return e == fnfErr ? noErr : e;
}

Boolean LireReglages(Reglages *r)
{
    FSSpec f; short ref; long n = TAILLE; unsigned char b[TAILLE]; short i; OSErr e;
    ReglagesParDefaut(r);
    if (Fichier(&f) || FSpOpenDF(&f, fsRdPerm, &ref)) return false;
    e = FSRead(ref, &n, b);
    if ((e && e != eofErr) || (n != TAILLE && n != AVANT)) n = 0;
    FSClose(ref);
    if (n == 0 || b[0] != 'U' || b[1] != 'X' || b[2] != 'f' || b[3] != 'x' || b[4] > 1 || b[5] != UX_VERSION)
        return false;                       /* format inconnu : valeurs par défaut */
    r->plein = b[6] != 0;
    r->redessiner = b[7] != 0;
    r->hote = b[4] == 0;
    for (i = 0; i <= b[8]; i++) r->exclues[i] = b[8 + i];
    if (n == TAILLE) {
        r->expose = b[AVANT] != 0;
        r->bureau = b[AVANT + 1] != 0;
        r->anime = b[AVANT + 2] != 0;
        r->langue = (b[AVANT + 3] & 0x0F) <= FRANCAIS ? b[AVANT + 3] & 0x0F : SYSTEME;
        r->sans = (b[AVANT + 3] >> 4) & (SANS_MASQUES | SANS_ENTIERES);     /* d15 : dans le haut du même octet, la taille du fichier ne change pas */
    }
    return true;
}

OSErr EcrireReglages(const Reglages *r)
{
    FSSpec f; short ref, i; long n = TAILLE; unsigned char b[TAILLE]; OSErr e;
    for (i = 0; i < TAILLE; i++) b[i] = 0;
    b[0] = 'U'; b[1] = 'X'; b[2] = 'f'; b[3] = 'x'; b[5] = UX_VERSION;
    b[4] = r->hote ? 0 : 1;
    b[6] = r->plein; b[7] = r->redessiner;
    for (i = 0; i <= r->exclues[0]; i++) b[8 + i] = r->exclues[i];
    b[AVANT] = r->expose; b[AVANT + 1] = r->bureau; b[AVANT + 2] = r->anime; b[AVANT + 3] = r->langue | (r->sans << 4);
    if ((e = Fichier(&f)) != noErr) return e;
    e = FSpCreate(&f, UX_SIGNATURE, 'pref', smSystemScript);
    if (e && e != dupFNErr) return e;
    if ((e = FSpOpenDF(&f, fsRdWrPerm, &ref)) != noErr) return e;
    e = SetEOF(ref, 0);
    if (!e) e = FSWrite(ref, &n, b);
    FSClose(ref);
    return e;
}

static unsigned char Maj(unsigned char c)
{
    return (c >= 'a' && c <= 'z') ? (unsigned char)(c - 32) : c;
}

/* Vrai si un des noms de la liste (séparés par des virgules, espaces autour
 * ignorés) apparaît dans le nom de l'application, sans tenir compte de la casse :
 * « Omnis » exclut « Omnis 7 » comme « Omnis7 Runtime ». */
Boolean NomExclu(ConstStr255Param nom, ConstStr255Param liste)
{
    short d = 1, f, k, j, n = liste[0];
    while (d <= n) {
        f = d;
        while (f <= n && liste[f] != ',') f++;
        k = d; j = f - 1;                               /* morceau liste[k..j] */
        while (k <= j && liste[k] == ' ') k++;
        while (j >= k && liste[j] == ' ') j--;
        if (k <= j) {
            short l = j - k + 1, p, q;
            for (p = 1; p + l - 1 <= nom[0]; p++) {
                for (q = 0; q < l && Maj(nom[p + q]) == Maj(liste[k + q]); q++) ;
                if (q == l) return true;
            }
        }
        d = f + 1;
    }
    return false;
}
