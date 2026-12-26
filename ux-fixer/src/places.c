/* UX fixer - les places d'Exposé (d11), sans appel au Mac : essayées sous
 * Linux (tests/essai_places.c), utilisées par l'INIT.
 *
 * Règles (doc/UX guidelines.txt, section 3) :
 *  - la fenêtre la plus récente est la moins réduite, la plus ancienne
 *    l'est davantage ; jamais agrandie ;
 *  - chacune près de sa vraie place, avec un penchant : les anciennes vers
 *    la gauche, les récentes vers la droite ;
 *  - aucun recouvrement, un vide entre elles, rien hors de la zone.
 *
 * Méthode : partir des vraies places réduites, et écarter peu à peu celles
 * qui se touchent, chacune de la moitié, par le côté le plus court. Si elles
 * ne tiennent pas, réduire tout un peu plus et recommencer. Secours : des
 * rangées. Entiers seulement ; même entrée, même résultat.
 * Coût, 12 fenêtres : 0,2 ms sur un PC (48 fenêtres : 5 ms). */
#include "ux_fixer.h"

enum { VIDE = 14,            /* entre deux fenêtres, en pixels */
       TOURS = 80,           /* essais d'écartement pour une échelle */
       ECH = 1024,           /* échelle 1 */
       ANCIENNE = 60 };      /* la plus ancienne : 60 % de l'échelle de la plus récente */

static long Min(long a, long b) { return a < b ? a : b; }
static long Max(long a, long b) { return a > b ? a : b; }

/* Taille réduite ; rang 0 = la plus ancienne, e = échelle de la plus récente */
static void Taille(const Rect *f, short rang, short n, long e, short *l, short *h)
{
    long k = n > 1 ? ANCIENNE + (100L - ANCIENNE) * rang / (n - 1) : 100;
    k = e * k / 100;
    *l = (short)Max(12, (f->right - f->left) * k / ECH);
    *h = (short)Max(8, (f->bottom - f->top) * k / ECH);
}

static void Copier(const Rect *a, Rect *b, short n)
{
    short i;
    for (i = 0; i < n; i++) b[i] = a[i];
}

static void Bouger(Rect *r, long dh, long dv)
{
    r->left += dh; r->right += dh; r->top += dv; r->bottom += dv;
}

static void Garder(Rect *r, const Rect *z)       /* ramène r dans la zone */
{
    Bouger(r, Max(0, z->left - r->left) - Max(0, r->right - z->right),
              Max(0, z->top - r->top) - Max(0, r->bottom - z->bottom));
}

/* Écarte a et b s'ils sont à moins de VIDE l'un de l'autre. L'écran est plus
 * large que haut : « pente » (1, puis plus si cela bloque) préfère écarter
 * de côté. */
static Boolean Ecarter(Rect *a, Rect *b, short pente)
{
    long dx = Min(a->right, b->right) - Max(a->left, b->left) + VIDE;
    long dy = Min(a->bottom, b->bottom) - Max(a->top, b->top) + VIDE;
    long d;
    if (dx <= 0 || dy <= 0) return false;
    if (dx <= dy * pente) {
        d = (dx + 1) / 2;
        if ((long)a->left + a->right > (long)b->left + b->right) d = -d;
        Bouger(a, -d, 0); Bouger(b, d, 0);
    } else {
        d = (dy + 1) / 2;
        if ((long)a->top + a->bottom > (long)b->top + b->bottom) d = -d;
        Bouger(a, 0, -d); Bouger(b, 0, d);
    }
    return true;
}

/* Donne à chaque fenêtre sa taille pour l'échelle e, autour de son centre,
 * puis écarte celles qui se touchent. Faux : elles ne tiennent pas. */
static Boolean Tiennent(const Rect *f, const short *rang, short n, const Rect *z, long e, Rect *s)
{
    short i, j, t, l, h;
    Boolean touche;
    for (i = 0; i < n; i++) {
        Taille(&f[i], rang[i], n, e, &l, &h);
        if (l > z->right - z->left || h > z->bottom - z->top) return false;
        s[i].left = (short)(((long)s[i].left + s[i].right - l) / 2); s[i].right = s[i].left + l;
        s[i].top = (short)(((long)s[i].top + s[i].bottom - h) / 2);  s[i].bottom = s[i].top + h;
        Garder(&s[i], z);
    }
    for (t = 0; t < TOURS; t++) {
        touche = false;
        for (i = 0; i < n; i++)
            for (j = i + 1; j < n; j++)
                if (Ecarter(&s[i], &s[j], 1 + t / 16)) touche = true;
        if (!touche) return true;
        for (i = 0; i < n; i++) Garder(&s[i], z);
    }
    return false;
}

/* Centres visés, en rectangles vides. Hauteur : la vraie. De gauche à droite :
 * un tiers la vraie place, deux tiers le rang (la moitié : la plus récente
 * pouvait se retrouver au milieu). Si les fenêtres sont serrées, « etire »
 * (0 à 2) écarte ces centres vers les bords, sans changer leur disposition. */
