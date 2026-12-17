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

/* Le Finder dessine chaque contour en mode inverse (XOR) : une fois pour le
 * montrer, une seconde fois pour l'effacer, dans un ordre qu'on ne suppose
 * pas. traces : contours montrés (au plus 2). Rend vrai si p est un contour
 * qu'il montre (la fenêtre doit y aller), faux s'il l'efface. */
Boolean Basculer(Point traces[2], short *n, Point p)
{
    short i;
    for (i = 0; i < *n; i++)
        if (traces[i].h == p.h && traces[i].v == p.v) {
            traces[i] = traces[--*n];               /* effacé */
            return false;
        }
    if (*n == 2) { traces[0] = traces[1]; *n = 1; }   /* ne devrait pas arriver */
    traces[(*n)++] = p;
    return true;
}
