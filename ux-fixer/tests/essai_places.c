/* Essai Linux de places.c : les places d'Exposé (d11), sur des cas au hasard
 * (toujours les mêmes) et des cas limites. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/ux_fixer.h"

static int echecs;

static void Verifier(int ok, const char *quoi)
{
    printf("%s : %s\n", ok ? "ok" : "ÉCHEC", quoi);
    if (!ok) echecs++;
}

static Rect R(int t, int l, int b, int r) { Rect x; x.top = t; x.left = l; x.bottom = b; x.right = r; return x; }

static unsigned long graine = 1;
static int Hasard(int a, int b)                      /* a <= x <= b */
{
    graine = (graine * 1103515245UL + 12345) & 0x7FFFFFFF;
    return a + (int)((graine >> 8) % (unsigned long)(b - a + 1));
}

/* 0 : tout va bien ; sinon un bit par défaut */
static int Defauts(const Rect *f, const short *rang, int n, const Rect *z, const Rect *s, int vide)
{
    int d = 0, i, j;
    for (i = 0; i < n; i++) {
        long l = f[i].right - f[i].left, h = f[i].bottom - f[i].top;
        long ls = s[i].right - s[i].left, hs = s[i].bottom - s[i].top;
        if (s[i].left < z->left || s[i].right > z->right || s[i].top < z->top || s[i].bottom > z->bottom) d |= 1;
        if (ls <= 0 || hs <= 0) d |= 2;
        if ((ls > l && ls > 12) || (hs > h && hs > 8)) d |= 4;                /* agrandie */
        if (ls > 12 && hs > 8 && labs(ls * h - hs * l) > l + h) d |= 8;       /* déformée de plus d'un pixel */
        for (j = 0; j < n; j++) {
            if (j != i && s[i].left < s[j].right + vide && s[j].left < s[i].right + vide
                && s[i].top < s[j].bottom + vide && s[j].top < s[i].bottom + vide) d |= 16;
            /* plus récente que j : pas plus réduite (à l'arrondi près) */
            if (rang[i] > rang[j] && ls > 12 && s[j].right - s[j].left > 12
                && ls * (f[j].right - f[j].left) + l + (f[j].right - f[j].left)
                   < (long)(s[j].right - s[j].left) * l) d |= 32;
        }
    }
    return d;
}

static void Cas(int n, int W, int H, Rect *f, short *rang)
{
    int i;
    for (i = 0; i < n; i++) {
        int l = Hasard(60, W + 200), h = Hasard(22, H + 100), x = Hasard(-l / 2, W - 20), y = Hasard(20, H - 10);
        f[i] = R(y, x, y + h, x + l);
        rang[i] = (short)i;
    }
    for (i = n - 1; i > 0; i--) {
        int j = Hasard(0, i); short t = rang[i]; rang[i] = rang[j]; rang[j] = t;
    }
}

int main(void)
{
    static const int ecrans[4][2] = { {640, 480}, {1024, 768}, {1600, 1200}, {2560, 1600} };
    Rect f[UX_FENETRES], s[UX_FENETRES], s2[UX_FENETRES], z, a, b, e;
    short rang[UX_FENETRES];
    int n, k, d, tout = 0, penche = 0, i, pareil = 1;
    Point p;

    for (n = 1; n <= UX_FENETRES; n++)
        for (k = 0; k < 40; k++) {
            int W = ecrans[k & 3][0], H = ecrans[k & 3][1];
            long ga = 0, dr = 0;
            z = R(20 + 16, 16, H - 16, W - 16);
            Cas(n, W, H, f, rang);
            Places(f, rang, (short)n, &z, s);
            Places(f, rang, (short)n, &z, s2);
            for (i = 0; i < n; i++)
                if (s[i].left != s2[i].left || s[i].top != s2[i].top || s[i].right != s2[i].right) pareil = 0;
            d = Defauts(f, rang, n, &z, s, n <= 30 ? 14 : 1);
            if (n > 20) d &= ~32;                    /* rangées de secours possibles : une case pour chacune */
            if (d) printf("  n %d, écran %d x %d, cas %d : défaut %d\n", n, W, H, k, d);
            tout |= d;
            for (i = 0; i < n; i++)                  /* moitié récente plus à droite que l'ancienne ? */
                if (rang[i] * 2 >= n) dr += s[i].left + s[i].right; else ga += s[i].left + s[i].right;
            if (n > 3 && dr * (n / 2) > ga * (n - n / 2)) penche++;
        }
    Verifier(tout == 0, "1920 cas, 1 à 48 fenêtres, 640 x 480 à 2560 x 1600 : dans l'écran, sans recouvrement, "
             "ni agrandies ni déformées, la plus récente la moins réduite");
    Verifier(pareil, "même entrée, mêmes places");
    printf("  récentes plus à droite que les anciennes : %d %% des cas\n", penche * 100 / (45 * 40));
    Verifier(penche > 45 * 40 * 9 / 10, "penchant : les anciennes à gauche, les récentes à droite");

    z = R(36, 16, 1184, 1584);
    f[0] = R(100, 100, 400, 500); rang[0] = 0;
    f[1] = R(300, 900, 800, 1400); rang[1] = 1;
    Places(f, rang, 2, &z, s);
    Verifier(s[1].right - s[1].left == 500 && s[0].right - s[0].left == 239,
             "deux fenêtres qui tiennent : la récente garde sa taille, l'ancienne 60 %");
    for (i = 0; i < UX_FENETRES; i++) { f[i] = R(-3000, -3000, 9000, 9000); rang[i] = (short)i; }
    z = R(36, 16, 464, 624);
    Places(f, rang, UX_FENETRES, &z, s);
    Verifier(!(Defauts(f, rang, UX_FENETRES, &z, s, 0) & 19), "48 fenêtres géantes sur 640 x 480 : rien ne se touche");
    Places(f, rang, 0, &z, s);

    p.h = s[7].left; p.v = s[7].top;
    Verifier(SousPoint(s, UX_FENETRES, p) == 7, "la fenêtre sous le pointeur");
    p.h = 0; p.v = 0;
    Verifier(SousPoint(s, UX_FENETRES, p) == -1, "à côté : aucune");
    a = R(0, 0, 1000, 800); b = R(100, 200, 400, 440);
    Entre(&a, &b, 0, 10, &e);
    k = e.top == 0 && e.right == 800;
    Entre(&a, &b, 10, 10, &e);
    Verifier(k && e.top == 100 && e.left == 200 && e.bottom == 400 && e.right == 440, "animation : part de a, arrive à b");
    Entre(&a, &b, 5, 10, &e);
    Verifier(e.left == 150, "animation : trois quarts du chemin à mi-temps");
    printf("%s\n", echecs ? "ÉCHEC" : "tout est bon");
    return echecs != 0;
}