static void Viser(const Rect *f, const short *rang, short n, const Rect *z, short etire, Rect *s)
{
    long x, y, x0 = 32767, x1 = -32768, y0 = 32767, y1 = -32768;
    long L = z->right - z->left, H = z->bottom - z->top;
    short i;
    for (i = 0; i < n; i++) {
        x = Max(z->left, Min(z->right, ((long)f[i].left + f[i].right) / 2));
        x = (x + 2 * (z->left + L * (2L * rang[i] + 1) / (2L * n))) / 3;
        y = Max(z->top, Min(z->bottom, ((long)f[i].top + f[i].bottom) / 2));
        s[i].left = (short)x; s[i].top = (short)y;
        x0 = Min(x0, x); x1 = Max(x1, x); y0 = Min(y0, y); y1 = Max(y1, y);
    }
    for (i = 0; i < n; i++) {
        x = s[i].left; y = s[i].top;
        if (x1 > x0) x += (z->left + L * (x - x0) / (x1 - x0) - x) * etire / 3;
        if (y1 > y0) y += (z->top + H * (y - y0) / (y1 - y0) - y) * etire / 3;
        s[i].left = s[i].right = (short)x;
        s[i].top = s[i].bottom = (short)y;
    }
}

/* Secours : rangées de même hauteur, de la plus ancienne (en haut à gauche)
 * à la plus récente. Tient toujours : chaque case a au moins 1 pixel. */
static void Rangees(const Rect *f, const short *rang, short n, const Rect *z, Rect *s)
{
    short col = 1, lig, i, cl, ch, l, h, x, y;
    long e;
    while ((long)col * col * (z->bottom - z->top) < (long)n * (z->right - z->left)) col++;
    if (col > n) col = n;
    lig = (n + col - 1) / col;
    cl = (z->right - z->left) / col;
    ch = (z->bottom - z->top) / lig;
    for (i = 0; i < n; i++) {
        l = f[i].right - f[i].left; h = f[i].bottom - f[i].top;
        if (l < 1) l = 1;
        if (h < 1) h = 1;
        e = Min(ECH, Min((long)Max(1, cl - VIDE) * ECH / l, (long)Max(1, ch - VIDE) * ECH / h));
        l = (short)Max(1, l * e / ECH); h = (short)Max(1, h * e / ECH);
        x = z->left + rang[i] % col * cl + (cl - l) / 2;
        y = z->top + rang[i] / col * ch + (ch - h) / 2;
        s[i].left = x; s[i].top = y; s[i].right = x + l; s[i].bottom = y + h;
    }
}

/* f : vraies places ; rang : 0 = la plus ancienne ... n-1 = la plus récente ;
 * z : zone permise ; s : places réduites (rendues). n <= UX_FENETRES. */
void Places(const Rect *f, const short *rang, short n, const Rect *z, Rect *s)
{
    static Rect t[UX_FENETRES];
    long bas = 0, haut, e;
    short i, etire;
    if (n <= 0) return;
    for (etire = 0; etire < 3; etire++) {            /* la plus grande échelle qui tient */
        haut = ECH + 1;
        for (i = 0; i < 7 && haut > bas + 1; i++) {
            e = i ? (bas + haut) / 2 : bas ? bas + bas / 16 + 1 : ECH;
            if (e > ECH) break;
            Viser(f, rang, n, z, etire, t);
            if (Tiennent(f, rang, n, z, e, t)) {
                bas = e;
                Copier(t, s, n);
            } else {
                haut = e;
                if (i == 0 && etire) break;          /* étirer n'apporte rien */
            }
        }
        if (bas == ECH) return;                      /* rien à réduire */
    }
    if (bas < ECH / 20) { Rangees(f, rang, n, z, s); return; }
    for (haut = bas / 8; haut > bas / 64; ) {        /* gonfler l'arrangement tant qu'il tient */
        e = Min(ECH, bas + haut);
        Copier(s, t, n);
        if (e > bas && Tiennent(f, rang, n, z, e, t)) {
            bas = e;
            Copier(t, s, n);
        } else haut /= 2;
    }
}

/* La fenêtre sous le point, ou -1 */
short SousPoint(const Rect *s, short n, Point p)
{
    short i;
    for (i = 0; i < n; i++)
        if (p.h >= s[i].left && p.h < s[i].right && p.v >= s[i].top && p.v < s[i].bottom) return i;
    return -1;
}

/* Animation : place à l'étape i sur n, de a vers b, vite puis doucement */
void Entre(const Rect *a, const Rect *b, short i, short n, Rect *r)
{
    long k = 256 - 256L * (n - i) * (n - i) / ((long)n * n);
    r->top    = (short)(a->top    + (b->top    - a->top)    * k / 256);
    r->left   = (short)(a->left   + (b->left   - a->left)   * k / 256);
    r->bottom = (short)(a->bottom + (b->bottom - a->bottom) * k / 256);
    r->right  = (short)(a->right  + (b->right  - a->right)  * k / 256);
}
