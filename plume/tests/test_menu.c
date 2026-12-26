/* test_menu.c - le menu contextuel du texte (../commun/menu_texte.c) avec une boîte à outils
 * simulée : ce qu'il montre selon l'endroit, ce qu'il fait dans un dialogue ; puis la place de
 * la fenêtre quand l'écran a changé (../commun/fenetre.h). Lancé par images.sh. */
#include <stdio.h>
#include <string.h>
#include "menu_texte.h"
#include "fenetre.h"
#include "texte.h"
QDGlobals qd;
static int echecs;
#define VERIFIE(c, m) do { int bon = (c); if (!bon) echecs++; printf("%s %s\n", bon ? "ok   :" : "ÉCHEC :", m); } while (0)      /* c : une seule fois */

/* --- menus --- */
static MenuRec rec; static MenuPtr recp = &rec; static char liste[600]; static int vivants, montres; static Point ou_vu; static const char *choix;
MenuHandle NewMenu(short id, ConstStr255Param t) { (void)id; (void)t; rec.n = 0; vivants++; return &recp; }
void AppendMenu(MenuHandle m, ConstStr255Param t) { MenuPtr r = *m; memcpy(r->art[r->n++], t, (size_t)t[0] + 1); }
void SetMenuItemText(MenuHandle m, short i, ConstStr255Param t) { memcpy((**m).art[i - 1], t, (size_t)t[0] + 1); }
void InsertMenu(MenuHandle m, short a) { (void)m; (void)a; } void DeleteMenu(short id) { (void)id; } void DisposeMenu(MenuHandle m) { (void)m; vivants--; }
void SetCursor(const void *c) { (void)c; }
long PopUpMenuSelect(MenuHandle m, short v, short h, short i)
{
    int k; long r = 0; char u[200]; (void)i;
    montres++; ou_vu.v = v; ou_vu.h = h; liste[0] = 0;
    for (k = 0; k < (**m).n; k++) {
        mr_vers_utf8((**m).art[k] + 1, (**m).art[k][0], u, sizeof u);
        if (k) strcat(liste, "|"); strcat(liste, u);
        if (choix && !strcmp(choix, u)) r = 150L << 16 | (k + 1);
    }
    return r;
}
/* --- textes et presse-papiers --- */
static char presse[300]; static long presse_n; static int decale;
long ZeroScrap(void) { return 0; } long PutScrap(long n, OSType t, const void *p) { (void)t; memcpy(presse, p, (size_t)n); presse[presse_n = n] = 0; return 0; }
long GetScrap(Handle h, OSType t, long *ou) { (void)h; (void)t; *ou = 0; return presse_n ? presse_n : -102; }
OSErr TEFromScrap(void) { return 0; } OSErr TEToScrap(void) { return 0; }
short TEGetOffset(Point p, TEHandle t) { short o = (short)(p.h / 10); return o > (**t).teLength ? (**t).teLength : o; }     /* 10 pixels par lettre */
void TESetSelect(long a, long b, TEHandle t) { short n = (**t).teLength; (**t).selStart = (short)(a > n ? n : a); (**t).selEnd = (short)(b > n ? n : b); }
/* --- dialogue : champs 4 (0 <= y < 20) et 6 (20 <= y < 40), texte fixe 8 (40 <= y < 60) --- */
static TERec te; static TEPtr tep = &te; static DialogRecord dlg; static WindowPtr devant; static char val[9][100]; static int zone = inContent;
void GetPort(GrafPtr *p) { *p = NULL; } void SetPort(GrafPtr p) { (void)p; }
short FindWindow(Point p, WindowPtr *w) { (void)p; *w = devant; return (short)zone; } void GlobalToLocal(Point *p) { p->h = (short)(p->h - 100); p->v = (short)(p->v - 50); }
short FindDialogItem(DialogPtr d, Point p) { (void)d; return p.v < 0 ? -1 : p.v < 20 ? 3 : p.v < 40 ? 5 : p.v < 60 ? 7 : -1; }
void GetDialogItem(DialogPtr d, short i, short *ty, Handle *h, Rect *r) { (void)d; (void)h; (void)r; *ty = i == 8 ? statText + itemDisable : editText; }
static void garder(void) { if (dlg.editField >= 0) memcpy(val[dlg.editField + 1], te.t, (size_t)te.teLength + 1); }
void SelectDialogItemText(DialogPtr d, short i, short a, short b) { garder(); d->editField = (short)(i - 1); strcpy(te.t, val[i]); te.teLength = (short)strlen(te.t); TESetSelect(a, b, &tep); decale++; }
static int bips; void SysBeep(short n) { (void)n; bips++; } long TEGetScrapLength(void) { return presse_n; }
void TECopy(TEHandle t) { (void)t; memcpy(presse, te.t + te.selStart, (size_t)(presse_n = te.selEnd - te.selStart)); }
static void oter(void) { memmove(te.t + te.selStart, te.t + te.selEnd, (size_t)(te.teLength - te.selEnd + 1)); te.teLength = (short)(te.teLength - te.selEnd + te.selStart); te.selEnd = te.selStart; }
static int coupes; void TECut(TEHandle t) { TECopy(t); oter(); coupes++; }
void TEPaste(TEHandle t) { (void)t; oter(); memmove(te.t + te.selStart + presse_n, te.t + te.selStart, (size_t)(te.teLength - te.selStart + 1)); memcpy(te.t + te.selStart, presse, (size_t)presse_n); te.teLength = (short)(te.teLength + presse_n); te.selStart = te.selEnd = (short)(te.selStart + presse_n); }

