/* Essai Linux de glisse.c : ce que rend la porte DragGrayRgn (décalage,
 * bornes, marge) et la reconnaissance d'une fenêtre entière (d4). */
#include <stdio.h>
#include "../src/ux_fixer.h"

static int echecs;
static void Verifier(int ok, const char *quoi)
{
    printf("%s : %s\n", ok ? "ok" : "ÉCHEC", quoi);
    if (!ok) echecs++;
}
static Point Pt(short h, short v) { Point p; p.h = h; p.v = v; return p; }
static Rect Rc(short t, short l, short b, short r) { Rect x; x.top = t; x.left = l; x.bottom = b; x.right = r; return x; }

int main(void)
{
    Rect lim = Rc(20, 0, 768, 1024), mar = Rc(0, -100, 868, 1124);
    Point d = Pt(300, 100), q;
    Boolean dedans;
    long r;

    q = Cible(Pt(350, 140), d, &lim, &mar, &dedans);
    r = Decalage(q, d, dedans);
    Verifier(dedans && q.h == 350 && q.v == 140 && r == ((40L << 16) | 50), "dans les bornes : décalage v=40, h=50");
    q = Cible(Pt(250, 90), d, &lim, &mar, &dedans);
    r = Decalage(q, d, dedans);
    Verifier((unsigned long)r == 0xFFF6FFCEUL, "vers le haut et la gauche : v=-10, h=-50 (deux mots signés)");
    q = Cible(Pt(1100, 5), d, &lim, &mar, &dedans);
    Verifier(dedans && q.h == 1023 && q.v == 20, "souris bornée par la limite (comme PinRect)");
    q = Cible(Pt(1200, 100), d, &lim, &mar, &dedans);
    r = Decalage(q, d, dedans);
    Verifier(!dedans && q.h == d.h && q.v == d.v && (unsigned long)r == 0x80008000UL,
             "hors de la marge : retour au départ, 0x80008000");
    q = Cible(d, d, &lim, &mar, &dedans);
    Verifier(dedans && Decalage(q, d, dedans) == 0, "sans bouger : 0");

    { Rect a = Rc(40, 100, 400, 600), b = Rc(141, 199, 503, 702), c = Rc(40, 100, 60, 180);
      Verifier(MemeTaille(&a, &b), "contour du Finder de la taille de la fenêtre, à 3 pixels près, ailleurs");
      Verifier(!MemeTaille(&a, &c), "un morceau (onglet du Finder) : pas la fenêtre");
      b.right = 703;
      Verifier(!MemeTaille(&a, &b), "4 pixels d'écart : pas la fenêtre"); }

    { Point t[2]; short n = 0; Point a = Pt(10, 20), b = Pt(15, 22), c = Pt(30, 40);
      int ok = Basculer(t, &n, a)            /* montré en a */
            && Basculer(t, &n, b)            /* montré en b avant d'effacer a */
            && !Basculer(t, &n, a)           /* a effacé */
            && !Basculer(t, &n, b)           /* b effacé avant de montrer c */
            && Basculer(t, &n, c) && n == 1;
      Verifier(ok, "contours XOR du Finder : montrer, effacer, dans les deux ordres");
      n = 0; Basculer(t, &n, a); Basculer(t, &n, b);
      Verifier(Basculer(t, &n, c) && n == 2 && t[0].h == 15 && t[1].h == 30,
               "trois contours montrés sans effacement : on garde les deux derniers"); }

    printf(echecs ? "glisse : %d échec(s)\n" : "glisse : géométrie conforme\n", echecs);
    return echecs != 0;
}
