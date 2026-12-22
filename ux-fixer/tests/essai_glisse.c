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

    /* d8 : rectangles d'une région. On fabrique la région d'un dessin (les
     * x d'une ligne = bords qui changent par rapport à la ligne du dessus),
     * puis on vérifie que les rectangles rendus redonnent le dessin, sans
     * se chevaucher. */
    { static const char *dessins[][8] = {
        { "..........", ".####.....", ".####.....", ".########.", ".########.", "..........", "", "" },   /* L */
        { "##......##", "##......##", "..........", "...####...", "...####...", "", "", "" },             /* trois morceaux */
        { "..........", ".########.", ".##....##.", ".##....##.", ".########.", "..........", "", "" },   /* trou */
        { "#.#.#.#.#.", ".#.#.#.#.#", "#.#.#.#.#.", "", "", "", "", "" } };                                /* damier */
      int k, x, y, i, n, ok;
      for (k = 0; k < 4; k++) {
          short rg[400], *p = rg + 5;
          char refait[9][11];
          Rect rc[64];
          short top = 99, left = 99, bottom = 0, right = 0;
          for (y = 0; y <= 8; y++) {
              const char *haut = y > 0 && y <= 8 ? dessins[k][y - 1] : "", *bas = y < 8 ? dessins[k][y] : "";
              short xs[12]; int nx = 0;
              for (x = 0; x <= 10; x++) {
                  int a = x > 0 && haut[0] && haut[x - 1] == '#', b = x < 10 && haut[0] && haut[x] == '#';
                  int c = x > 0 && bas[0] && bas[x - 1] == '#', e = x < 10 && bas[0] && bas[x] == '#';
                  if ((a != b) != (c != e)) xs[nx++] = (short)(x + 100);
                  if (e) {
                      if (y < top) top = (short)y;
                      if (y + 1 > bottom) bottom = (short)(y + 1);
                      if (x < left) left = (short)x;
                      if (x + 1 > right) right = (short)(x + 1);
                  }
              }
              if (nx) { *p++ = (short)(y + 50); for (i = 0; i < nx; i++) *p++ = xs[i]; *p++ = 0x7FFF; }
          }
          *p++ = 0x7FFF;
          rg[0] = (short)((char *)p - (char *)rg);
          rg[1] = (short)(top + 50); rg[2] = (short)(left + 100); rg[3] = (short)(bottom + 50); rg[4] = (short)(right + 100);
          n = RectsRegion(rg, rc, 64);
          ok = n > 0;
          for (y = 0; y < 9; y++) for (x = 0; x < 11; x++) refait[y][x] = '.';
          for (i = 0; i < n; i++)
              for (y = rc[i].top - 50; y < rc[i].bottom - 50; y++)
                  for (x = rc[i].left - 100; x < rc[i].right - 100; x++) {
                      if (y < 0 || y > 7 || x < 0 || x > 9 || refait[y][x] == '#') ok = 0;
                      else refait[y][x] = '#';
                  }
          for (y = 0; y < 8; y++) for (x = 0; x < 10; x++)
              if ((dessins[k][y][0] && dessins[k][y][x] == '#') != (refait[y][x] == '#')) ok = 0;
          Verifier(ok, k == 0 ? "région en L : ses rectangles" : k == 1 ? "région en trois morceaux" :
                       k == 2 ? "région avec un trou" : "région en damier");
          if (k == 3) Verifier(RectsRegion(rg, rc, 4) == -1, "trop de rectangles : -1 (copie avec la région)");
      }
      { short un[5] = { 10, 5, 6, 50, 60 }, vide[5] = { 10, 0, 0, 0, 0 }; Rect rc[2];
        Verifier(RectsRegion(un, rc, 2) == 1 && rc[0].top == 5 && rc[0].left == 6 && rc[0].bottom == 50 && rc[0].right == 60,
                 "région rectangulaire : son cadre");
        Verifier(RectsRegion(vide, rc, 2) == 0, "région vide : rien"); } }

    printf(echecs ? "glisse : %d échec(s)\n" : "glisse : géométrie conforme\n", echecs);
    return echecs != 0;
}
