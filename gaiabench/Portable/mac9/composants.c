/* Gaia r36 — le bilan du Dossier Système, en haut de la fenêtre du lancement (demande d'Alex du 27 déc. 2026).
   MANQUANTS : les bibliothèques que les essais appellent, cherchées comme ils le font (GetSharedLibrary : leur nom ne dépend pas de la langue
   du système) ; pour OpenGL, ceux de ses cinq fichiers qui ne sont pas dans Extensions. Un essai qui ne peut pas s'en passer est décoché (main).
   INUTILES : ce que nettoyeur/known.h dit inutile ici (39 : une seule liste, ORCHESTRE 007, 2b ; Gaia avait la sienne jusqu'à la r38), dans
   Extensions ou Tableaux de bord, sans ce qui y est « au choix ». Dit seulement là où elle sait juger : SSS, Basilisk II, Classic. SSS et PP
   l'ont mesuré : ils ne coûtent rien qui se voie. Les mettre de côté, c'est System Folder Cleaner.
   Une information, pas une consigne : Gaia ne touche à rien. */
#include <string.h>
#include "commun_mac9.h"
#include "../../../nettoyeur/known.h"                          /* GPL 2 ou suivante, comme le programme (sss/ravecheck.c) */

static const char *const opengl[] = {"OpenGLLibrary", "OpenGLEngine", "OpenGLMemory", "OpenGLRenderer", "OpenGLUtility"};
enum { NGL = 5 };

static int bas(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int debute(const unsigned char *p, const char *mot) {  /* rend la longueur du mot si le nom commence par lui */
    int i;
    for (i = 0; mot[i]; i++) if (i >= p[0] || bas(p[i + 1]) != bas((unsigned char)mot[i])) return 0;
    return i;
}
static void ajouter(Texte *t, const char *s) { if (t->n) t_ajout(t, ", "); t_ajout(t, s); }

/* manque et inutile : pour la fenêtre ; noms : les fichiers inutiles un par un, pour le journal. Rend ce qui manque : 1 RAVE, 2 OpenGL, 4 DrawSprocket */
int mac9_composants(Texte *manque, Texte *inutile, Texte *noms) {
    static const OSType dossiers[2] = {'extn', 'ctrl'};
    char mots[208];
    int sss = mac9_sssi(mots, 201), classic = mac9_classic(mots, 24), k, i, j, rend = 0, absents = 0;
    int ici = sss ? (mots[0] == 'B' ? BASILISK : SSS) : classic ? CLASSIC : 0, combien = 0, la[NGL] = {0, 0, 0, 0, 0};
    long e_gl = 0;
    (void)e_gl; (void)absents;
    for (k = 0; k < 2; k++) {
        short vol;
        LONGINT dir;
        if (FindFolder((short)-32768 /* kOnSystemDisk */, dossiers[k], 0, &vol, &dir) != noErr) continue;
        for (i = 1; i < 2000; i++) {
            CInfoPBRec c;
            Str255 n;
            char nom[64];
            n[0] = 0;
            c.hFileInfo.ioCompletion = 0; c.hFileInfo.ioNamePtr = n; c.hFileInfo.ioVRefNum = vol;
            c.hFileInfo.ioDirID = dir; c.hFileInfo.ioFDirIndex = (short)i;
            if (PBGetCatInfoSync(&c) != noErr) break;
            if (c.hFileInfo.ioFlAttrib & 0x10) continue;      /* un dossier */
            for (j = 0; j < NGL; j++) if (debute(n, opengl[j]) == n[0]) la[j] = 1;
            if (!ici || (j = useless(n, (const char *)&c.hFileInfo.ioFlFndrInfo.fdType, ici)) < 0 || (known[j].where & CHOICE)) continue;
            combien++;
            for (j = 0; j < n[0] && j < 63; j++) nom[j] = n[j + 1] >= 32 && n[j + 1] < 127 ? (char)n[j + 1] : '?';
            nom[j] = 0;
            ajouter(noms, nom);
        }
    }
#ifndef __m68k__                                              /* GaiaBench_68k n'a besoin d'aucune de ces bibliothèques */
    if (!mac9_rave("QADeviceGetFirstEngine")) { rend |= 1; ajouter(manque, "QuickDraw 3D RAVE (ni théière, ni RaveCheck, ni nébulosités)"); }
    if (!mac9_opengl(&e_gl)) {
        rend |= 2;
        for (i = 0; i < NGL; i++) if (!la[i]) { ajouter(manque, opengl[i]); absents++; }
        if (!absents) { ajouter(manque, "OpenGL (là, mais ne se charge pas : erreur "); t_entier(manque, e_gl); t_ajout(manque, ")"); }
        t_ajout(manque, classic ? " (le RAVE de Classic dessine par OpenGL : sans lui, pas de nébulosités)" : " (le banc graphique saute OpenGL)");
    }
    {
        Str255 p, err;
        Ptr principal = 0;
        ConnectionID c = 0;
        pascal_mac("DrawSprocketLib", p);
        if (GetSharedLibrary(p, 'pwpc', 1 /* kReferenceCFrag */, &c, &principal, err) != noErr) { rend |= 4; ajouter(manque, "DrawSprocketLib (le banc graphique saute DrawSprocket)"); }
    }
#endif
    if (combien) { t_entier(inutile, combien); t_ajout(inutile, combien > 1 ? " fichiers ; System Folder Cleaner les met de côté" : " fichier ; System Folder Cleaner le met de côté"); }
    else t_ajout(inutile, ici ? "aucun" : "pas jugé : la liste ne vaut que pour SSS, Basilisk II et Classic");
    if (!manque->n) t_ajout(manque, "aucun");
    return rend;
}
