/* GaiaBench 39 — notre barre des menus, et ce qui reste à l'écran.
   Alex, 29 déc. 2026 (Mac Pro 2013, PP p10, Classic) : après la r38, un rectangle noir de 640 x 480 au coin de l'écran, et une barre des menus
   sans un mot. La cause, trouvée le jour même au labo de PP : le visuel tournait encore, sans se voir. DrawSprocket met l'écran en 640 x 480 ;
   Classic coupe alors notre fenêtre à cette taille, et la laisse ainsi quand l'écran revient. La cure est la leur : refaire la fenêtre après
   chaque changement d'écran (mac9_fenetre_neuve, main_sonde_mac9.c). La barre était la nôtre : la r38 n'avait aucun menu.
   Gardé quand même : dire au journal les fenêtres qui ne sont pas à nous, après DrawSprocket, après OpenGL et à la fin, et cacher à la fin
   celles qui resteraient. */
#include <Quickdraw.h>
#include <Windows.h>
#include <Menus.h>
#include <Events.h>
#include "commun_mac9.h"

enum { POMME = 128, FICHIER };

void mac9_menus(void) {
    MenuHandle m = NewMenu(POMME, "\p\024");
    AppendResMenu(m, 'DRVR'); InsertMenu(m, 0);
    m = NewMenu(FICHIER, "\pFichier"); AppendMenu(m, "\pQuitter/Q"); InsertMenu(m, 0);
    DrawMenuBar();
}
int mac9_menu(Point ou) {                                      /* un clic dans la barre ; 1 : Quitter */
    long choix = MenuSelect(ou);
    if (choix >> 16 == POMME) { Str255 s; GetMenuItemText(GetMenuHandle(POMME), (short)(choix & 0xFFFF), s); OpenDeskAcc(s); }
    HiliteMenu(0);
    return choix >> 16 == FICHIER;
}

/* Les fenêtres de ce programme qui ne sont pas « nous ». cacher : à la fin, plus personne ne s'en sert */
int mac9_fenetres(Texte *t, const char *quand, WindowPtr nous, int cacher) {
    GDHandle gd = GetMainDevice();
    Rect e = (**gd).gdRect;
    WindowPeek w;
    int n = 0, vues = 0;
    for (w = LMGetWindowList(); w && n < 50; w = w->nextWindow) if ((WindowPtr)w != nous) n++;
    t_ajout(t, "FENETRES "); t_ajout(t, quand); t_ajout(t, " : ecran "); t_entier(t, e.right - e.left); t_ajout(t, " x "); t_entier(t, e.bottom - e.top);
    t_ajout(t, " ; "); t_entier(t, n); t_ligne(t, n ? " qui ne sont pas a nous :" : " qui ne soit pas a nous");
    for (w = LMGetWindowList(), n = 0; w && n < 50; w = w->nextWindow) {
        Rect r, p = w->port.portRect;
        if ((WindowPtr)w == nous) continue;
        n++;
        r = w->contRgn ? (**w->contRgn).rgnBBox : p;           /* (vide si elle est cachée) */
        t_ajout(t, "  "); t_entier(t, p.right - p.left); t_ajout(t, " x "); t_entier(t, p.bottom - p.top); t_ajout(t, " en "); t_entier(t, r.left); t_ajout(t, ", "); t_entier(t, r.top);
        t_ajout(t, w->visible ? " ; visible" : " ; cachee"); t_ajout(t, " ; sorte "); t_entier(t, w->windowKind); t_ajout(t, " ; refCon "); t_entier(t, w->refCon);
        if (w->visible) { vues++; if (cacher) { HideWindow((WindowPtr)w); t_ajout(t, " ; je la cache"); } }
        t_ligne(t, "");
    }
    return vues;
}

/* Quelques tours d'événements : Mac OS X apprend de Classic que la fenêtre a disparu et que la barre est revenue avant que le programme ne finisse */
void mac9_calme(void) {
    EventRecord ev;
    int i;
    for (i = 0; i < 20; i++) if (WaitNextEvent(everyEvent, &ev, 1, 0) && ev.what == updateEvt) { BeginUpdate((WindowPtr)ev.message); EndUpdate((WindowPtr)ev.message); }
}