static const char *menu(Boolean sel, Boolean mod, Boolean tout) { static Point p = { 200, 300 }; char c; liste[0] = 0; menu_ctx_debut(); menu_ctx_texte(sel, mod); menu_ctx_tout(tout); c = menu_ctx_choisir(p); (void)c; return liste; }
static Boolean clic(short h, short v, const char *article) { EventRecord e; memset(&e, 0, sizeof e); e.what = mouseDown; e.modifiers = controlKey; e.where.h = (short)(100 + h); e.where.v = (short)(50 + v); choix = article; return dialogue_texte(&dlg, &e); }
static Boolean cmd(char c) { EventRecord e; memset(&e, 0, sizeof e); e.what = keyDown; e.modifiers = cmdKey; e.message = (unsigned char)c; return dialogue_texte(&dlg, &e); }

/* La fenêtre (haut, gauche, bas, droite) notée sur un écran al x ah, rouverte sur l x h */
static const char *place(short t, short g, short b, short d, short al, short ah, short l, short h)
{
    static char o[60];
    Rect r = { t, g, b, d }, e = { 0, 0, h, l };
    Boolean f = fenetre_remettre(&r, &e, al, ah, 420, 240);
    sprintf(o, "%s %d,%d,%d,%d", f ? "bougée" : "même", r.top, r.left, r.bottom, r.right);
    return o;
}

