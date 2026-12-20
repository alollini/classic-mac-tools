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

/* d8 : les rectangles d'une région QuickDraw, pour recopier la photo
 * rectangle par rectangle (dans ShapeShiftShaver, une copie sans masque
 * est faite par la machine hôte ; avec masque, par QuickDraw émulé).
 * r pointe sur la région : taille en octets, cadre (haut, gauche, bas,
 * droite), puis, si la taille dépasse 10, une suite de lignes « y, x, x...,
 * 0x7FFF » close par 0x7FFF. Chaque x d'une ligne inverse, à partir de y,
 * l'appartenance des points à sa droite : entre deux lignes, la région est
 * faite des bandes [x pair, x impair suivant[.
 * Rend le nombre de rectangles, ou -1 s'il y en a plus de max ou si une
 * bande a plus de RG_MAX bords (on copiera alors avec la région). */
enum { RG_MAX = 32 };

short RectsRegion(const short *r, Rect *out, short max)
{
    short cur[RG_MAX];
    short n = 0, nb = 0, y0 = 0, y, x, i, j;
    const short *d = r + 5;
    const short *fin = (const short *)((const char *)r + r[0]);

    if (r[0] <= 10) {                                   /* un rectangle, ou rien */
        if (r[3] <= r[1] || r[4] <= r[2]) return 0;
        if (max < 1) return -1;
        out[0].top = r[1]; out[0].left = r[2]; out[0].bottom = r[3]; out[0].right = r[4];
        return 1;
    }
    while (d < fin && *d != 0x7FFF) {
        y = *d++;
        for (i = 0; i + 1 < n; i += 2) {                /* les bandes au-dessus de y */
            if (nb >= max) return -1;
            out[nb].top = y0; out[nb].bottom = y;
            out[nb].left = cur[i]; out[nb].right = cur[i + 1];
            nb++;
        }
        while (d < fin && *d != 0x7FFF) {               /* chaque x inverse un bord */
            x = *d++;
            for (j = 0; j < n && cur[j] < x; j++) ;
            if (j < n && cur[j] == x) {
                for (i = j; i + 1 < n; i++) cur[i] = cur[i + 1];
                n--;
            } else {
                if (n >= RG_MAX) return -1;
                for (i = n; i > j; i--) cur[i] = cur[i - 1];
                cur[j] = x;
                n++;
            }
        }
        if (d < fin) d++;                               /* le 0x7FFF de fin de ligne */
        y0 = y;
    }
    return nb;
}
