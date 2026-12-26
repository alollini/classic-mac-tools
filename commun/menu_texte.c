/* menu_texte.c - voir menu_texte.h */
#include <MacWindows.h>
#include <Menus.h>
#include <Quickdraw.h>
#include <Scrap.h>
#include <Sound.h>
#include <string.h>
#include <stdlib.h>
#include "menu_texte.h"
#include "../plume/src/texte.h"          /* L(français, anglais) */

#define ID_MENU 150
#define ARTICLES 16
static MenuHandle gM;
static char  gCode[ARTICLES];
static short gN;
static Boolean gTrait;

void menu_ctx_debut(void) { gN = 0; gTrait = false; gM = NewMenu(ID_MENU, (ConstStr255Param)"\001X"); }
void menu_ctx_groupe(void) { gTrait = gN > 0; }

void menu_ctx_article(char code, const char *u8)
{
    unsigned char t[256];
    if (!gM || gN + 2 > ARTICLES) return;
    if (gTrait) { AppendMenu(gM, (ConstStr255Param)"\002(-"); gCode[gN++] = 0; gTrait = false; }
    t[0] = (unsigned char)utf8_vers_mr(u8, strlen(u8), t + 1, 255);
    AppendMenu(gM, (ConstStr255Param)"\001X");            /* puis le texte : « / », « ( », « ; » n'y sont plus des ordres */
    gCode[gN++] = code;
    SetMenuItemText(gM, gN, t);
}

void menu_ctx_texte(Boolean selection, Boolean modifiable)
{
    long ou;
    menu_ctx_groupe();
    if (selection && modifiable) menu_ctx_article('x', L("Couper", "Cut"));
    if (selection) menu_ctx_article('c', L("Copier", "Copy"));
    if (modifiable && GetScrap(NULL, 'TEXT', &ou) > 0) menu_ctx_article('v', L("Coller", "Paste"));
}

void menu_ctx_tout(Boolean contenu)
{
    menu_ctx_groupe();
    if (contenu) menu_ctx_article('a', L("Tout sélectionner", "Select All"));
}

char menu_ctx_choisir(Point ou)
{
    long r = 0;
    if (!gM) return 0;
    if (gN) {
        SetCursor(&qd.arrow);
        InsertMenu(gM, -1);
        /* un peu à côté de la souris : un clic bref ne choisit pas le premier article sans le vouloir */
        r = PopUpMenuSelect(gM, (short)(ou.v + 3), (short)(ou.h + 3), 0);
        DeleteMenu(ID_MENU);
    }
    DisposeMenu(gM);
    gM = NULL;
    return r >> 16 ? gCode[(r & 0xFFFF) - 1] : 0;
}

void te_viser(TEHandle te, Point pt)
{
    short a = (**te).selStart, b = (**te).selEnd, o = TEGetOffset(pt, te);
    if (b <= a || o < a || o > b) TESetSelect(o, o, te);
}

/* TextEdit directement, comme le font DialogCut, DialogCopy et DialogPaste */
Boolean dialogue_texte(DialogPtr d, const EventRecord *ev)
{
    const DialogPeek p = (DialogPeek)d;
    const Boolean clic = ev->what == mouseDown && (ev->modifiers & controlKey);
    Boolean fait = false;
    GrafPtr av;
    char q = 0;
    if (ev->what == keyDown && (ev->modifiers & cmdKey)) q = (char)((ev->message & charCodeMask) | 32);
    else if (!clic) return false;
    GetPort(&av); SetPort((GrafPtr)d);
    if (clic) {
        Point pt = ev->where;
        WindowPtr w;
        Rect r;
        Handle h;
        short i = 0, ty = 0;
        GlobalToLocal(&pt);
        if (FindWindow(ev->where, &w) == inContent && w == (WindowPtr)d) i = (short)(FindDialogItem(d, pt) + 1);
        if (i > 0) GetDialogItem(d, i, &ty, &h, &r);
        if ((ty & ~itemDisable) == editText) {
            fait = true;
            if (p->editField != i - 1) SelectDialogItemText(d, i, 0, 0);
            te_viser(p->textH, pt);
            menu_ctx_debut();
            menu_ctx_texte((**p->textH).selEnd > (**p->textH).selStart, true);
            menu_ctx_tout((**p->textH).teLength > 0);
            q = menu_ctx_choisir(ev->where);
        }
    }
    if (p->editField >= 0 && (q == 'x' || q == 'c' || q == 'v' || q == 'a')) {
        TEHandle te = p->textH;
        fait = true;
        if (q == 'x') { TECut(te); ZeroScrap(); TEToScrap(); }
        else if (q == 'c') { TECopy(te); ZeroScrap(); TEToScrap(); }
        else if (q == 'a') TESetSelect(0, 32767, te);
        else { TEFromScrap(); if (TEGetScrapLength() + (**te).teLength < 32000) TEPaste(te); else SysBeep(1); }
    } else if (!clic && (ev->message & charCodeMask) > ' ' && q != '.') { fait = true; SysBeep(1); }     /* Cmd-Q, Cmd-W... : le dialogue écrirait la lettre dans le champ, à la place de la clé */
    SetPort(av);
    return fait;
}

void presse_papiers(const char *u8)
{
    size_t n = strlen(u8);
    unsigned char *t = (unsigned char *)malloc(n + 8);
    if (!t) return;
    n = utf8_vers_mr(u8, n, t, n + 8);
    ZeroScrap(); PutScrap((long)n, 'TEXT', t); TEFromScrap();    /* le presse-papiers interne suit */
    free(t);
}
