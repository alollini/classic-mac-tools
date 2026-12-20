/* UX fixer - géométrie du déplacement, sans appel au Mac : essayée sous Linux
 * (tests/essai_glisse.c), utilisée par l'INIT. */
#include "ux_fixer.h"

static short Borne(short v, short bas, short haut)    /* bas <= v <= haut - 1 */
{
    if (v > haut - 1) v = haut - 1;
    if (v < bas) v = bas;
    return v;
}

/* Comme DragGrayRgn : la souris est bornée par limite ; hors de marge, la
 * fenêtre retourne à sa place de départ (le contour, lui, disparaîtrait). */
Point Cible(Point souris, Point debut, const Rect *limite, const Rect *marge, Boolean *dedans)
{
    Point p;
    *dedans = souris.h >= marge->left && souris.h < marge->right
           && souris.v >= marge->top && souris.v < marge->bottom;
    if (!*dedans) return debut;
    p.h = Borne(souris.h, limite->left, limite->right);
    p.v = Borne(souris.v, limite->top, limite->bottom);
    return p;
}

/* Ce que rend DragGrayRgn : vertical en haut, horizontal en bas ;
 * 0x80008000 si relâché hors de marge (pas de déplacement). */
long Decalage(Point fin, Point debut, Boolean dedans)
{
    if (!dedans) return (long)0x80008000UL;
    return (long)(((unsigned long)(unsigned short)(fin.v - debut.v) << 16)
                  | (unsigned short)(fin.h - debut.h));
}

/* Le contour que dessine le Finder a la taille de la fenêtre, à 3 pixels
 * près : c'est bien la fenêtre entière qu'il déplace (d5). */
Boolean MemeTaille(const Rect *a, const Rect *b)
{
    short dh = (a->right - a->left) - (b->right - b->left);
    short dv = (a->bottom - a->top) - (b->bottom - b->top);
    return dh <= 3 && dh >= -3 && dv <= 3 && dv >= -3;
}