int main(void)
{
    Point p = { 200, 300 };
    /* ce qui se montre */
    presse_n = 0;
    VERIFIE(!strcmp(menu(false, false, false), "") && !montres && !vivants, "rien ne s'applique : pas de menu");
    VERIFIE(!strcmp(menu(true, false, true), "Copier|(-|Tout sélectionner"), "texte à lire, sélectionné : Copier");
    VERIFIE(!strcmp(menu(true, true, true), "Couper|Copier|(-|Tout sélectionner"), "champ, presse-papiers vide : pas de Coller");
    PutScrap(3, 'TEXT', "abc");
    VERIFIE(!strcmp(menu(true, true, true), "Couper|Copier|Coller|(-|Tout sélectionner"), "champ et sélection : Couper, Copier, Coller");
    VERIFIE(!strcmp(menu(false, true, false), "Coller"), "champ vide : Coller seul, sans trait");
    VERIFIE(ou_vu.v == 203 && ou_vu.h == 303, "à côté de la souris : un clic bref ne choisit rien");
    menu_ctx_debut(); menu_ctx_groupe(); menu_ctx_article('o', "Voir (tout) / ; <b"); menu_ctx_groupe(); menu_ctx_groupe(); menu_ctx_article('l', "Été"); choix = "Été";
    VERIFIE(menu_ctx_choisir(p) == 'l' && !strcmp(liste, "Voir (tout) / ; <b|(-|Été"), "signes spéciaux gardés, un seul trait, bon code après un trait");
    g_langue = LANGUE_EN; VERIFIE(!strcmp(menu(true, true, true), "Cut|Copy|Paste|(-|Select All"), "en anglais"); g_langue = LANGUE_FR;
    /* le curseur */
    strcpy(te.t, "abcdefghij"); te.teLength = 10; te.selStart = 2; te.selEnd = 6;
    p.h = 45; te_viser(&tep, p); VERIFIE(te.selStart == 2 && te.selEnd == 6, "dans la sélection : elle reste");
    p.h = 82; te_viser(&tep, p); VERIFIE(te.selStart == 8 && te.selEnd == 8, "hors d'elle : le curseur va où l'on clique");
    /* dialogue */
    strcpy(val[4], "ancienne cle"); strcpy(val[6], "haiku"); devant = (WindowPtr)&dlg; dlg.textH = &tep; dlg.editField = -1; te.teLength = 0; te.t[0] = 0;
    SelectDialogItemText(&dlg, 4, 0, 32767);
    PutScrap(9, 'TEXT', "sk-neuve9");
    VERIFIE(clic(30, 5, "Coller") && !strcmp(te.t, "sk-neuve9"), "clé toute sélectionnée, Ctrl-clic dedans, Coller : remplacée");
    VERIFIE(clic(30, 25, NULL) && dlg.editField == 5 && te.selStart == 3 && te.selEnd == 3 && !strcmp(liste, "Coller|(-|Tout sélectionner"), "autre champ : il devient actif, curseur au point, rien de choisi : rien de fait");
    VERIFIE(clic(30, 25, "Tout sélectionner") && te.selStart == 0 && te.selEnd == 5, "Tout sélectionner");
    VERIFIE(clic(20, 25, "Copier") && presse_n == 5 && !strncmp(presse, "haiku", 5), "Copier");
    VERIFIE(clic(20, 25, "Couper") && te.teLength == 0 && coupes == 1, "Couper");
    montres = 0; VERIFIE(!clic(20, 45, NULL) && !montres && !clic(20, 90, NULL), "sur un texte fixe ou à côté : le dialogue fait comme d'habitude");
    zone = inDrag; VERIFIE(!clic(20, 5, NULL) && !montres, "sur la barre de titre : pas de menu"); zone = inContent;
    PutScrap(5, 'TEXT', "sonne"); VERIFIE(cmd('v') && !strcmp(te.t, "sonne") && cmd('A') && te.selEnd == 5, "Cmd-V, Cmd-A");
    presse_n = 31996; VERIFIE(cmd('v') && bips == 1 && !strcmp(te.t, "sonne"), "plus de 32000 lettres : un bip, rien d'abîmé"); presse_n = 0;
    bips = 0; VERIFIE(!cmd('.') && !cmd('\r') && !cmd(28) && !bips, "Cmd-point (Annuler), Retour, flèches : au dialogue");
    VERIFIE(cmd('q') && cmd('W') && cmd(';') && bips == 3 && !strcmp(te.t, "sonne"), "Cmd-Q, Cmd-W... : un bip, le champ n'est pas touché");
    presse_papiers("https://a.fr/\303\251"); VERIFIE(presse_n == 14 && (unsigned char)presse[13] == 0x8E, "presse-papiers en MacRoman");
    VERIFIE(!vivants, "tous les menus rendus");
    /* fenêtre */
    VERIFIE(!strcmp(place(60, 900, 1300, 2100, 1920, 1080, 1920, 1080), "même 60,900,1300,2100"), "même écran : à sa place, même si elle en sort");
    VERIFIE(!strcmp(place(60, 900, 700, 1700, 0, 0, 1024, 768), "même 60,900,700,1700"), "réglages d'avant la d26, elle sort à droite : pas touchée");
    VERIFIE(!strcmp(place(60, 500, 960, 1380, 0, 0, 1024, 700), "bougée 42,138,694,1018"), "réglages d'avant la d26, sa case de taille est hors de l'écran : ramenée");
    VERIFIE(!strcmp(place(60, 30, 420, 650, 0, 0, 640, 480), "même 60,30,420,650"), "réglages d'avant la d26, elle sort de 10 points : pas touchée");
    VERIFIE(!strcmp(place(60, 900, 1000, 1700, 1024, 768, 1920, 1080), "même 60,900,1000,1700"), "écran plus grand : pas touchée");
    VERIFIE(!strcmp(place(60, 30, 420, 650, 1920, 1080, 1024, 768), "même 60,30,420,650"), "écran plus petit, elle y tient déjà : pas touchée");
    VERIFIE(!strcmp(place(100, 900, 600, 1700, 1920, 1080, 1512, 850), "bougée 100,706,600,1506"), "elle dépassait à droite : déplacée, même taille");
    VERIFIE(!strcmp(place(60, 40, 1000, 1700, 1920, 1080, 1024, 768), "bougée 42,6,762,1018"), "plus grande que l'écran : à sa taille");
    VERIFIE(!strcmp(place(300, 200, 700, 800, 1920, 1080, 640, 480), "bougée 74,34,474,634"), "640 x 480 : elle y tient");
    VERIFIE(!strcmp(place(300, 200, 1000, 1200, 1920, 1080, 400, 260), "bougée 42,6,282,426"), "écran minuscule : jamais sous le minimum");
    VERIFIE(!strcmp(place(300, -200, 700, 300, 1920, 1080, 1024, 768), "même 300,-200,700,300"), "elle sortait à gauche, exprès : elle y reste");
    printf(echecs ? "menu contextuel : %d ÉCHEC(S)\n" : "menu contextuel : TOUT EST BON\n", echecs);
    return echecs != 0;
}
